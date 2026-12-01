#ifndef INFERENCE_MODEL_HPP
#define INFERENCE_MODEL_HPP

#include "inference/dense.hpp"

#include <array>
#include <vector>

namespace inference {

struct DenseLayer {
    Matrix weights;
    std::vector<float> bias;
    Activation activation = Activation::identity;
};

class SequentialModel {
public:
    class Workspace {
        friend class SequentialModel;
        std::array<std::vector<float>, 2> buffers_;
    };

    // Owns the parameters. Requires at least one layer with compatible widths.
    explicit SequentialModel(std::vector<DenseLayer> layers);
    SequentialModel(const SequentialModel&) = default;
    SequentialModel(SequentialModel&&) noexcept = default;
    SequentialModel& operator=(SequentialModel other) noexcept;

    std::size_t input_features() const noexcept;
    std::size_t output_features() const noexcept;

    // Reserve hidden storage for up to max_batch rows. A workspace can be
    // reused for smaller batches. Each concurrent forward needs its own workspace.
    Workspace make_workspace(std::size_t max_batch) const;

    // Output is a separate, pre-sized [input.rows(), output_features()] Matrix.
    // A valid call overwrites it and performs no heap allocations.
    void forward_into(const Matrix& input, Matrix& output, Workspace& workspace) const;

private:
    std::vector<DenseLayer> layers_;
    std::array<std::size_t, 2> hidden_widths_{};
};

} // namespace inference

#endif
