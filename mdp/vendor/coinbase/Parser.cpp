#include <coinbase/Parser.h>
#include <spanstream>

namespace mdp::coinbase{
    Envelope Parser::decode(std::string_view input, std::vector<Trade>& buffer){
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
                trade.price      = 0;   // ToDo: task 7, fixed point at inst.price_scale
                trade.size       = 0;   // ToDo: task 7, fixed point at inst.size_scale

                std::ispanstream time_in{t["time"].get_string().value()};
                time_in >> std::chrono::parse("%FT%TZ", trade.ts_event);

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