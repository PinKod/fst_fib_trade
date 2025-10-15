//
// Created by pinkod on 10/13/25.
//
#include <chrono>
#include <iostream>
#include <gtest/gtest.h>

extern "C" {
#include "./../fast_rand.h"
}


// Number of iterations for each test
const size_t NUM_ITERATIONS = 100000000;

// Helper function to measure execution time of a function
template <typename Func>
double measure_time(Func func) {
    auto start = std::chrono::high_resolution_clock::now();
    for (size_t i = 0; i < NUM_ITERATIONS; ++i) {
        func();
    }
    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> duration = end - start;
    return duration.count() / NUM_ITERATIONS;
}

// Test case for ultr_fst_rnd_size_t_
TEST(SpeedTest, UltrFstRndSizeT) {
    double time_taken = measure_time(ultr_fst_rnd_size_t_);
    std::cout << "ultr_fst_rnd_size_t_: " << time_taken << " seconds\n";
}

// Test case for rnd_size_t_
TEST(SpeedTest, RndSizeT) {
    double time_taken = measure_time(rnd_size_t_);
    std::cout << "rnd_size_t_: " << time_taken << " seconds\n";
}

// Test case for fst_rnd_size_t_
TEST(SpeedTest, FstRndSizeT) {
    double time_taken = measure_time(fst_rnd_size_t_);
    std::cout << "fst_rnd_size_t_: " << time_taken << " seconds\n";
}

// // Test case for try_rnd_size_t_
// TEST(SpeedTest, TryRndSizeT) {
//     double time_taken = measure_time(try_rnd_size_t_);
//     std::cout << "try_rnd_size_t_: " << time_taken << " seconds\n";
// }

TEST(SpeedTest, FstRndPairSizeT) {
    double time_taken = measure_time(fst_pair_rnd_size_t);
    std::cout << "fst_pair_rnd_size_t: " << time_taken << " seconds\n";
}

int main(int argc, char **argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}