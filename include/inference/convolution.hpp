#ifndef INFERENCE_CONVOLUTION_HPP
#define INFERENCE_CONVOLUTION_HPP

#include "inference/matrix.hpp"

namespace inference {

struct SpatialSize {
    std::size_t height;
    std::size_t width;
};

struct Conv2dOptions {
    SpatialSize input;
    SpatialSize kernel;
    SpatialSize stride{1, 1};
    SpatialSize padding{0, 0}; // Symmetric on each axis.
};

struct Conv2dOutput {
    SpatialSize spatial;
    Matrix values; // [out_height * out_width, out_channels]
};

// FP32 cross-correlation over one image with zero padding. Input is
// [height * width, in_channels]. Weights are [kernel_height * kernel_width
// * in_channels, out_channels], with input channels varying fastest in the
// weight row index. Spatial input/kernel sizes, strides and channels are positive.
// A kernel larger than the padded extent produces zero outputs on that axis.
Conv2dOutput conv2d_reference(const Matrix& input, const Matrix& weights,
                              const Conv2dOptions& options);

// Same layout as conv2d_reference. Materializes one patch row per output pixel
// and uses the existing matmul_neon path (including its portable fallback).
Conv2dOutput conv2d_im2col(const Matrix& input, const Matrix& weights,
                           const Conv2dOptions& options);

} // namespace inference

#endif
