# Coinbase
file(GLOB_RECURSE MDP_VENUE_COINBASE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE MDP_VENUE_COINBASE_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_venue_coinbase ${MDP_VENUE_COINBASE_SOURCES})
target_sources(mdp_venue_coinbase
        PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${MDP_VENUE_COINBASE_HEADERS})
target_link_libraries(mdp_venue_coinbase
        PUBLIC mdp_common mdp_feedhandler Boost::beast OpenSSL::SSL simdjson::simdjson)
