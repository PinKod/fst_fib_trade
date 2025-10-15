# DPDK Library Configuration
cmake_minimum_required(VERSION 3.21)

# Find DPDK using pkg-config (if available)
find_package(PkgConfig)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(DPDK libdpdk)
endif()

if(DPDK_FOUND)
    message(STATUS "Found DPDK via pkg-config")
    set(DPDK_INCLUDE_DIR ${DPDK_INCLUDE_DIRS})
    set(DPDK_LIB_DIR ${DPDK_LIBRARY_DIRS})
    set(DPDK_LIBS ${DPDK_LIBRARIES})
else()
    # Manual DPDK detection
    find_path(DPDK_INCLUDE_DIR
            NAMES rte_eal.h
            PATHS
            /usr/include
            /usr/local/include
            /usr/include/dpdk
            /usr/local/include/dpdk
    )

    find_library(RTE_EAL_LIB rte_eal)
    find_library(RTE_ETHDEV_LIB rte_ethdev)
    find_library(RTE_MBUF_LIB rte_mbuf)
    find_library(RTE_MEMPOOL_LIB rte_mempool)

    if(DPDK_INCLUDE_DIR AND RTE_EAL_LIB)
        set(DPDK_LIBS
                ${RTE_EAL_LIB}
                ${RTE_ETHDEV_LIB}
                ${RTE_MBUF_LIB}
                ${RTE_MEMPOOL_LIB}
                pthread dl numa m
        )
    else()
        message(FATAL_ERROR "DPDK not found. Install with: sudo apt install libdpdk-dev")
    endif()
endif()

# Create static library for DPDK wrapper
add_library(dpdk_wrapper STATIC
        src/dpdk_wrapper.c
)

target_compile_options (dpdk_wrapper PRIVATE -Ofast -mssse3 -g)
target_link_options    (dpdk_wrapper PRIVATE -Ofast -mssse3 -g)

target_include_directories(dpdk_wrapper
        PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
        ${DPDK_INCLUDE_DIR}
)

target_link_libraries(dpdk_wrapper PUBLIC ${DPDK_LIBS})

target_compile_definitions(dpdk_wrapper PUBLIC
        HAVE_DPDK
)

# Install targets...
install(TARGETS dpdk_wrapper
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
)

install(DIRECTORY include/ DESTINATION include)