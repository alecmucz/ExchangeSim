# Coinbase
add_library(mdp_vendor_coinbase
        coinbase/Parser.cpp)
target_include_directories(mdp_vendor_coinbase
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mdp_vendor_coinbase
        PUBLIC mdp_common simdjson::simdjson)
target_compile_options(mdp_vendor_coinbase
        PRIVATE -Wall -Wextra -Wpedantic)