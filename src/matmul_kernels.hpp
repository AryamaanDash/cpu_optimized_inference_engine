#ifndef INFERENCE_MATMUL_KERNELS_HPP
#define INFERENCE_MATMUL_KERNELS_HPP

#include "inference/matrix.hpp"

namespace inference::detail {

// Unchecked contiguous inner loop for the portable path and benchmark control.
Matrix matmul_ikj_contiguous(const Matrix& a, const Matrix& b);

}

#endif
