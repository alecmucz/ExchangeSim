# Benchmarks
find_package(benchmark CONFIG REQUIRED)

file(GLOB_RECURSE MDP_BENCHMARK_SOURCES CONFIGURE_DEPENDS *.cpp)

# CMake rejects an executable without sources
if(MDP_BENCHMARK_SOURCES)
    add_executable(mdp_benchmarks ${MDP_BENCHMARK_SOURCES})
    target_compile_definitions(mdp_benchmarks
            PRIVATE MDP_BENCHMARK_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    target_link_libraries(mdp_benchmarks
            PRIVATE mdp_feedhandler mdp_venue_coinbase benchmark::benchmark_main)
endif()
