#include <mdp/coinbase/Feed.h>

#include <cinttypes>
#include <cstdio>

using namespace mdp::coinbase;

void SequenceTracker::observe(const Envelope& envelope){
    const auto sequence = envelope.sequence_num;

    if (!last_received){
        highest_sequence = sequence;
    } else if (sequence <= highest_sequence){
        ++out_of_order;
    } else {
        if (sequence - highest_sequence > 1){
            ++gaps;
            skipped += sequence - highest_sequence - 1;
        }
        highest_sequence = sequence;
    }

    last_received = envelope;
}

void Feed::connect() {
    tracker= {};

    try {
        conn.connect();

        std::string product_ids;
        for (const auto& [symbol, inst] : instruments) {
            product_ids += product_ids.empty() ? "\"" : ",\"";
            product_ids += symbol;
            product_ids += "\"";
        }

        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"heartbeats"})");
        conn.send(R"({"type":"subscribe","product_ids":[)" + product_ids + R"(],"channel":"market_trades"})");
    } catch (...) {
        conn.close();
        throw;
    }
}

void Feed::next(std::vector<Trade>& trades){
    std::string frame = conn.read();

    std::chrono::steady_clock::time_point t0;
    if (metrics){
        t0 = std::chrono::steady_clock::now();
        ++metrics->messages;
    }

    auto ts_recv = std::chrono::time_point_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now());
    const auto buffered = trades.size();
    const auto envelope = parser.decode(frame, trades, ts_recv);

    if (metrics)
        record(envelope, trades.size() - buffered, ts_recv, t0, std::chrono::steady_clock::now());

    tracker.observe(envelope);
}

void Feed::record(const Envelope& envelope, std::size_t trades,
                  std::chrono::sys_time<std::chrono::nanoseconds> ts_recv,
                  std::chrono::steady_clock::time_point t0,
                  std::chrono::steady_clock::time_point t1){
    switch (envelope.channel){
        case Channel::MarketTrades:  ++metrics->market_trades;  break;
        case Channel::Heartbeats:    ++metrics->heartbeats;     break;
        case Channel::Subscriptions: ++metrics->subscriptions;  break;
        case Channel::Nil:           ++metrics->other_messages; break;
    }

    if (envelope.channel != Channel::MarketTrades) return;

    if (envelope.event == Event::SNAPSHOT) ++metrics->snapshots;
    if (envelope.event == Event::UPDATE)   ++metrics->updates;

    metrics->normalized_trades += trades;
    metrics->samples.push_back({
        .ts_recv = ts_recv,
        .t0 = t0,
        .trades = trades,
        .parse = t1 - t0,
        .persist = {},
        .total = {}
    });
}

void Feed::close() noexcept{
    std::fprintf(stderr,
        "Coinbase sequence: highest %" PRIu64 ", %" PRIu64 " gaps (%" PRIu64 " numbers skipped), %" PRIu64 " out of order\n",
        tracker.highest_sequence, tracker.gaps, tracker.skipped, tracker.out_of_order);
    conn.close();
}
