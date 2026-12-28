# Unit Tests
find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

file(GLOB_RECURSE MDP_TEST_SOURCES CONFIGURE_DEPENDS *.cpp)

# CMake rejects an executable without sources
if(MDP_TEST_SOURCES)
    add_executable(mdp_tests ${MDP_TEST_SOURCES}
            support/mocks/FakeSource.h
            support/mocks/FakeSink.h
            unit/feedhandler/MarketFeedTest.cpp
            unit/venue/coinbase/ParserTest.cpp)
    target_include_directories(mdp_tests
            PRIVATE support)
    target_link_libraries(mdp_tests
            PRIVATE mdp_feedhandler mdp_venue_coinbase GTest::gtest_main)

    gtest_discover_tests(mdp_tests)
endif()
