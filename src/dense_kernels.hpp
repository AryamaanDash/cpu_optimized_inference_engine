#ifndef INFERENCE_DENSE_KERNELS_HPP
#define INFERENCE_DENSE_KERNELS_HPP

#include "inference/dense.hpp"

namespace inference::detail {

void validate_dense_parameters(const Matrix& weights, std::span<const float> bias,
                               Activation activation);

// Dimensions and parameters have been validated. Output starts at zero and
// has batch * weights.cols() elements. It is disjoint from all operands.
void dense_accumulate(const float* input, std::size_t batch, const Matrix& weights,
                      std::span<const float> bias, Activation activation, float* output);

} // namespace inference::detail

#endif
