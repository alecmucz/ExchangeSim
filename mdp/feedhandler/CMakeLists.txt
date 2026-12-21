# Feed Handler
file(GLOB_RECURSE MDP_FEEDHANDLER_SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE MDP_FEEDHANDLER_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_feedhandler ${MDP_FEEDHANDLER_SOURCES}
        include/mdp/feedhandler/MarketDataSink.h)
target_sources(mdp_feedhandler
        PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${MDP_FEEDHANDLER_HEADERS})
target_link_libraries(mdp_feedhandler
        PUBLIC mdp_common mdp_proto Boost::beast OpenSSL::SSL OpenSSL::Crypto)
