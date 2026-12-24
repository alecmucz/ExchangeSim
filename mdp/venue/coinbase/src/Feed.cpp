#include <mdp/coinbase/Feed.h>

using namespace mdp::coinbase;

void Feed::connect() {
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
    parser.decode(frame, trades, ts_recv);
}

void Feed::close() noexcept{
    conn.close();
}
