#ifndef INFERENCE_QUANTIZATION_WORKLOAD_HPP
#define INFERENCE_QUANTIZATION_WORKLOAD_HPP

#include "model_workload.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace quantization_workload {

inline constexpr double max_absolute_target = 0.05;
inline constexpr double rmse_target = 0.015;

struct Error { double max_absolute, rmse; };

inline Error error(const inference::Matrix& expected, const inference::Matrix& actual) {
    const auto count = expected.rows() * expected.cols();
    double max_absolute = 0.0, squares = 0.0;
    for (std::size_t i = 0; i < count; ++i) {
        const double difference = static_cast<double>(actual.data()[i]) - expected.data()[i];
        if (!std::isfinite(difference)) {
            const double infinity = std::numeric_limits<double>::infinity();
            return {infinity, infinity};
        }
        max_absolute = std::max(max_absolute, std::abs(difference));
        squares += difference * difference;
    }
    return {max_absolute, count == 0 ? 0.0 : std::sqrt(squares / static_cast<double>(count))};
}

} // namespace quantization_workload

#endif
