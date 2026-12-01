#include "inference/quantized_model.hpp"
#include "quantization_workload.hpp"

#include <benchmark/benchmark.h>

namespace {

void BM_QuantizationFp32(benchmark::State& state) {
    const auto batch = static_cast<std::size_t>(state.range(0));
    const inference::SequentialModel model(model_workload::make_layers());
    const auto input = model_workload::make_input(batch);
    auto workspace = model.make_workspace(batch);
    inference::Matrix output(batch, model.output_features());
    for (auto _ : state) {
        model.forward_into(input, output, workspace);
        benchmark::DoNotOptimize(output.data());
        benchmark::ClobberMemory();
    }
}

void BM_QuantizationInt8(benchmark::State& state) {
    const auto batch = static_cast<std::size_t>(state.range(0));
    const auto layers = model_workload::make_layers();
    const inference::QuantizedModel model(layers);
    const auto input = model_workload::make_input(batch);
    auto workspace = model.make_workspace(batch);
    inference::Matrix output(batch, model.output_features());

    // Calculate error on exactly the input used for timing, outside the timed loop.
    const auto error = [&] {
        const inference::SequentialModel fp32(layers);
        auto fp32_workspace = fp32.make_workspace(batch);
        inference::Matrix expected(batch, fp32.output_features());
        fp32.forward_into(input, expected, fp32_workspace);
        model.forward_into(input, output, workspace);
        return quantization_workload::error(expected, output);
    }();
    if (error.max_absolute > quantization_workload::max_absolute_target ||
        error.rmse > quantization_workload::rmse_target) {
        state.SkipWithError("Quantized model missed the predefined error target");
        return;
    }
    for (auto _ : state) {
        model.forward_into(input, output, workspace);
        benchmark::DoNotOptimize(output.data());
        benchmark::ClobberMemory();
    }
    state.counters["MaxAbsoluteError"] = error.max_absolute;
    state.counters["RMSE"] = error.rmse;
}

void BM_QuantizationPrepareWeights(benchmark::State& state) {
    const auto layers = model_workload::make_layers();
    for (auto _ : state) {
        const inference::QuantizedModel model(layers);
        benchmark::DoNotOptimize(&model);
        benchmark::ClobberMemory();
    }
}

BENCHMARK(BM_QuantizationFp32)->ArgName("batch")->Arg(1)->Arg(32)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_QuantizationInt8)->ArgName("batch")->Arg(1)->Arg(32)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_QuantizationPrepareWeights)->Unit(benchmark::kMicrosecond);

} // namespace
