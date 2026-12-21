# Storage
file(GLOB_RECURSE MDP_STORAGE_SOURCES CONFIGURE_DEPENDS src/*.cpp)
file(GLOB_RECURSE MDP_STORAGE_HEADERS CONFIGURE_DEPENDS include/*.h)

add_library(mdp_storage ${MDP_STORAGE_SOURCES})
target_sources(mdp_storage
        PUBLIC FILE_SET HEADERS BASE_DIRS include FILES ${MDP_STORAGE_HEADERS})
target_link_libraries(mdp_storage
        PUBLIC mdp_common libpqxx::pqxx)
