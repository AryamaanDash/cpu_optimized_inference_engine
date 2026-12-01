#ifndef INFERENCE_QUANTIZATION_HPP
#define INFERENCE_QUANTIZATION_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace inference {

// Symmetric quantization with zero point 0 and codes [-127, 127]. The scale
// maps the largest absolute finite value to 127; empty and all-zero inputs use 1.
double int8_scale(std::span<const float> values);
std::int8_t quantize_int8(float value, double scale);
float dequantize_int8(std::int8_t value, double scale);

// Flat row-major [m,k] times [k,n], with an owning [m,n] accumulator result.
// Supports the full signed INT8 range and rejects K > 131071 before computing.
std::vector<std::int32_t> matmul_int8(std::span<const std::int8_t> a,
                                      std::span<const std::int8_t> b,
                                      std::size_t m, std::size_t k, std::size_t n);

} // namespace inference

#endif
