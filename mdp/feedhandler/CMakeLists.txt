# Library
add_library(mdp_feedhandler
        src/WebSocketConn.cpp
        src/TickerplantClient.cpp)
target_include_directories(mdp_feedhandler
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mdp_feedhandler
        PUBLIC Boost::beast OpenSSL::SSL OpenSSL::Crypto mdp_proto mdp_common)
target_compile_options(mdp_feedhandler
        PRIVATE -Wall -Wextra -Wpedantic)
