# Coinbase
add_library(mdp_vendor_coinbase
        src/Parser.cpp
        src/CoinbaseFeed.cpp)
target_include_directories(mdp_vendor_coinbase
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mdp_vendor_coinbase
        PUBLIC mdp_common mdp_feedhandler simdjson::simdjson)
target_compile_options(mdp_vendor_coinbase
        PRIVATE -Wall -Wextra -Wpedantic)
