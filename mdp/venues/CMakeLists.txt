# Coinbase
add_library(mdp_venue_coinbase
        coinbase/Parser.cpp)
target_include_directories(mdp_venue_coinbase
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mdp_venue_coinbase
        PUBLIC mdp_common simdjson::simdjson)
target_compile_options(mdp_venue_coinbase
        PRIVATE -Wall -Wextra -Wpedantic)