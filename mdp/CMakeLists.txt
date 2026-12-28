cmake_minimum_required(VERSION 3.30)
set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "")
project(mdp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra -Wpedantic)

# Testing
option(BUILD_TESTING "Build the MDP unit tests" ON)
enable_testing()

# Benchmarking
option(BUILD_BENCHMARKS "Build the MDP benchmarks" OFF)

# Dependencies
find_package(boost_beast CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(simdjson CONFIG REQUIRED)
find_package(libpqxx CONFIG REQUIRED)

# Components
add_subdirectory(common)
add_subdirectory(feedhandler)
add_subdirectory(storage)
add_subdirectory(venue)
add_subdirectory(tickerplant)
add_subdirectory(apps)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
