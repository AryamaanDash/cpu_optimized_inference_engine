#ifndef INFERENCE_MODEL_WORKLOAD_HPP
#define INFERENCE_MODEL_WORKLOAD_HPP

#include "inference/model.hpp"

#include <array>
#include <cstddef>
#include <utility>

namespace model_workload {

inline constexpr std::array<std::size_t, 5> widths{32, 64, 48, 24, 8};

inline std::vector<inference::DenseLayer> make_layers() {
    std::vector<inference::DenseLayer> layers;
    for (std::size_t i = 1; i < widths.size(); ++i) {
        inference::Matrix weights(widths[i - 1], widths[i]);
        for (std::size_t j = 0; j < weights.rows() * weights.cols(); ++j) {
            weights.data()[j] = static_cast<float>(static_cast<int>((j + i * 3) % 23) - 11) / 37.0f;
        }
        std::vector<float> bias(widths[i]);
        for (std::size_t j = 0; j < bias.size(); ++j) {
            bias[j] = static_cast<float>(static_cast<int>((j + i) % 7) - 3) / 17.0f;
        }
        const auto activation = i + 1 == widths.size() ? inference::Activation::identity
                                                       : inference::Activation::relu;
        layers.push_back({std::move(weights), std::move(bias), activation});
    }
    return layers;
}

inline inference::Matrix make_input(std::size_t batch) {
    inference::Matrix input(batch, widths.front());
    for (std::size_t i = 0; i < input.rows() * input.cols(); ++i) {
        input.data()[i] = static_cast<float>(static_cast<int>(i % 19) - 9) / 11.0f;
    }
    return input;
}

inline inference::Matrix allocate_each_layer(const inference::Matrix& input,
                                             const std::vector<inference::DenseLayer>& layers) {
    const auto& first = layers.front();
    auto output = inference::dense(input, first.weights, first.bias, first.activation);
    for (std::size_t i = 1; i < layers.size(); ++i) {
        const auto& layer = layers[i];
        output = inference::dense(output, layer.weights, layer.bias, layer.activation);
    }
    return output;
}

} // namespace model_workload

#endif
