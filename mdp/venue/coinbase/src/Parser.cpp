#include <mdp/coinbase/Parser.h>
#include <spanstream>
#include <array>
#include <charconv>
#include <limits>
#include <stdexcept>

using namespace mdp::coinbase;

namespace {
    constexpr auto max_storage_value =
        static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

    template<typename Integer>
    bool parse_fixed(std::string_view value, std::int16_t scale, Integer& result){
        if (scale < 0 || scale > 18) return false;

        const auto dot = value.find('.');
        const auto whole = value.substr(0, dot);
        const auto frac = dot == std::string_view::npos
                        ? std::string_view{}
                        : value.substr(dot + 1);
        const auto k = static_cast<std::size_t>(scale);

        std::array<char, 40> digits{};
        if (whole.empty() || whole.front() < '0' || whole.front() > '9' ||
            (dot != std::string_view::npos && frac.empty()) ||
            frac.size() > k || k > digits.size() ||
            whole.size() > digits.size() - k)
            return false;

        std::size_t n = 0;
        for (char c : whole) digits[n++] = c;
        for (char c : frac)  digits[n++] = c;
        for (std::size_t i = frac.size(); i < k; ++i) digits[n++] = '0';

        auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + n, result);
        return ec == std::errc{} && ptr == digits.data() + n && result > 0;
    }

    bool parse_timestamp(std::string_view value,
                         std::chrono::sys_time<std::chrono::nanoseconds>& result){
        std::ispanstream in{value};
        return static_cast<bool>(in >> std::chrono::parse("%FT%TZ", result))
            && in.rdbuf()->sgetc() == std::char_traits<char>::eof();
    }
}

Envelope Parser::decode(std::string_view input, std::vector<Trade>& buffer, std::chrono::sys_time<std::chrono::nanoseconds> ts_recv){
    simdjson::padded_string json(input);
    simdjson::ondemand::document doc = parser.iterate(json);
    Event ev{Event::NONE};

    std::string_view channel = doc["channel"].get_string();
    Channel ch = channel == "market_trades"  ? Channel::MarketTrades
               : channel == "heartbeats"     ? Channel::Heartbeats
               : channel == "subscriptions"  ? Channel::Subscriptions
               :                               Channel::Nil;

    std::chrono::sys_time<std::chrono::nanoseconds> ts_sent{};
    if (!parse_timestamp(doc["timestamp"].get_string().value(), ts_sent))
        throw std::runtime_error{"Invalid Coinbase frame timestamp"};

    std::uint64_t sequence_num = doc["sequence_num"].get<std::uint64_t>();

    if (ch != Channel::MarketTrades) return {sequence_num, ts_sent, ch, Event::NONE};

    for (auto event : doc["events"]){
        std::string_view type = event["type"].get_string();
        ev = type == "snapshot" ? Event::SNAPSHOT
           : type == "update"   ? Event::UPDATE
           :                      Event::NONE;

        for (auto t : event["trades"]){
            if (metrics) ++metrics->raw_trades;

            auto it = instrument_map.find(std::string(t["product_id"].get_string().value()));
            if (it == instrument_map.end()) continue;
            const Instrument& inst = it->second;

            Trade trade{};
            trade.instrument_id = inst.instrument_id;

            std::string_view id = t["trade_id"].get_string().value();
            auto [ptr, ec] = std::from_chars(id.data(), id.data() + id.size(), trade.trade_id);
            if (ec != std::errc{} || ptr != id.data() + id.size() ||
                trade.trade_id > max_storage_value)
                continue;

            if (!parse_fixed(t["price"].get_string().value(), inst.price_scale, trade.price))
                continue;

            if (!parse_fixed(t["size"].get_string().value(), inst.size_scale, trade.size) ||
                trade.size > max_storage_value)
                continue;

            if (!parse_timestamp(t["time"].get_string().value(), trade.ts_event))
                continue;
            trade.ts_recv = ts_recv;

            // Coinbase sends the maker side; store the aggressor (opposite)
            std::string_view side = t["side"].get_string();
            trade.side = side == "BUY"  ? Trade::Side::SELL
                       : side == "SELL" ? Trade::Side::BUY
                       :                  Trade::Side::NONE;

            buffer.push_back(trade);
        }
    }

    return {sequence_num, ts_sent, ch, ev};
}