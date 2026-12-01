#include "dense_kernels.hpp"
#include "matmul_kernels.hpp"

#include <stdexcept>

namespace inference {

void detail::validate_dense_parameters(const Matrix& weights, std::span<const float> bias,
                                       Activation activation) {
    if (bias.size() != weights.cols()) {
        throw std::invalid_argument("Bias must have one value per output");
    }
    if (activation != Activation::relu && activation != Activation::identity) {
        throw std::invalid_argument("Unsupported dense activation");
    }
}

void detail::dense_accumulate(const float* input, std::size_t batch, const Matrix& weights,
                              std::span<const float> bias, Activation activation, float* output) {
    const auto outputs = weights.cols();
    if (batch == 0 || outputs == 0) {
        return;
    }
    const auto features = weights.rows();
    const auto* weight_data = weights.data();
    const bool relu = activation == Activation::relu;
    for (std::size_t row = 0; row < batch; ++row) {
        auto* result_row = output + row * outputs;
        if (features != 0) {
            accumulate_ikj_row(input + row * features, weight_data, result_row,
                               features, outputs, 0);
        }
        for (std::size_t col = 0; col < outputs; ++col) {
            const float value = result_row[col] + bias[col];
            result_row[col] = relu && value <= 0.0f ? 0.0f : value;
        }
    }
}

Matrix dense(const Matrix& input, const Matrix& weights, std::span<const float> bias,
             Activation activation) {
    if (input.cols() != weights.rows()) {
        throw std::invalid_argument("Input features must match weight rows");
    }
    detail::validate_dense_parameters(weights, bias, activation);
    Matrix result(input.rows(), weights.cols());
    detail::dense_accumulate(input.data(), input.rows(), weights, bias, activation, result.data());
    return result;
}

} // namespace inference
