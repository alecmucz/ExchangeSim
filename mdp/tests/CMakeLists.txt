# Unit Tests
find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB_RECURSE MDP_TEST_SOURCES CONFIGURE_DEPENDS *.cpp)

add_executable(mdp_tests ${MDP_TEST_SOURCES})
target_link_libraries(mdp_tests
        PRIVATE mdp_feedhandler mdp_venue_coinbase GTest::gtest_main)

gtest_discover_tests(mdp_tests)
