cmake_minimum_required(VERSION 3.21)

# Create the main server executable
add_executable(fast_trade_server
        src/main.c
)

# Link with your libraries
target_link_libraries(fast_trade_server
        dpdk_wrapper
        fast_rand
)

# Include directories
target_include_directories(fast_trade_server
        PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        PUBLIC
        ${CMAKE_SOURCE_DIR}/src/libs/dpdk_lib/include
        ${CMAKE_SOURCE_DIR}/src/libs/fast_rand
)

# Install the binary
install(TARGETS fast_trade_server
        DESTINATION bin
)