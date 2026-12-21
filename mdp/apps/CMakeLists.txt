# Coinbase Feed Handler
add_executable(feedhandler_coinbase feedhandler_coinbase.cpp)
target_link_libraries(feedhandler_coinbase
        PRIVATE mdp_feedhandler mdp_storage mdp_vendor_coinbase libpqxx::pqxx)
