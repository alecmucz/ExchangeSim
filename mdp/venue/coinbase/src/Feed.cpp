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
    auto ts_recv = std::chrono::time_point_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now());
    tracker.observe(parser.decode(frame, trades, ts_recv));
}

void Feed::close() noexcept{
    std::fprintf(stderr,
        "Coinbase sequence: highest %" PRIu64 ", %" PRIu64 " gaps (%" PRIu64 " numbers skipped), %" PRIu64 " out of order\n",
        tracker.highest_sequence, tracker.gaps, tracker.skipped, tracker.out_of_order);
    conn.close();
}
