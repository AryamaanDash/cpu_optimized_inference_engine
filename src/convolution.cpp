#include "convolution_kernels.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <vector>

namespace inference {
namespace {

std::size_t checked_product(std::size_t a, std::size_t b) {
    if (a != 0 && b > std::numeric_limits<std::size_t>::max() / a) {
        throw std::length_error("Convolution dimensions are too large");
    }
    return a * b;
}

std::size_t output_extent(std::size_t input, std::size_t kernel,
                          std::size_t stride, std::size_t padding) {
    if (input == 0 || kernel == 0 || stride == 0) {
        throw std::invalid_argument("Input, kernel and stride dimensions must be positive");
    }
    if (padding > (std::numeric_limits<std::size_t>::max() - input) / 2) {
        throw std::length_error("Padded convolution extent is too large");
    }
    const auto padded = input + 2 * padding;
    return padded < kernel ? 0 : (padded - kernel) / stride + 1;
}

SpatialSize validate(const Matrix& input, const Matrix& weights, const Conv2dOptions& options) {
    const SpatialSize output{
        output_extent(options.input.height, options.kernel.height,
                      options.stride.height, options.padding.height),
        output_extent(options.input.width, options.kernel.width,
                      options.stride.width, options.padding.width),
    };
    if (input.cols() == 0 || weights.cols() == 0) {
        throw std::invalid_argument("Convolution channels must be positive");
    }
    if (input.rows() != checked_product(options.input.height, options.input.width)) {
        throw std::invalid_argument("Input rows must match the number of input pixels");
    }
    const auto kernel_pixels = checked_product(options.kernel.height, options.kernel.width);
    if (weights.rows() != checked_product(kernel_pixels, input.cols())) {
        throw std::invalid_argument("Weight rows must match the kernel size and input channels");
    }
    return output;
}

std::size_t output_pixels(SpatialSize spatial, std::size_t channels) {
    const auto pixels = checked_product(spatial.height, spatial.width);
    if (pixels > std::vector<float>{}.max_size() / channels) {
        throw std::length_error("Convolution output dimensions are too large");
    }
    return pixels;
}

const float* source_pixel(const float* input, std::size_t channels,
                          std::size_t padded_y, std::size_t padded_x,
                          const Conv2dOptions& options) {
    if (padded_y < options.padding.height || padded_x < options.padding.width) {
        return nullptr;
    }
    const auto y = padded_y - options.padding.height;
    const auto x = padded_x - options.padding.width;
    if (y >= options.input.height || x >= options.input.width) {
        return nullptr;
    }
    return input + (y * options.input.width + x) * channels;
}

} // namespace

Conv2dOutput conv2d_reference(const Matrix& input, const Matrix& weights,
                              const Conv2dOptions& options) {
    const auto spatial = validate(input, weights, options);
    const auto pixels = output_pixels(spatial, weights.cols());
    Conv2dOutput output{spatial, Matrix(pixels, weights.cols())};
    if (pixels == 0) {
        return output;
    }

    const auto in_channels = input.cols();
    const auto out_channels = weights.cols();
    const auto* input_data = input.data();
    const auto* kernel_data = weights.data();
    auto* output_data = output.values.data();
    for (std::size_t y = 0; y < spatial.height; ++y) {
        const auto start_y = y * options.stride.height;
        for (std::size_t x = 0; x < spatial.width; ++x) {
            const auto start_x = x * options.stride.width;
            for (std::size_t out = 0; out < out_channels; ++out) {
                float sum = 0.0f;
                for (std::size_t ky = 0; ky < options.kernel.height; ++ky) {
                    for (std::size_t kx = 0; kx < options.kernel.width; ++kx) {
                        const auto* pixel = source_pixel(input_data, in_channels,
                                                         start_y + ky, start_x + kx, options);
                        const auto tap = (ky * options.kernel.width + kx) * in_channels;
                        const auto* coefficients = kernel_data + tap * out_channels + out;
                        for (std::size_t in = 0; in < in_channels; ++in) {
                            const float value = pixel ? pixel[in] : 0.0f;
                            sum += value * coefficients[in * out_channels];
                        }
                    }
                }
                output_data[(y * spatial.width + x) * out_channels + out] = sum;
            }
        }
    }
    return output;
}

Conv2dOutput detail::conv2d_im2col_with(const Matrix& input, const Matrix& weights,
                                        const Conv2dOptions& options, ConvolutionMultiply multiply) {
    const auto spatial = validate(input, weights, options);
    const auto pixels = output_pixels(spatial, weights.cols());
    if (pixels == 0) {
        return {spatial, Matrix(pixels, weights.cols())};
    }

    const auto channels = input.cols();
    const auto patch_size = weights.rows();
    Matrix patches(pixels, patch_size);
    const auto* input_data = input.data();
    auto* patch = patches.data();
    for (std::size_t y = 0; y < spatial.height; ++y) {
        const auto start_y = y * options.stride.height;
        for (std::size_t x = 0; x < spatial.width; ++x) {
            const auto start_x = x * options.stride.width;
            for (std::size_t ky = 0; ky < options.kernel.height; ++ky) {
                for (std::size_t kx = 0; kx < options.kernel.width; ++kx) {
                    const auto* pixel = source_pixel(input_data, channels,
                                                     start_y + ky, start_x + kx, options);
                    if (pixel) {
                        const auto tap = (ky * options.kernel.width + kx) * channels;
                        std::copy_n(pixel, channels, patch + tap);
                    }
                }
            }
            patch += patch_size;
        }
    }
    return {spatial, multiply(patches, weights)};
}

Conv2dOutput conv2d_im2col(const Matrix& input, const Matrix& weights,
                           const Conv2dOptions& options) {
    return detail::conv2d_im2col_with(input, weights, options, matmul_neon);
}

} // namespace inference
