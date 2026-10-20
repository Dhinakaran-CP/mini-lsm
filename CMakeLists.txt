cmake_minimum_required(VERSION 3.15)
project(mini_lsm CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

# Fetch GoogleTest
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

enable_testing()

# Build GoogleTest executable for SkipList
add_executable(skiplist_test tests/skiplist_test.cpp)
target_link_libraries(skiplist_test gtest gtest_main)

include(GoogleTest)
gtest_discover_tests(skiplist_test)
