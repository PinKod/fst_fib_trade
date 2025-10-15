//
// Created by pinkod on 10/15/25.
//
#include "dpdk_wrapper.h"
#include <stdio.h>
#include <string.h>

// DPDK headers - only included in this implementation file
#include <rte_eal.h>
#include <rte_errno.h>
#include <rte_ethdev.h>
#include <rte_mbuf.h>
#include <rte_mempool.h>

const dpdk_config_t DPDK_CONFIG_DEFAULT = {
    .port_id = 0,
    .rx_queues = 1,
    .tx_queues = 1,
    .rx_ring_size = 1024,
    .tx_ring_size = 1024,
    .mbuf_pool_size = 8192,
    .mbuf_cache_size = 256,
    .packet_size = RTE_MBUF_DEFAULT_BUF_SIZE,
    .hugepage_dir = "/mnt/huge"
};

static char last_error[256] = {0};

static void set_last_error(const char* error) {
    snprintf(last_error, sizeof(last_error), "%s", error);
}

bool dpdk_init(int argc, char** argv, const dpdk_config_t* config) {
    // Initialize EAL
    int ret = rte_eal_init(argc, argv);
    if (ret < 0) {
        set_last_error("Failed to initialize EAL");
        return false;
    }

    // Check available ports
    uint16_t nb_ports = rte_eth_dev_count_avail();
    if (nb_ports == 0) {
        set_last_error("No Ethernet ports available");
        return false;
    }

    return true;
}

void dpdk_cleanup(void) {
    rte_eal_cleanup();
}

dpdk_port_t* dpdk_port_init(uint16_t port_id, const dpdk_config_t* config) {
    static dpdk_port_t port;

    // Create mbuf pool
    char pool_name[32];
    snprintf(pool_name, sizeof(pool_name), "mbuf_pool_%u", port_id);

    struct rte_mempool* mbuf_pool = rte_pktmbuf_pool_create(
        pool_name, config->mbuf_pool_size,
        config->mbuf_cache_size, 0, config->packet_size,
        rte_socket_id());

    if (!mbuf_pool) {
        set_last_error("Failed to create mbuf pool");
        return NULL;
    }

    // Configure Ethernet device
    struct rte_eth_conf port_conf = {
        .rxmode = {
            .mtu = config->packet_size - RTE_ETHER_CRC_LEN,
            .max_lro_pkt_size = config->packet_size,
        },
        .txmode = {
            .mq_mode = RTE_ETH_MQ_TX_NONE,
        }
    };

    // Configure the device
    int ret = rte_eth_dev_configure(port_id, config->rx_queues,
                                   config->tx_queues, &port_conf);
    if (ret != 0) {
        set_last_error("Failed to configure Ethernet device");
        rte_mempool_free(mbuf_pool);
        return NULL;
    }

    // Setup RX queues
    for (int q = 0; q < config->rx_queues; q++) {
        ret = rte_eth_rx_queue_setup(port_id, q, config->rx_ring_size,
                                   rte_eth_dev_socket_id(port_id),
                                   NULL, mbuf_pool);
        if (ret < 0) {
            set_last_error("Failed to setup RX queue");
            rte_mempool_free(mbuf_pool);
            return NULL;
        }
    }

    // Setup TX queues
    for (int q = 0; q < config->tx_queues; q++) {
        ret = rte_eth_tx_queue_setup(port_id, q, config->tx_ring_size,
                                   rte_eth_dev_socket_id(port_id), NULL);
        if (ret < 0) {
            set_last_error("Failed to setup TX queue");
            rte_mempool_free(mbuf_pool);
            return NULL;
        }
    }

    port.port_id = port_id;
    port.mbuf_pool = mbuf_pool;
    port.rx_packets = 0;
    port.tx_packets = 0;
    port.rx_bytes = 0;
    port.tx_bytes = 0;

    return &port;
}

bool dpdk_port_start(uint16_t port_id) {
    int ret = rte_eth_dev_start(port_id);
    if (ret < 0) {
        set_last_error("Failed to start Ethernet port");
        return false;
    }

    // Enable promiscuous mode for testing
    rte_eth_promiscuous_enable(port_id);
    return true;
}

void dpdk_port_stop(uint16_t port_id) {
    rte_eth_dev_stop(port_id);
}

void dpdk_port_close(uint16_t port_id) {
    rte_eth_dev_close(port_id);
}

void dpdk_port_stats(uint16_t port_id, uint64_t* rx, uint64_t* tx) {
    struct rte_eth_stats stats;
    if (rte_eth_stats_get(port_id, &stats) == 0) {
        if (rx) *rx = stats.ipackets;
        if (tx) *tx = stats.opackets;
    }
}

int dpdk_rx_burst(uint16_t port_id, uint16_t queue_id, void** pkts, uint16_t nb_pkts) {
    return rte_eth_rx_burst(port_id, queue_id, (struct rte_mbuf**)pkts, nb_pkts);
}

int dpdk_tx_burst(uint16_t port_id, uint16_t queue_id, void** pkts, uint16_t nb_pkts) {
    return rte_eth_tx_burst(port_id, queue_id, (struct rte_mbuf**)pkts, nb_pkts);
}

void dpdk_free_packets(void** pkts, uint16_t nb_pkts) {
    for (uint16_t i = 0; i < nb_pkts; i++) {
        if (pkts[i]) {
            rte_pktmbuf_free((struct rte_mbuf*)pkts[i]);
        }
    }
}

uint16_t dpdk_get_port_count(void) {
    return rte_eth_dev_count_avail();
}

bool dpdk_is_port_up(uint16_t port_id) {
    struct rte_eth_link link;
    rte_eth_link_get(port_id, &link);
    return link.link_status == RTE_ETH_LINK_UP;
}

const char* dpdk_get_last_error(void) {
    return last_error;
}
