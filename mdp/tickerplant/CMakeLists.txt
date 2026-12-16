# Tickerplant
file(GLOB_RECURSE TICKERPLANT_SOURCES CONFIGURE_DEPENDS src/*.cpp)

add_executable(tickerplant ${TICKERPLANT_SOURCES})
target_link_libraries(tickerplant
        PRIVATE mdp_common mdp_proto libpqxx::pqxx)
