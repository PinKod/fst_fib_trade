//
// Created by pinkod on 10/15/25.
//

#ifndef DPDK_WRAPPER_H
#define DPDK_WRAPPER_H

#include <stdint.h>
#include <stdbool.h>

// Configuration structures
typedef struct {
    uint16_t port_id;
    uint16_t rx_queues;
    uint16_t tx_queues;
    uint32_t rx_ring_size;
    uint32_t tx_ring_size;
    uint32_t mbuf_pool_size;
    uint32_t mbuf_cache_size;
    uint32_t packet_size;
    const char* hugepage_dir;
} dpdk_config_t;

typedef struct {
    uint16_t port_id;
    void* mbuf_pool;  // Opaque pointer to struct rte_mempool
    uint64_t rx_packets;
    uint64_t tx_packets;
    uint64_t rx_bytes;
    uint64_t tx_bytes;
} dpdk_port_t;

#ifdef __cplusplus
extern "C" {
#endif

    // Core DPDK functions
    bool dpdk_init(int argc, char** argv, const dpdk_config_t* config);
    void dpdk_cleanup(void);

    // Port management
    dpdk_port_t* dpdk_port_init(uint16_t port_id, const dpdk_config_t* config);
    bool dpdk_port_start(uint16_t port_id);
    void dpdk_port_stop(uint16_t port_id);
    void dpdk_port_close(uint16_t port_id);
    void dpdk_port_stats(uint16_t port_id, uint64_t* rx, uint64_t* tx);

    // Packet operations
    int dpdk_rx_burst(uint16_t port_id, uint16_t queue_id, void** pkts, uint16_t nb_pkts);
    int dpdk_tx_burst(uint16_t port_id, uint16_t queue_id, void** pkts, uint16_t nb_pkts);
    void dpdk_free_packets(void** pkts, uint16_t nb_pkts);

    // Utility functions
    uint16_t dpdk_get_port_count(void);
    bool dpdk_is_port_up(uint16_t port_id);
    const char* dpdk_get_last_error(void);

    // Default configuration
    extern const dpdk_config_t DPDK_CONFIG_DEFAULT;

#ifdef __cplusplus
}
#endif

#endif