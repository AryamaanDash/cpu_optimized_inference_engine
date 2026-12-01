#ifndef INFERENCE_PARALLEL_WORKLOAD_HPP
#define INFERENCE_PARALLEL_WORKLOAD_HPP

#include "inference/matrix.hpp"

#include <array>

namespace parallel_workload {

struct Shape { std::size_t m, k, n; };

inline constexpr std::array shapes{
    Shape{32, 32, 32}, Shape{256, 256, 256}, Shape{512, 512, 512},
    Shape{1024, 1024, 1024}, Shape{513, 769, 255},
};
inline constexpr std::array worker_limits{1, 2, 4, 8, 11};

struct Operands {
    inference::Matrix a;
    inference::Matrix b;
};

inline Operands make_operands(Shape shape) {
    const auto [m, k, n] = shape;
    Operands operands{inference::Matrix(m, k), inference::Matrix(k, n)};
    for (std::size_t i = 0; i < m * k; ++i) {
        operands.a.data()[i] = static_cast<float>(static_cast<int>(i % 17) - 8) / 8.0f;
    }
    for (std::size_t i = 0; i < k * n; ++i) {
        operands.b.data()[i] = static_cast<float>(static_cast<int>(i % 13) - 6) / 6.0f;
    }
    return operands;
}

} // namespace parallel_workload

#endif
