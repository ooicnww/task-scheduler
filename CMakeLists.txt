cmake_minimum_required(VERSION 3.14)
project(labwork9)

set(CMAKE_CXX_STANDARD 20)

add_executable(labwork9 bin/main.cpp)

include_directories(lib)

add_subdirectory(lib/googletest)

enable_testing()

add_executable(tests tests/tests.cpp)

target_link_libraries(tests gtest gtest_main)

include(GoogleTest)
gtest_discover_tests(tests)
