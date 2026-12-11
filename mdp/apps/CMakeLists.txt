# Coinbase Feed Handler
add_executable(feedhandler_coinbase feedhandler_coinbase.cpp)
target_link_libraries(feedhandler_coinbase
        PRIVATE mdp_feedhandler mdp_vendor_coinbase libpqxx::pqxx)
target_compile_options(feedhandler_coinbase
        PRIVATE -Wall -Wextra -Wpedantic)
