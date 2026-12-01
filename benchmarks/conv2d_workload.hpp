#ifndef INFERENCE_CONV2D_WORKLOAD_HPP
#define INFERENCE_CONV2D_WORKLOAD_HPP

#include "inference/convolution.hpp"

#include <array>

namespace conv2d_workload {

struct Case {
    inference::Conv2dOptions options;
    std::size_t input_channels;
    std::size_t output_channels;
};

inline constexpr std::array cases{
    Case{{{16, 16}, {3, 3}, {1, 1}, {1, 1}}, 1, 1},
    Case{{{32, 32}, {3, 3}, {1, 1}, {1, 1}}, 8, 16},
    Case{{{24, 32}, {1, 1}}, 16, 24},
    Case{{{31, 27}, {3, 5}, {2, 1}, {1, 2}}, 8, 12},
    Case{{{48, 48}, {3, 3}, {1, 1}, {1, 1}}, 16, 32},
};

struct Operands {
    inference::Matrix input;
    inference::Matrix weights;
};

inline Operands make_operands(const Case& shape) {
    const auto& options = shape.options;
    Operands operands{
        inference::Matrix(options.input.height * options.input.width, shape.input_channels),
        inference::Matrix(options.kernel.height * options.kernel.width * shape.input_channels,
                          shape.output_channels),
    };
    auto& input = operands.input;
    auto& weights = operands.weights;
    for (std::size_t i = 0; i < input.rows() * input.cols(); ++i) {
        input.data()[i] = static_cast<float>(static_cast<int>(i % 31) - 15) / 19.0f;
    }
    for (std::size_t i = 0; i < weights.rows() * weights.cols(); ++i) {
        weights.data()[i] = static_cast<float>(static_cast<int>(i % 23) - 11) / 17.0f;
    }
    return operands;
}

} // namespace conv2d_workload

#endif
