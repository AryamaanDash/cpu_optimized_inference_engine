#ifndef INFERENCE_QUANTIZATION_KERNELS_HPP
#define INFERENCE_QUANTIZATION_KERNELS_HPP

#include "inference/quantization.hpp"

#include <limits>
#include <stdexcept>

namespace inference::detail {

std::size_t quantized_elements(std::size_t rows, std::size_t cols);
void validate_int8_inner(std::size_t k);

inline float checked_fp32(double value) {
    const auto limit = static_cast<double>(std::numeric_limits<float>::max());
    if (value < -limit || value > limit) {
        throw std::overflow_error("Dequantized value is outside the FP32 range");
    }
    return static_cast<float>(value);
}

// Input has already passed the finite-value scan. The scale is positive and finite.
std::int8_t quantize_finite_int8(float value, double scale) noexcept;
void quantize_finite_int8(std::span<const float> values, double scale,
                          std::span<std::int8_t> output) noexcept;

// Positive dimensions, safe K and zero-initialized nonoverlapping output.
void accumulate_int8(const std::int8_t* a, const std::int8_t* b, std::int32_t* output,
                     std::size_t m, std::size_t k, std::size_t n) noexcept;

} // namespace inference::detail

#endif
