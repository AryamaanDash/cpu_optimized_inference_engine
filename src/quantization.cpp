#include "quantization_kernels.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace inference {
namespace {

constexpr double max_code = 127.0;
constexpr std::int32_t largest_product = 128 * 128;

void validate_scale(double scale) {
    if (!std::isfinite(scale) || scale <= 0.0) {
        throw std::invalid_argument("INT8 scale must be finite and positive");
    }
}

} // namespace

std::size_t detail::quantized_elements(std::size_t rows, std::size_t cols) {
    if (rows != 0 && cols > std::numeric_limits<std::size_t>::max() / rows) {
        throw std::length_error("Quantized dimensions are too large");
    }
    return rows * cols;
}

void detail::validate_int8_inner(std::size_t k) {
    if (k > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max() / largest_product)) {
        throw std::length_error("INT8 reduction can overflow INT32");
    }
}

std::int8_t detail::quantize_finite_int8(float value, double scale) noexcept {
    const auto clipped = std::clamp(static_cast<double>(value) / scale, -max_code, max_code);
    return static_cast<std::int8_t>(std::round(clipped));
}

void detail::quantize_finite_int8(std::span<const float> values, double scale,
                                  std::span<std::int8_t> output) noexcept {
    for (std::size_t i = 0; i < values.size(); ++i) {
        output[i] = quantize_finite_int8(values[i], scale);
    }
}

double int8_scale(std::span<const float> values) {
    double maximum = 0.0;
    for (const auto value : values) {
        if (!std::isfinite(value)) {
            throw std::invalid_argument("INT8 quantization requires finite values");
        }
        maximum = std::max(maximum, std::abs(static_cast<double>(value)));
    }
    return maximum == 0.0 ? 1.0 : maximum / max_code;
}

std::int8_t quantize_int8(float value, double scale) {
    validate_scale(scale);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("INT8 quantization requires finite values");
    }
    return detail::quantize_finite_int8(value, scale);
}

float dequantize_int8(std::int8_t value, double scale) {
    validate_scale(scale);
    return detail::checked_fp32(static_cast<double>(value) * scale);
}

void detail::accumulate_int8(const std::int8_t* a, const std::int8_t* b, std::int32_t* output,
                             std::size_t m, std::size_t k, std::size_t n) noexcept {
    for (std::size_t row = 0; row < m; ++row) {
        auto* dst = output + row * n;
        for (std::size_t inner = 0; inner < k; ++inner) {
            const auto lhs = static_cast<std::int32_t>(a[row * k + inner]);
            const auto* rhs = b + inner * n;
            for (std::size_t col = 0; col < n; ++col) {
                dst[col] += lhs * static_cast<std::int32_t>(rhs[col]);
            }
        }
    }
}

std::vector<std::int32_t> matmul_int8(std::span<const std::int8_t> a,
                                      std::span<const std::int8_t> b,
                                      std::size_t m, std::size_t k, std::size_t n) {
    detail::validate_int8_inner(k);
    if (a.size() != detail::quantized_elements(m, k) || b.size() != detail::quantized_elements(k, n)) {
        throw std::invalid_argument("INT8 input spans do not match the matrix dimensions");
    }
    std::vector<std::int32_t> result(detail::quantized_elements(m, n));
    if (!result.empty() && k != 0) {
        detail::accumulate_int8(a.data(), b.data(), result.data(), m, k, n);
    }
    return result;
}

} // namespace inference
