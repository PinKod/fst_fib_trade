cmake_minimum_required(VERSION 3.21)

project(fast_rand C)

add_library(fast_rand
        STATIC
        fast_rand.c
        fast_rand.h
)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Ofast -Wall -Werror -Wextra -Wno-unused-result")

target_include_directories(fast_rand PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})


enable_testing()
add_executable(test_fast_rand tests/test_fast_rand.cpp)
target_link_libraries(test_fast_rand fast_rand gtest)
target_include_directories(test_fast_rand PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME test_fast_rand COMMAND test_fast_rand)