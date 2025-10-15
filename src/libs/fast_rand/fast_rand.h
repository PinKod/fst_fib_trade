//
// Created by pinkod on 10/13/25.
//

#ifndef FAST_RAND_H
#define FAST_RAND_H
#include <stddef.h>
#include <stdint.h>




size_t rnd_size_t_();
size_t fst_rnd_size_t_();
size_t ultr_fst_rnd_size_t_();
size_t try_rnd_size_t_();

typedef struct {
    size_t left;
    size_t right;
}pair_size_t;
inline pair_size_t fst_pair_rnd_size_t() {
    const pair_size_t pair = {.left = fst_rnd_size_t_(), .right = fst_rnd_size_t_()};
    return pair;
}


#endif //FAST_RAND_H
