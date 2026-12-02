#ifndef INFERENCE_ACCELERATE_WORKLOAD_HPP
#define INFERENCE_ACCELERATE_WORKLOAD_HPP

#include "conv2d_workload.hpp"
#include "parallel_workload.hpp"

namespace accelerate_workload {

using parallel_workload::Shape;

inline constexpr std::array matmul_cases{
    parallel_workload::shapes[0], parallel_workload::shapes[1], parallel_workload::shapes[2],
    parallel_workload::shapes[3], parallel_workload::shapes[4],
    Shape{1, 256, 256}, Shape{256, 256, 1},
};

// Applies the framework's one-thread setting to the current calling thread.
bool configure_single_thread() noexcept;

inference::Matrix matmul_accelerate(const inference::Matrix& a, const inference::Matrix& b);
inference::Matrix matmul_engine(const inference::Matrix& a, const inference::Matrix& b);

} // namespace accelerate_workload

#endif
