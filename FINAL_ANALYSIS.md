# Step 15 — Apple Accelerate comparison and final analysis

**Step 15 is complete.** With one worker on each side, Accelerate was
15.16–15.57× as fast as the engine on the 1024×1024×1024 product and
2.67–2.72× as fast on the largest full im2col convolution. The engine had
lower median latency on the 1×1 convolution in both runs. Both implementations
passed the independent FP64 accuracy check on all 12 workloads.

The comparison uses the engine's FP32 matrix products and complete im2col
convolution calls. The optional macOS benchmark links Apple Accelerate and
sets the BLAS thread budget to one on each calling thread. It reads the setting
back before timing. The engine uses one worker in every case. [Apple BLAS threading API](https://developer.apple.com/documentation/accelerate/blassetthreading(_:))

## Workloads and timing

Matrix inputs and outputs use the engine's contiguous row-major layout. The
Accelerate adapter calls `cblas_sgemm` for matrix-matrix products and
`cblas_sgemv` for vector products, with alpha 1 and beta 0. The row-vector
comparison passes a transpose flag to BLAS while keeping the original storage.
The engine uses its NEON kernel for wider outputs and the faster Step 9 reference
kernel for the single-column matrix product. [Apple SGEMM](https://developer.apple.com/documentation/accelerate/cblas_sgemm(_:_:_:_:_:_:_:_:_:_:_:_:_:_:)),
[Apple SGEMV](https://developer.apple.com/documentation/accelerate/cblas_sgemv(_:_:_:_:_:_:_:_:_:_:_:_:)),
[Step 9 shape controls](SIMD.md#results)

The matrix benchmark includes output allocation, zeroing, multiplication, and
output destruction for both implementations. Convolution uses the same
patch-generation function with each multiplication backend. It includes patch
allocation, filling, and destruction, as well as the result costs. Inputs and
weights are prepared before timing. The two implementations receive identical
inputs and weight layouts. Wall time is the primary latency measure and CPU
time covers the process. The reported comparisons cover warm steady-state calls.

| Matrix case | (M,K,N) | Engine kernel | Accelerate routine |
|---:|---|---|---|
| 0 | (32,32,32) | NEON | SGEMM |
| 1 | (256,256,256) | NEON | SGEMM |
| 2 | (512,512,512) | NEON | SGEMM |
| 3 | (1024,1024,1024) | NEON | SGEMM |
| 4 | (513,769,255) | NEON | SGEMM |
| 5 | (1,256,256) | NEON | SGEMV, transpose flag |
| 6 | (256,256,1) | Reference | SGEMV |

| Convolution case | Input H×W | Channels in → out | Kernel | Stride H×W | Padding H×W | Patch payload |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 16×16 | 1 → 1 | 3×3 | 1×1 | 1×1 | 9 KiB |
| 1 | 32×32 | 8 → 16 | 3×3 | 1×1 | 1×1 | 288 KiB |
| 2 | 24×32 | 16 → 24 | 1×1 | 1×1 | 0×0 | 48 KiB |
| 3 | 31×27 | 8 → 12 | 3×5 | 2×1 | 1×2 | 202.5 KiB |
| 4 | 48×48 | 16 → 32 | 3×3 | 1×1 | 1×1 | 1,296 KiB |

## Runtime and speedup

Two interleaved ARM64 Release captures on the Apple M3 Pro used Apple Clang
21.0.0, Google Benchmark 1.9.4, and macOS 27.0.1. Each case has seven repetitions
in each run. Times are medians in microseconds per call as A / B. Ratios divide
engine wall time by Accelerate wall time. [Run A](benchmark-results/curated/step15-accelerate-a.json),
[run B](benchmark-results/curated/step15-accelerate-b.json),
[build and run metadata](benchmark-results/curated/step15-accelerate-metadata.json)

| Operation | Case | Engine wall µs | Accelerate wall µs | Engine / Accelerate | Engine CPU µs | Accelerate CPU µs |
|---|---:|---:|---:|---:|---:|---:|
| Matmul | 0 | 0.666 / 0.744 | 0.885 / 0.582 | 0.75× / 1.28× | 0.666 / 0.716 | 0.885 / 0.570 |
| Matmul | 1 | 328.947 / 327.239 | 27.093 / 27.153 | 12.14× / 12.05× | 328.766 / 326.735 | 27.063 / 27.133 |
| Matmul | 2 | 2526.365 / 2533.041 | 174.360 / 174.518 | 14.49× / 14.51× | 2525.817 / 2531.254 | 174.354 / 174.503 |
| Matmul | 3 | 21936.131 / 22873.262 | 1446.936 / 1469.350 | 15.16× / 15.57× | 21929.286 / 22847.000 | 1446.800 / 1467.627 |
| Matmul | 4 | 3195.526 / 3175.563 | 150.922 / 150.827 | 21.17× / 21.05× | 3192.259 / 3170.353 | 150.821 / 150.739 |
| Matmul | 5 | 3.996 / 3.988 | 1.458 / 1.505 | 2.74× / 2.65× | 3.993 / 3.986 | 1.457 / 1.502 |
| Matmul | 6 | 26.948 / 26.586 | 2.267 / 1.944 | 11.89× / 13.67× | 26.946 / 26.574 | 2.267 / 1.937 |
| Conv2d | 0 | 10.055 / 10.543 | 9.158 / 10.190 | 1.10× / 1.03× | 10.051 / 10.466 | 9.156 / 9.789 |
| Conv2d | 1 | 67.524 / 67.867 | 59.208 / 59.013 | 1.14× / 1.15× | 67.481 / 67.826 | 59.205 / 59.013 |
| Conv2d | 2 | 11.375 / 11.494 | 13.236 / 13.518 | 0.86× / 0.85× | 11.370 / 11.490 | 13.236 / 13.510 |
| Conv2d | 3 | 58.112 / 58.771 | 43.696 / 43.889 | 1.33× / 1.34× | 58.075 / 58.679 | 43.680 / 43.837 |
| Conv2d | 4 | 269.849 / 270.762 | 99.282 / 101.235 | 2.72× / 2.67× | 269.826 / 270.741 | 99.268 / 101.157 |

Accelerate's sample ranges were entirely below the engine's in both runs for
matrix cases 1–6. The four medium, large, and rectangular SGEMMs show
12.05–21.17× median speedups. The vector results show why orientation matters.
The engine's reference single-column product was already the faster engine
choice, and Accelerate's SGEMV still reduced about 26.6–26.9 µs to 1.9–2.3 µs.
The 32×32×32 product's median ranking changed across captures and its ranges
overlapped. Allocation and dispatch are part of those sub-microsecond timings.

Convolution retains the same patch materialization cost whichever backend is
selected, so a faster multiply only reduces part of the operation. Accelerate
helped most on the 48×48 image with 16 input and 32 output channels. The engine
had 14–15% lower median latency on the small-reduction 1×1 convolution, with
sample-range overlap in B. Both lowered paths for the single-channel case took
about 9–11 µs at the median. The earlier direct convolution experiment measured
about 3.8 µs on that shape, illustrating the cost of producing temporary patches.
[Direct versus lowered convolution](CONVOLUTION.md#results)

Maximum wall-time coefficients of variation were 12.68% in A and 27.24% in B.
The largest individual wall-to-process-CPU ratio was 1.366. All repetitions
are preserved. The large differences above recur across runs, while the smallest
differences are sensitive to run conditions. The comparison describes this
machine and its verified one-thread budget.

## Accuracy

The test compared every output with separate FP64 dot products. It used the
project's rounding allowance based on K and the absolute sum of products, which
also handles cancellation. The convolution oracle enumerates input coordinates
directly. Every checked value met the allowance. The table reports the worst
absolute error and the largest per-case RMSE within each operation family.
[Accuracy CSV](benchmark-results/curated/step15-accelerate-accuracy.csv),
[rounding bound](TESTING.md#step-7-coverage)

| Operation | Outputs per implementation | Engine max abs. | Accelerate max abs. | Engine max case RMSE | Accelerate max case RMSE |
|---|---:|---:|---:|---:|---:|
| Matrix products | 1,508,607 | 5.394e-6 | 5.394e-6 | 2.919e-6 | 2.919e-6 |
| Convolution | 113,984 | 1.159e-6 | 1.159e-6 | 3.538e-7 | 3.538e-7 |

The highest bound fraction was 9.11% for each implementation. The full ARM64
Release suite, including the Accelerate accuracy target, passed. The portable
suite passed in ARM64 ASan/UBSan and x86-64 Release under Rosetta.

## How the engine evolved

| Experiment | Measured result and what changed |
|---|---|
| Baseline and profiling | The baseline profile identified reference GEMM as the hot path at 256×256×256. Compiler inspection showed strided B loads in that reference path. [Benchmark baseline](BENCHMARKING.md), [profiling](PROFILING.md) |
| Memory access | Rearranging the loop to `ikj` made B and C contiguous in the inner loop and gave a 9.59–9.71× CPU speedup for the controlled 256×256×256 pair C and D. The single-column case favored the reference traversal. [Memory access experiments](MEMORY_ACCESS.md#results-for-every-shape-and-capture) |
| Cache blocking | The tested unpacked tiles took 2.09–2.15× the CPU time of `ikj` at 256×256×256. Compiler output showed that each tile repeated loop setup and a checked scalar suffix. [Blocking results](CACHE_BLOCKING.md#results-and-limits) |
| SIMD | The 4×16 NEON kernel kept C accumulators in registers across K and reused each B vector across four rows. It ran 3.82–3.83× as fast as checked `ikj` and 3.54–3.55× as fast as the contiguous `ikj` control at 256×256×256. [SIMD results](SIMD.md#results) |
| Dense model | Reusing two hidden buffers reduced batch-1 CPU time by 15–16% and reduced forward allocations from four to zero after setup. Timing ranges overlapped at batch 32. [Model results](MODEL_EXECUTION.md#results) |
| Convolution | Im2col and NEON ran 6.7–23.0× as fast as direct convolution on four multichannel fixtures, with up to 1,296 KiB of patch payload. Direct convolution took about 0.39× the time of im2col on the single-channel fixture. [Convolution results](CONVOLUTION.md#results) |
| Multithreading | Eleven workers gave a 3.77–3.84× wall-time speedup for 1024×1024×1024 while consuming 1.81–1.82× the process CPU time. Thread creation and joining outweighed the work on 32×32×32. [Scaling results](MULTITHREADING.md#results) |
| INT8 | The model used 73.2% less numerical parameter payload and stayed within its preset error limits. It took 39–42% more CPU time on the measured model with online conversions included. [Quantization results](QUANTIZATION.md#results) |

Each row summarizes a separate paired experiment under its own timing protocol.

The engine's largest improvements came from changing memory traversal and keeping
accumulators in registers. The model and convolution experiments show why a
kernel timing alone cannot predict full-call latency. Buffer reuse changes
allocation cost, lowering adds copies, and INT8 trades parameter storage for
conversion work and numerical error. Accelerate establishes the remaining
single-thread gap for the measured FP32 shapes while the engine's standalone
paths retain those tradeoffs explicitly in their APIs.

## Reproduce

Use an Apple Clang build with the macOS 15 or later SDK and runtime for the
verified single-thread BLAS API. Run commands from the repository root.

```sh
cmake -S . -B build/step15-release -DCMAKE_BUILD_TYPE=Release \
  -DINFERENCE_BUILD_BENCHMARKS=ON -DINFERENCE_BUILD_ACCELERATE_COMPARISON=ON
cmake --build build/step15-release -j 2
ctest --test-dir build/step15-release --output-on-failure
build/step15-release/accelerate_accuracy > build/step15-accelerate-accuracy.csv
for run in a b; do
  caffeinate -i build/step15-release/accelerate_bench --benchmark_min_time=0.12s \
    --benchmark_min_warmup_time=0.15 --benchmark_repetitions=7 \
    --benchmark_enable_random_interleaving=true --benchmark_counters_tabular=true \
    --benchmark_out_format=json --benchmark_out="build/step15-accelerate-$run.json"
done
python3 scripts/summarize_accelerate.py build/step15-accelerate-a.json build/step15-accelerate-b.json
```
