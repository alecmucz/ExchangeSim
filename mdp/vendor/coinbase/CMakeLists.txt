# Coinbase
file(GLOB_RECURSE MDP_VENDOR_COINBASE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE MDP_VENDOR_COINBASE_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_vendor_coinbase ${MDP_VENDOR_COINBASE_SOURCES})
target_sources(mdp_vendor_coinbase
        PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${MDP_VENDOR_COINBASE_HEADERS})
target_link_libraries(mdp_vendor_coinbase
        PUBLIC mdp_common mdp_feedhandler simdjson::simdjson)
