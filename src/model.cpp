#include "inference/model.hpp"
#include "dense_kernels.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace inference {

SequentialModel::SequentialModel(std::vector<DenseLayer> layers) : layers_(std::move(layers)) {
    if (layers_.empty()) {
        throw std::invalid_argument("A sequential model needs at least one layer");
    }
    for (std::size_t i = 0; i < layers_.size(); ++i) {
        const auto& layer = layers_[i];
        detail::validate_dense_parameters(layer.weights, layer.bias, layer.activation);
        if (i + 1 < layers_.size()) {
            const auto width = layer.weights.cols();
            if (width != layers_[i + 1].weights.rows()) {
                throw std::invalid_argument("Adjacent model layer widths must match");
            }
            hidden_widths_[i % 2] = std::max(hidden_widths_[i % 2], width);
        }
    }
}

SequentialModel& SequentialModel::operator=(SequentialModel other) noexcept {
    layers_.swap(other.layers_);
    hidden_widths_.swap(other.hidden_widths_);
    return *this;
}

std::size_t SequentialModel::input_features() const noexcept {
    return layers_.empty() ? 0 : layers_.front().weights.rows();
}

std::size_t SequentialModel::output_features() const noexcept {
    return layers_.empty() ? 0 : layers_.back().weights.cols();
}

SequentialModel::Workspace SequentialModel::make_workspace(std::size_t max_batch) const {
    if (layers_.empty()) {
        throw std::logic_error("Cannot use a moved-from sequential model");
    }
    Workspace workspace;
    if (output_features() == 0) {
        return workspace;
    }
    for (std::size_t i = 0; i < hidden_widths_.size(); ++i) {
        const auto width = hidden_widths_[i];
        auto& buffer = workspace.buffers_[i];
        if (width != 0 && max_batch > buffer.max_size() / width) {
            throw std::length_error("Model workspace dimensions are too large");
        }
        buffer.resize(max_batch * width);
    }
    return workspace;
}

void SequentialModel::forward_into(const Matrix& input, Matrix& output, Workspace& workspace) const {
    if (layers_.empty()) {
        throw std::logic_error("Cannot use a moved-from sequential model");
    }
    const auto batch = input.rows();
    if (input.cols() != input_features() || output.rows() != batch || output.cols() != output_features()) {
        throw std::invalid_argument("Input or output dimensions do not match the model");
    }
    if (&input == &output) {
        throw std::invalid_argument("Model output must be separate from the input");
    }
    if (batch == 0 || output.cols() == 0) {
        return;
    }
    for (std::size_t i = 0; i < hidden_widths_.size(); ++i) {
        const auto width = hidden_widths_[i];
        if (width != 0 && batch > workspace.buffers_[i].size() / width) {
            throw std::invalid_argument("Model workspace is too small for this batch");
        }
    }

    const float* current = input.data();
    for (std::size_t i = 0; i < layers_.size(); ++i) {
        const auto& layer = layers_[i];
        float* next = i + 1 == layers_.size() ? output.data() : workspace.buffers_[i % 2].data();
        const auto count = batch * layer.weights.cols();
        if (count != 0) {
            std::fill_n(next, count, 0.0f);
        }
        detail::dense_accumulate(current, batch, layer.weights, layer.bias, layer.activation, next);
        current = next;
    }
}

} // namespace inference
