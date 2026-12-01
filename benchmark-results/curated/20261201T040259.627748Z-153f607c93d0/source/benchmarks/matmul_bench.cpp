#include "inference/matrix.hpp"
#include "matmul_kernels.hpp"

#include <benchmark/benchmark.h>
#include <cstddef>

template <auto Multiply>
static void MatmulAllocationIncluded(benchmark::State& state){

  const auto m = static_cast<std::size_t>(state.range(0));
  const auto k = static_cast<std::size_t>(state.range(1));
  const auto n = static_cast<std::size_t>(state.range(2));

  inference::Matrix a(m, k);
  inference::Matrix b(k, n);

  for(std::size_t i = 0; i < m * k; ++i){
    a.data()[i] = static_cast<float>(static_cast<int>(i % 17) - 8) / 8.0f;
  }

  for(std::size_t i = 0; i < k * n; ++i)
    b.data()[i] = static_cast<float>(static_cast<int>(i % 13) - 6) / 6.0f;

  for(auto _ : state){
    auto result = Multiply(a, b);

    auto* output = result.data();
    benchmark::DoNotOptimize(output);
    benchmark::ClobberMemory();
  }

  const double flops_per_matmul = 2.0 * static_cast<double>(m) * static_cast<double>(k) * static_cast<double>(n);

  state.counters["GFLOPS"] = benchmark::Counter(
    flops_per_matmul / 1e9,
    benchmark::Counter::kIsIterationInvariantRate
  );
  // flops_per_matmul / 1e9 supplies the number of GFLOPs per iteration
  // kIsIterationInvariantRate tells Google Benchmark that every iteration performs that same amount of work
  // The framework multiplies by the iteration count and divides by measured duration producing GFLOP/s.
}

static void BM_MatmulReferenceAllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<inference::matmul_reference>(state);
}

static void BM_MatmulIkjAllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<inference::matmul_ikj>(state);
}

static void MatmulShapes(benchmark::internal::Benchmark* benchmark) {
  benchmark->ArgNames({"M","K","N"})
  ->Args({1, 1, 1})
  ->Args({32, 32, 32})
  ->Args({128, 128, 128})
  ->Args({256, 256, 256})
  ->Args({512, 512, 512})
  ->Args({129, 257, 131})
  ->Args({63,65,67})
  ->Args({1, 256, 256})
  ->Args({256,256,1})
  ->Unit(benchmark::kMicrosecond);
  for (const int size: {64, 128, 255, 257, 512, 1024}){
    benchmark->Args({1, size, size});
    benchmark->Args({size, size, 1});
  }
  // Hold M and K fixed while varying B stride and output-row width.
  for (const int width : {1, 4, 16, 17, 64, 255, 256, 257, 512, 1024}) {
    benchmark->Args({32, 256, width});
  }

}

BENCHMARK(BM_MatmulReferenceAllocationIncluded)->Apply(MatmulShapes);
BENCHMARK(BM_MatmulIkjAllocationIncluded)->Apply(MatmulShapes);

static void BM_MatmulIkjContiguousAllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<inference::detail::matmul_ikj_contiguous>(state);
}

BENCHMARK(BM_MatmulIkjContiguousAllocationIncluded)->Apply(MatmulShapes);

#if defined(__aarch64__) && defined(__ARM_NEON)
static void BM_MatmulNeonAllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<inference::matmul_neon>(state);
}

BENCHMARK(BM_MatmulNeonAllocationIncluded)->Apply(MatmulShapes);
#endif

// Wrappers select configuration outside the kernel without indirect dispatch.
template <std::size_t BM, std::size_t BK, std::size_t BN>
static inference::Matrix Blocked(const inference::Matrix& a, const inference::Matrix& b) {
  return inference::matmul_blocked(a, b, {BM, BK, BN});
}

static void BM_MatmulBlocked8x32x64AllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<Blocked<8, 32, 64>>(state);
}
static void BM_MatmulBlocked16x32x64AllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<Blocked<16, 32, 64>>(state);
}
static void BM_MatmulBlocked16x64x64AllocationIncluded(benchmark::State& state) {
  MatmulAllocationIncluded<Blocked<16, 64, 64>>(state);
}
BENCHMARK(BM_MatmulBlocked8x32x64AllocationIncluded)->Apply(MatmulShapes);
BENCHMARK(BM_MatmulBlocked16x32x64AllocationIncluded)->Apply(MatmulShapes);
BENCHMARK(BM_MatmulBlocked16x64x64AllocationIncluded)->Apply(MatmulShapes);
