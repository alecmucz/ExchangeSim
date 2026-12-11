# Tickerplant
add_executable(tickerplant src/main.cpp)
target_link_libraries(tickerplant
        PRIVATE mdp_common mdp_proto libpqxx::pqxx)
target_compile_options(tickerplant
        PRIVATE -Wall -Wextra -Wpedantic)
