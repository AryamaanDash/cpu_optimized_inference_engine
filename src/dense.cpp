#include "inference/dense.hpp"

#include <stdexcept>

namespace inference {

Matrix dense(const Matrix& input, const Matrix& weights, std::span<const float> bias,
             Activation activation) {
    if (input.cols() != weights.rows()) {
        throw std::invalid_argument("Input features must match weight rows");
    }
    const auto outputs = weights.cols();
    if (bias.size() != outputs) {
        throw std::invalid_argument("Bias must have one value per output");
    }
    const bool relu = activation == Activation::relu;
    if (!relu && activation != Activation::identity) {
        throw std::invalid_argument("Unsupported dense activation");
    }

    const auto batch = input.rows();
    if (batch == 0 || outputs == 0) {
        return Matrix(batch, outputs);
    }

    Matrix result = matmul_ikj(input, weights);
    auto* data = result.data();
    for (std::size_t row = 0; row < batch; ++row) {
        auto* output = data + row * outputs;
        for (std::size_t col = 0; col < outputs; ++col) {
            const float value = output[col] + bias[col];
            output[col] = relu && value <= 0.0f ? 0.0f : value;
        }
    }
    return result;
}

} // namespace inference
