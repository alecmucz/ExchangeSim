# Feed Handler
file(GLOB_RECURSE MDP_FEEDHANDLER_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_feedhandler INTERFACE)
target_sources(mdp_feedhandler
        INTERFACE FILE_SET HEADERS BASE_DIRS include FILES ${MDP_FEEDHANDLER_HEADERS})
target_link_libraries(mdp_feedhandler
        INTERFACE mdp_common)
