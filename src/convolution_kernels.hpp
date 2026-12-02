#ifndef INFERENCE_CONVOLUTION_KERNELS_HPP
#define INFERENCE_CONVOLUTION_KERNELS_HPP

#include "inference/convolution.hpp"

namespace inference::detail {

using ConvolutionMultiply = Matrix (*)(const Matrix&, const Matrix&);

// Keep patch generation and allocation identical across multiplication kernels.
Conv2dOutput conv2d_im2col_with(const Matrix& input, const Matrix& weights,
                               const Conv2dOptions& options, ConvolutionMultiply multiply);

} // namespace inference::detail

#endif
