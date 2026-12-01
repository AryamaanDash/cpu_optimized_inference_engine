#ifndef INFERENCE_QUANTIZED_MODEL_HPP
#define INFERENCE_QUANTIZED_MODEL_HPP

#include "inference/model.hpp"

#include <cstdint>
#include <span>

namespace inference {

class QuantizedModel {
public:
    class Workspace {
        friend class QuantizedModel;
        std::vector<std::int8_t> quantized_;
        std::vector<std::int32_t> accumulators_;
        std::vector<float> activations_;
    };

    // Copies biases and quantizes each layer's weights once. Requires finite parameters.
    explicit QuantizedModel(std::span<const DenseLayer> layers);
    QuantizedModel(const QuantizedModel&) = default;
    QuantizedModel(QuantizedModel&&) noexcept = default;
    QuantizedModel& operator=(QuantizedModel other) noexcept;

    std::size_t input_features() const noexcept;
    std::size_t output_features() const noexcept;
    Workspace make_workspace(std::size_t max_batch) const;

    // Takes FP32 input and a separate, pre-sized FP32 output. Each layer chooses
    // one scale across its current batch. A successful call allocates nothing.
    // Use a separate workspace and output for each concurrent forward.
    void forward_into(const Matrix& input, Matrix& output, Workspace& workspace) const;

private:
    struct Layer {
        std::size_t inputs;
        std::size_t outputs;
        double weight_scale;
        std::vector<std::int8_t> weights;
        std::vector<float> bias;
        Activation activation;
    };

    std::vector<Layer> layers_;
    std::size_t max_inputs_{};
    std::size_t max_outputs_{};
};

} // namespace inference

#endif
