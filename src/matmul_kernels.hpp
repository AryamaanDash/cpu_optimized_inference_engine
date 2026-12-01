#ifndef INFERENCE_MATMUL_KERNELS_HPP
#define INFERENCE_MATMUL_KERNELS_HPP

#include "inference/matrix.hpp"

namespace inference::detail {

inline void accumulate_ikj_row(const float* a, const float* b, float* c,
                               std::size_t k_size, std::size_t n, std::size_t first_col) {
    for (std::size_t k = 0; k < k_size; ++k) {
        const float a_value = a[k];
        const float* b_row = b + k * n;
        for (std::size_t j = first_col; j < n; ++j) {
            c[j] += a_value * b_row[j];
        }
    }
}

// Unchecked contiguous inner loop for the portable path and benchmark control.
Matrix matmul_ikj_contiguous(const Matrix& a, const Matrix& b);

}

#endif
