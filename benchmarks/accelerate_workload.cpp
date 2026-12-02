#include "accelerate_workload.hpp"

#include <Accelerate/Accelerate.h>

#include <limits>
#include <stdexcept>

namespace accelerate_workload {
namespace {

__LAPACK_int blas_dimension(std::size_t extent) {
    if (extent > static_cast<std::size_t>(std::numeric_limits<__LAPACK_int>::max())) {
        throw std::length_error("Matrix extent exceeds the Accelerate BLAS integer range");
    }
    return static_cast<__LAPACK_int>(extent);
}

} // namespace

bool configure_single_thread() noexcept {
    if (__builtin_available(macOS 15.0, *)) {
        return BLASSetThreading(BLAS_THREADING_SINGLE_THREADED) == 0 &&
               BLASGetThreading() == BLAS_THREADING_SINGLE_THREADED;
    }
    return false;
}

inference::Matrix matmul_accelerate(const inference::Matrix& a, const inference::Matrix& b) {
    if (a.cols() != b.rows()) {
        throw std::invalid_argument("Columns of first matrix must match rows of second matrix");
    }
    if (a.rows() == 0 || a.cols() == 0 || b.cols() == 0) {
        return inference::Matrix(a.rows(), b.cols());
    }
    const auto m = blas_dimension(a.rows()), k = blas_dimension(a.cols()), n = blas_dimension(b.cols());
    inference::Matrix c(a.rows(), b.cols());
    if (n == 1) {
        cblas_sgemv(CblasRowMajor, CblasNoTrans, m, k, 1.0f, a.data(), k, b.data(), 1, 0.0f, c.data(), 1);
    } else if (m == 1) {
        cblas_sgemv(CblasRowMajor, CblasTrans, k, n, 1.0f, b.data(), n, a.data(), 1, 0.0f, c.data(), 1);
    } else {
        cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, m, n, k, 1.0f,
                    a.data(), k, b.data(), n, 0.0f, c.data(), n);
    }
    return c;
}

inference::Matrix matmul_engine(const inference::Matrix& a, const inference::Matrix& b) {
    // The Step 9 single-column control favors the reference kernel.
    return b.cols() == 1 ? inference::matmul_reference(a, b) : inference::matmul_neon(a, b);
}

} // namespace accelerate_workload
