cmake_minimum_required(VERSION 3.14)
project(EAE_Firmware CXX C)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(main main.cpp pid.c)
target_include_directories(main PRIVATE headers)
target_link_libraries(main PRIVATE Threads::Threads)

add_executable(tcp_client tcp_client.c)

# From https://google.github.io/googletest/quickstart-cmake.html
include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(googletest)
enable_testing()
add_executable(test_pid tests/test_pid.cpp pid.c)
target_include_directories(test_pid PRIVATE headers)
target_link_libraries(test_pid PRIVATE gtest_main)

include(GoogleTest)
gtest_discover_tests(test_pid)