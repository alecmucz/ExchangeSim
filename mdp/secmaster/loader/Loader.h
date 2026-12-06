#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ssl/context.hpp>
#include "simdjson.h"
#include <pqxx/pqxx>

namespace mdp::secmaster {

    struct Pending {
        std::string venue;
        std::string base_asset;
        std::string quote_asset;
    };

    struct Product {
        std::string raw_symbol;
        std::string base_asset;
        std::string quote_asset;
        std::string quote_increment;
        std::string base_increment;
        std::string base_min_size;
    };

    class Loader {
    private:
        pqxx::connection conn;
        simdjson::ondemand::parser parser;
        boost::asio::io_context         ioc;
        boost::asio::ssl::context       ssl_ctx{boost::asio::ssl::context::tls_client};

        std::vector<Pending> fetch_pending();
        std::optional<Product> fetch_product(std::string_view raw_symbol);
        void insert_instrument(const Pending& sub, const Product& p);

    public:
        explicit Loader(std::string conninfo);
        int run();
    };

}