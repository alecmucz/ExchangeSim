#include <mdp/coinbase/Parser.h>
#include <spanstream>
#include <array>
#include <charconv>

namespace mdp::coinbase{
    Envelope Parser::decode(std::string_view input, std::vector<Trade>& buffer, std::chrono::sys_time<std::chrono::nanoseconds> ts_recv){
        buffer.clear();
        simdjson::padded_string json(input);
        simdjson::ondemand::document doc = parser.iterate(json);
        Event ev{Event::NONE};

        std::string_view channel = doc["channel"].get_string();
        Channel ch = channel == "market_trades" ? Channel::MarketTrades
                   : channel == "heartbeats"    ? Channel::Heartbeats
                   : channel == "subscriptions" ? Channel::Subscriptions
                   :                              Channel::Nil;

        std::ispanstream ts_in{doc["timestamp"].get_string().value()};
        std::chrono::sys_time<std::chrono::nanoseconds> ts_sent;
        ts_in >> std::chrono::parse("%FT%TZ", ts_sent);

        std::uint64_t sequence_num = doc["sequence_num"].get<std::uint64_t>();

        if (ch != Channel::MarketTrades) return {sequence_num, ts_sent, ch, Event::NONE};

        for (auto event: doc["events"]){
            std::string_view type = event["type"].get_string();
            ev = type == "snapshot" ? Event::SNAPSHOT
               : type == "update"   ? Event::UPDATE
               :                      Event::NONE;

            for (auto t: event["trades"]){
                auto it = instrument_map.find(std::string(t["product_id"].get_string().value()));
                if (it == instrument_map.end()) continue;
                const Instrument& inst = it->second;

                Trade trade{};
                trade.instrument_id = inst.instrument_id;
                trade.trade_id   = t["trade_id"].get_uint64_in_string();

                {   // price
                    std::string_view px = t["price"].get_string().value();
                    auto dot = px.find('.');
                    std::string_view whole = px.substr(0, dot);
                    std::string_view frac  = dot == std::string_view::npos ? "" : px.substr(dot + 1);
                    std::size_t k = static_cast<std::size_t>(inst.price_scale);
                    if (frac.size() > k) continue;

                    std::array<char, 40> digits{};
                    std::size_t n = 0;
                    for (char c : whole) digits[n++] = c;
                    for (char c : frac)  digits[n++] = c;
                    for (std::size_t i = frac.size(); i < k; ++i) digits[n++] = '0';

                    auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + n, trade.price);
                    if (ec != std::errc{} || ptr != digits.data() + n) continue;
                }

                {   // size
                    std::string_view sz = t["size"].get_string().value();
                    auto dot = sz.find('.');
                    std::string_view whole = sz.substr(0, dot);
                    std::string_view frac  = dot == std::string_view::npos ? "" : sz.substr(dot + 1);
                    std::size_t k = static_cast<std::size_t>(inst.size_scale);
                    if (frac.size() > k) continue;

                    std::array<char, 40> digits{};
                    std::size_t n = 0;
                    for (char c : whole) digits[n++] = c;
                    for (char c : frac)  digits[n++] = c;
                    for (std::size_t i = frac.size(); i < k; ++i) digits[n++] = '0';

                    auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + n, trade.size);
                    if (ec != std::errc{} || ptr != digits.data() + n) continue;
                }

                std::ispanstream time_in{t["time"].get_string().value()};
                time_in >> std::chrono::parse("%FT%TZ", trade.ts_event);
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
}