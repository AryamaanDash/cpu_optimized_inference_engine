#include "matmul_kernels.hpp"
#include "parallel_workload.hpp"

#include <benchmark/benchmark.h>
#include <cstdint>

namespace {

template <bool Direct>
void measure(benchmark::State& state) {
    const auto shape = parallel_workload::shapes[static_cast<std::size_t>(state.range(0))];
    const auto limit = Direct ? 1 : static_cast<std::size_t>(state.range(1));
    const auto [a, b] = parallel_workload::make_operands(shape);
    for (auto _ : state) {
        const auto result = Direct ? inference::matmul_neon(a, b)
                                   : inference::matmul_parallel(a, b, limit);
        benchmark::DoNotOptimize(result.data());
        benchmark::ClobberMemory();
    }
    const auto effective = inference::detail::parallel_worker_count(shape.m, limit);
    state.counters["Workers"] = static_cast<double>(effective);
    const auto gflops = 2.0 * static_cast<double>(shape.m * shape.k * shape.n) / 1e9;
    state.counters["WallGFLOPS"] = benchmark::Counter(gflops, benchmark::Counter::kIsIterationInvariantRate);
}

void BM_MatmulNeonControl(benchmark::State& state) { measure<true>(state); }
void BM_MatmulParallel(benchmark::State& state) { measure<false>(state); }

void parallel_cases(benchmark::internal::Benchmark* bench) {
    bench->ArgNames({"case", "limit"});
    for (std::size_t i = 0; i < parallel_workload::shapes.size(); ++i) {
        for (auto limit : parallel_workload::worker_limits) {
            bench->Args({static_cast<std::int64_t>(i), limit});
        }
    }
}

constexpr auto last_case = static_cast<int>(parallel_workload::shapes.size() - 1);
BENCHMARK(BM_MatmulNeonControl)->ArgName("case")->DenseRange(0, last_case)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_MatmulParallel)->Apply(parallel_cases)
    ->MeasureProcessCPUTime()->UseRealTime()->Unit(benchmark::kMicrosecond);

} // namespace
