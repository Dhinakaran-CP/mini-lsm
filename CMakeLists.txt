cmake_minimum_required(VERSION 3.14)
project(mini_lsm CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Your code as a library, so tests and benchmarks can both link to it
add_library(minilsm src/kvstore.cpp)
target_include_directories(minilsm PUBLIC include)

# GoogleTest, downloaded automatically
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# Tests
enable_testing()
add_executable(kvstore_test tests/kvstore_test.cpp)
target_link_libraries(kvstore_test PRIVATE minilsm GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(kvstore_test)