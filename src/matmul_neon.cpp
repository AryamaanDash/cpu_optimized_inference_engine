#include "matmul_kernels.hpp"

#include <stdexcept>

#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace inference {
namespace {

void accumulate_row(const float* a, const float* b, float* c,
                    std::size_t k_size, std::size_t n, std::size_t first_col) {
    for (std::size_t k = 0; k < k_size; ++k) {
        const float a_value = a[k];
        const float* b_row = b + k * n;
        for (std::size_t j = first_col; j < n; ++j) {
            c[j] += a_value * b_row[j];
        }
    }
}

#if defined(__aarch64__) && defined(__ARM_NEON)
constexpr std::size_t tile_rows = 4;
constexpr std::size_t lanes = 4;
constexpr std::size_t tile_vectors = 4;
constexpr std::size_t tile_cols = lanes * tile_vectors;

template <std::size_t Rows, std::size_t Vectors>
void multiply_tile(const float* a, const float* b, float* c,
                   std::size_t k_size, std::size_t n) {
    // Each accumulator covers four output columns and stays live throughout K.
    float32x4_t sums[Rows][Vectors]{};
    for (std::size_t k = 0; k < k_size; ++k) {
        float32x4_t b_vectors[Vectors];
        for (std::size_t v = 0; v < Vectors; ++v) {
            b_vectors[v] = vld1q_f32(b + k * n + v * lanes);
        }
        for (std::size_t i = 0; i < Rows; ++i) {
            const float a_value = a[i * k_size + k];
            for (std::size_t v = 0; v < Vectors; ++v) {
                sums[i][v] = vfmaq_n_f32(sums[i][v], b_vectors[v], a_value);
            }
        }
    }
    for (std::size_t i = 0; i < Rows; ++i) {
        for (std::size_t v = 0; v < Vectors; ++v) {
            vst1q_f32(c + i * n + v * lanes, sums[i][v]);
        }
    }
}

template <std::size_t Rows>
void multiply_rows(const float* a, const float* b, float* c,
                   std::size_t k_size, std::size_t n) {
    const auto full_cols = n - n % tile_cols;
    const auto vector_cols = n - n % lanes;
    for (std::size_t j = 0; j < full_cols; j += tile_cols) {
        multiply_tile<Rows, tile_vectors>(a, b + j, c + j, k_size, n);
    }
    for (std::size_t j = full_cols; j < vector_cols; j += lanes) {
        multiply_tile<Rows, 1>(a, b + j, c + j, k_size, n);
    }
    if (vector_cols < n) {
        for (std::size_t i = 0; i < Rows; ++i) {
            accumulate_row(a + i * k_size, b, c + i * n, k_size, n, vector_cols);
        }
    }
}
#endif

template <bool UseNeon>
Matrix multiply(const Matrix& a, const Matrix& b) {
    if (a.cols() != b.rows()) {
        throw std::invalid_argument("Columns of first matrix must match rows of second matrix");
    }
    const auto m = a.rows(), k_size = a.cols(), n = b.cols();
    Matrix result(m, n);
    if (m == 0 || n == 0 || k_size == 0) {
        return result;
    }
    const auto* a_data = a.data();
    const auto* b_data = b.data();
    auto* c_data = result.data();

#if defined(__aarch64__) && defined(__ARM_NEON)
    if constexpr (UseNeon) {
        if (n >= lanes) {
            const auto full_rows = m - m % tile_rows;
            for (std::size_t i = 0; i < full_rows; i += tile_rows) {
                multiply_rows<tile_rows>(a_data + i * k_size, b_data, c_data + i * n,
                                         k_size, n);
            }
            for (std::size_t i = full_rows; i < m; ++i) {
                multiply_rows<1>(a_data + i * k_size, b_data, c_data + i * n, k_size, n);
            }
            return result;
        }
    }
#endif
    for (std::size_t i = 0; i < m; ++i) {
        accumulate_row(a_data + i * k_size, b_data, c_data + i * n, k_size, n, 0);
    }
    return result;
}

} // namespace

Matrix detail::matmul_ikj_contiguous(const Matrix& a, const Matrix& b) {
    return multiply<false>(a, b);
}

Matrix matmul_neon(const Matrix& a, const Matrix& b) {
#if defined(__aarch64__) && defined(__ARM_NEON)
    return multiply<true>(a, b);
#else
    return detail::matmul_ikj_contiguous(a, b);
#endif
}

} // namespace inference
