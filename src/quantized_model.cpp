#include "inference/quantized_model.hpp"
#include "dense_kernels.hpp"
#include "quantization_kernels.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace inference {

QuantizedModel::QuantizedModel(std::span<const DenseLayer> layers) {
    if (layers.empty()) {
        throw std::invalid_argument("A quantized model needs at least one layer");
    }
    layers_.reserve(layers.size());
    for (const auto& layer : layers) {
        detail::validate_dense_parameters(layer.weights, layer.bias, layer.activation);
        const auto inputs = layer.weights.rows(), outputs = layer.weights.cols();
        detail::validate_int8_inner(inputs);
        if (!layers_.empty() && layers_.back().outputs != inputs) {
            throw std::invalid_argument("Adjacent quantized layer widths must match");
        }
        for (float bias : layer.bias) {
            if (!std::isfinite(bias)) {
                throw std::invalid_argument("Quantized model bias must be finite");
            }
        }
        const std::span weights(layer.weights.data(), inputs * outputs);
        const double scale = int8_scale(weights);
        std::vector<std::int8_t> quantized(weights.size());
        detail::quantize_finite_int8(weights, scale, quantized);
        layers_.push_back({inputs, outputs, scale, std::move(quantized), layer.bias, layer.activation});
        max_inputs_ = std::max(max_inputs_, inputs);
        max_outputs_ = std::max(max_outputs_, outputs);
    }
}

QuantizedModel& QuantizedModel::operator=(QuantizedModel other) noexcept {
    layers_.swap(other.layers_);
    std::swap(max_inputs_, other.max_inputs_);
    std::swap(max_outputs_, other.max_outputs_);
    return *this;
}

std::size_t QuantizedModel::input_features() const noexcept {
    return layers_.empty() ? 0 : layers_.front().inputs;
}

std::size_t QuantizedModel::output_features() const noexcept {
    return layers_.empty() ? 0 : layers_.back().outputs;
}

QuantizedModel::Workspace QuantizedModel::make_workspace(std::size_t max_batch) const {
    if (layers_.empty()) {
        throw std::logic_error("Cannot use a moved-from quantized model");
    }
    Workspace workspace;
    if (output_features() != 0) {
        const auto inputs = detail::quantized_elements(max_batch, max_inputs_);
        const auto outputs = detail::quantized_elements(max_batch, max_outputs_);
        if (inputs > workspace.quantized_.max_size() || outputs > workspace.accumulators_.max_size() ||
            outputs > workspace.activations_.max_size()) {
            throw std::length_error("Quantized workspace dimensions are too large");
        }
        workspace.quantized_.resize(inputs);
        workspace.accumulators_.resize(outputs);
        workspace.activations_.resize(outputs);
    }
    return workspace;
}

void QuantizedModel::forward_into(const Matrix& input, Matrix& output, Workspace& workspace) const {
    if (layers_.empty()) {
        throw std::logic_error("Cannot use a moved-from quantized model");
    }
    const auto batch = input.rows();
    if (input.cols() != input_features() || output.rows() != batch || output.cols() != output_features()) {
        throw std::invalid_argument("Input or output dimensions do not match the quantized model");
    }
    if (&input == &output) {
        throw std::invalid_argument("Quantized model output must be separate from the input");
    }
    if (batch == 0 || output.cols() == 0) {
        return;
    }
    if ((max_inputs_ != 0 && batch > workspace.quantized_.size() / max_inputs_) ||
        batch > workspace.accumulators_.size() / max_outputs_ ||
        batch > workspace.activations_.size() / max_outputs_) {
        throw std::invalid_argument("Quantized model workspace is too small for this batch");
    }

    std::span<const float> current(input.data(), batch * input.cols());
    for (const auto& layer : layers_) {
        const double scale = int8_scale(current);
        detail::quantize_finite_int8(current, scale, workspace.quantized_);
        const auto count = batch * layer.outputs;
        std::span accumulators(workspace.accumulators_.data(), count);
        std::fill(accumulators.begin(), accumulators.end(), 0);
        if (layer.inputs != 0 && count != 0) {
            detail::accumulate_int8(workspace.quantized_.data(), layer.weights.data(),
                                    accumulators.data(), batch, layer.inputs, layer.outputs);
        }
        const double output_scale = scale * layer.weight_scale;
        const bool relu = layer.activation == Activation::relu;
        std::span activations(workspace.activations_.data(), count);
        for (std::size_t row = 0; row < batch && layer.outputs != 0; ++row) {
            for (std::size_t col = 0; col < layer.outputs; ++col) {
                const auto i = row * layer.outputs + col;
                const double value = static_cast<double>(accumulators[i]) * output_scale + layer.bias[col];
                activations[i] = detail::checked_fp32(relu && value <= 0.0 ? 0.0 : value);
            }
        }
        current = activations;
    }
    // Publish the result only after every layer has produced a finite FP32 output.
    std::copy(current.begin(), current.end(), output.data());
}

} // namespace inference
