# Loader
add_library(mdp_secmaster
        loader/Loader.cpp)
target_include_directories(mdp_secmaster
        PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mdp_secmaster
        PUBLIC Boost::beast OpenSSL::SSL OpenSSL::Crypto simdjson::simdjson libpqxx::pqxx mdp_common)
target_compile_options(mdp_secmaster
        PRIVATE -Wall -Wextra -Wpedantic)