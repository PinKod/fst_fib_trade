//
// Created by pinkod on 10/15/25.
//
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>


#include "dpdk_wrapper.h"
#include "./../../libs/fast_rand/fast_rand.h"

#define NUM_WORKER_THREADS 2

static volatile bool keep_running = true;

typedef struct {
    uint16_t port_id;
    uint16_t queue_id;
    uint64_t packets_processed;
    pthread_t thread_id;
} worker_thread_t;

worker_thread_t workers[NUM_WORKER_THREADS];

void signal_handler(int signum) {
    (void)signum;
    keep_running = false;
}

void* worker_thread(void* arg) {
    worker_thread_t* worker = (worker_thread_t*)arg;

    printf("Worker %u started on queue %u\n", worker->queue_id, worker->queue_id);

    while (keep_running) {
        struct rte_mbuf* packets[32];
        uint16_t rx_count = dpdk_rx_burst(worker->port_id, worker->queue_id,
                                        (void**)packets, 32);

        if (rx_count > 0) {
            worker->packets_processed += rx_count;

            // Process packets (your trading logic here)
            for (uint16_t i = 0; i < rx_count; i++) {
                // Example: Use fast random for some decision making
                uint32_t rand_val = fst_rnd_size_t_();
                // Your packet processing logic...
            }

            // Send packets back
            dpdk_tx_burst(worker->port_id, worker->queue_id,
                         (void**)packets, rx_count);
        }

        usleep(10); // Small yield
    }

    printf("Worker %u processed %lu packets\n",
           worker->queue_id, worker->packets_processed);
    return NULL;
}

int main(int argc, char** argv) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("Starting Advanced Fast Trade Server...\n");

    // DPDK configuration for multiple queues
    dpdk_config_t config = DPDK_CONFIG_DEFAULT;
    config.rx_queues = NUM_WORKER_THREADS;
    config.tx_queues = NUM_WORKER_THREADS;
    config.rx_ring_size = 4096;
    config.tx_ring_size = 4096;
    config.mbuf_pool_size = 32768;

    if (!dpdk_init(argc, argv, &config)) {
        fprintf(stderr, "DPDK init failed: %s\n", dpdk_get_last_error());
        return EXIT_FAILURE;
    }

    // Initialize port
    dpdk_port_t* port = dpdk_port_init(0, &config);
    if (!port || !dpdk_port_start(0)) {
        fprintf(stderr, "Port initialization failed: %s\n", dpdk_get_last_error());
        dpdk_cleanup();
        return EXIT_FAILURE;
    }

    // Start worker threads
    for (int i = 0; i < NUM_WORKER_THREADS; i++) {
        workers[i].port_id = 0;
        workers[i].queue_id = i;
        workers[i].packets_processed = 0;
        pthread_create(&workers[i].thread_id, NULL, worker_thread, &workers[i]);
    }

    printf("Server running with %d worker threads. Press Ctrl+C to stop.\n",
           NUM_WORKER_THREADS);

    // Main thread can handle control plane or statistics
    while (keep_running) {
        sleep(1);

        // Print statistics
        static uint64_t last_total = 0;
        uint64_t current_total = 0;
        for (int i = 0; i < NUM_WORKER_THREADS; i++) {
            current_total += workers[i].packets_processed;
        }

        uint64_t packets_per_sec = current_total - last_total;
        last_total = current_total;

        printf("Processing rate: %lu pps, Total: %lu packets\n",
               packets_per_sec, current_total);
    }

    // Cleanup
    printf("Shutting down...\n");

    // Wait for worker threads
    for (int i = 0; i < NUM_WORKER_THREADS; i++) {
        pthread_join(workers[i].thread_id, NULL);
    }

    dpdk_port_stop(0);
    dpdk_port_close(0);
    dpdk_cleanup();

    printf("Server shutdown complete.\n");
    return EXIT_SUCCESS;
}