# Common Types
file(GLOB_RECURSE MDP_COMMON_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_common INTERFACE)
target_sources(mdp_common
        INTERFACE FILE_SET HEADERS BASE_DIRS include FILES ${MDP_COMMON_HEADERS})
