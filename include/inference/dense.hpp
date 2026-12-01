#ifndef INFERENCE_DENSE_HPP
#define INFERENCE_DENSE_HPP

#include "inference/matrix.hpp"

#include <span>

namespace inference {

enum class Activation {
    identity,
    relu,
};

// Returns activation(input * weights + bias) in a fresh [batch, outputs] matrix.
// Input is [batch, features], weights is [features, outputs], and bias has one
// value per output. A zero-feature input produces activated bias for each row.
// Throws std::invalid_argument for incompatible shapes or an invalid activation.
Matrix dense(const Matrix& input, const Matrix& weights, std::span<const float> bias,
             Activation activation = Activation::identity);

} // namespace inference

#endif
