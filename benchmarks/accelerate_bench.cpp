#include "accelerate_workload.hpp"
#include "convolution_kernels.hpp"

#include <benchmark/benchmark.h>

namespace {

template <auto Multiply>
void measure_matmul(benchmark::State& state) {
    if (!accelerate_workload::configure_single_thread()) {
        state.SkipWithError("Could not verify one-thread Accelerate mode (requires macOS 15 or later)");
        return;
    }
    const auto shape = accelerate_workload::matmul_cases[static_cast<std::size_t>(state.range(0))];
    const auto [a, b] = parallel_workload::make_operands(shape);
    for (auto _ : state) {
        const auto result = Multiply(a, b);
        benchmark::DoNotOptimize(result.data());
        benchmark::ClobberMemory();
    }
    state.counters["BlasThreadLimit"] = 1.0;
}

template <auto Multiply>
void measure_convolution(benchmark::State& state) {
    if (!accelerate_workload::configure_single_thread()) {
        state.SkipWithError("Could not verify one-thread Accelerate mode (requires macOS 15 or later)");
        return;
    }
    const auto& shape = conv2d_workload::cases[static_cast<std::size_t>(state.range(0))];
    const auto [input, weights] = conv2d_workload::make_operands(shape);
    for (auto _ : state) {
        const auto output = inference::detail::conv2d_im2col_with(input, weights, shape.options, Multiply);
        benchmark::DoNotOptimize(output.values.data());
        benchmark::ClobberMemory();
    }
    state.counters["BlasThreadLimit"] = 1.0;
}

void BM_MatmulEngine(benchmark::State& state) { measure_matmul<accelerate_workload::matmul_engine>(state); }
void BM_MatmulAccelerate(benchmark::State& state) { measure_matmul<accelerate_workload::matmul_accelerate>(state); }
void BM_Conv2dEngine(benchmark::State& state) { measure_convolution<inference::matmul_neon>(state); }
void BM_Conv2dAccelerate(benchmark::State& state) {
    measure_convolution<accelerate_workload::matmul_accelerate>(state);
}

constexpr auto last_matmul = static_cast<int>(accelerate_workload::matmul_cases.size() - 1);
constexpr auto last_convolution = static_cast<int>(conv2d_workload::cases.size() - 1);
BENCHMARK(BM_MatmulEngine)->ArgName("case")->DenseRange(0, last_matmul)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_MatmulAccelerate)->ArgName("case")->DenseRange(0, last_matmul)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_Conv2dEngine)->ArgName("case")->DenseRange(0, last_convolution)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_Conv2dAccelerate)->ArgName("case")->DenseRange(0, last_convolution)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);

} // namespace
