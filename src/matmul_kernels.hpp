#ifndef INFERENCE_MATMUL_KERNELS_HPP
#define INFERENCE_MATMUL_KERNELS_HPP

#include "inference/matrix.hpp"

namespace inference::detail {

inline constexpr std::size_t neon_tile_rows = 4;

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

// All sizes are positive and validated. Output is zero-initialized and
// disjoint from the input operands. Each pointer starts at its first row.
void accumulate_neon_rows(const float* a, const float* b, float* output,
                          std::size_t rows, std::size_t inner, std::size_t cols) noexcept;

std::size_t parallel_worker_count(std::size_t rows, std::size_t max_workers) noexcept;

}

#endif
