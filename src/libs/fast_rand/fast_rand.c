//
// Created by pinkod on 10/13/25.
//

#include "fast_rand.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <threads.h>


size_t fst_rnd_size_t_() {
    thread_local static uint64_t state[4] = {319265, 31415, 3, 31415465};
    uint64_t s0 = state[0];
    uint64_t s1 = state[1];
    uint64_t s2 = state[2];
    uint64_t s3 = state[3];
    const uint64_t result = s0 + s3;

    s2 ^= s0;
    s3 ^= s1;
    s1 ^= s2;
    s0 ^= s3;

    s2 ^= s1;
    s3 ^= s2;
    s1 ^= s0;
    s0 ^= s3;

    state[0] = s0;
    state[1] = s1;
    state[2] = s2;
    state[3] = s3;

    return result;
}

size_t try_rnd_size_t_() {
    size_t result = 0;
    FILE *fp = fopen("/dev/urandom", "rb");
    if (fp) {
        fread(&result, 1, sizeof(size_t), fp);
        fclose(fp);
    } else {
        for (long unsigned int i = 0; i < sizeof(size_t) / 4; i++) {
            result = (result << 8) | (rand() & 0xFF);
        }
    }
    return result;
}

size_t rnd_size_t_() {
    return rand() % sizeof(size_t);
}

static uint64_t xorshift64_state = 1;

size_t ultr_fst_rnd_size_t_(void) {
    xorshift64_state ^= xorshift64_state >> 12;
    xorshift64_state ^= xorshift64_state << 25;
    xorshift64_state ^= xorshift64_state >> 27;
    return (size_t)(xorshift64_state * 0x2545F4914F6CDD1DULL);
}