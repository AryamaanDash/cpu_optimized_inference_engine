#include "conv2d_workload.hpp"

#include <benchmark/benchmark.h>

namespace {

template <auto Convolve, bool Lowered>
void measure(benchmark::State& state) {
    const auto& shape = conv2d_workload::cases[static_cast<std::size_t>(state.range(0))];
    const auto operands = conv2d_workload::make_operands(shape);

    // Probe geometry before timing. Payload excludes input, weights and allocator overhead.
    std::size_t output_pixels;
    {
        const auto output = Convolve(operands.input, operands.weights, shape.options);
        output_pixels = output.values.rows();
    }
    const auto output_bytes = output_pixels * shape.output_channels * sizeof(float);
    const auto temporary_bytes = Lowered ? output_pixels * operands.weights.rows() * sizeof(float) : 0;

    for (auto _ : state) {
        const auto output = Convolve(operands.input, operands.weights, shape.options);
        benchmark::DoNotOptimize(output.values.data());
        benchmark::ClobberMemory();
    }
    state.counters["OutputBytes"] = static_cast<double>(output_bytes);
    state.counters["TemporaryBytes"] = static_cast<double>(temporary_bytes);
    state.counters["PeakOutputAndTempBytes"] = static_cast<double>(output_bytes + temporary_bytes);
}

void BM_Conv2dReference(benchmark::State& state) {
    measure<inference::conv2d_reference, false>(state);
}

void BM_Conv2dIm2col(benchmark::State& state) {
    measure<inference::conv2d_im2col, true>(state);
}

constexpr auto last_case = static_cast<int>(conv2d_workload::cases.size() - 1);
BENCHMARK(BM_Conv2dReference)->ArgName("case")->DenseRange(0, last_case)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_Conv2dIm2col)->ArgName("case")->DenseRange(0, last_case)->Unit(benchmark::kMicrosecond);

} // namespace
