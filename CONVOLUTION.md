# Step 12 — Convolution

**Step 12 is complete.** On the Apple M3 Pro, im2col was 6.7–23.0× as fast as
the direct reference across four multichannel cases, including the cost of
materializing the patches. Direct convolution was faster for the single-channel
case. Both implementations are available as explicit entry points.

The FP32 operator applies a full-channel 2D filter to one image. The input
matrix has one row per pixel in row-major spatial order and one column per
input channel. The weight matrix has one column per output channel. Its row
index is `((ky * kernel_width) + kx) * input_channels + input_channel`.
The result returns its spatial size and a matrix laid out like the input,
with one column per output channel.

`conv2d_reference` evaluates each output directly as a cross-correlation, using
the weights in their supplied order. `conv2d_im2col` copies each input window
to a row of a temporary matrix and multiplies it by the same weights with
`matmul_neon`, which uses a portable kernel on other targets. Both entry points
support strides and symmetric zero padding specified independently for height
and width. Each output extent is `floor((input + 2*padding - kernel) / stride) + 1`
when the padded input fits the kernel, and zero otherwise.

```cpp
#include "inference/convolution.hpp"

int main() {
    inference::Matrix image(6, 1);   // A 2×3 image, one channel.
    inference::Matrix weights(4, 1); // A 2×2 kernel, one output channel.
    for (std::size_t i = 0; i < image.rows(); ++i) {
        image(i, 0) = static_cast<float>(i + 1);
    }
    for (std::size_t i = 0; i < weights.rows(); ++i) {
        weights(i, 0) = static_cast<float>(i + 1);
    }
    const auto output = inference::conv2d_im2col(image, weights, {{2, 3}, {2, 2}});
    return output.spatial.height == 1 && output.spatial.width == 2 &&
           output.values(0, 0) == 37.0f && output.values(1, 0) == 47.0f ? 0 : 1;
}
```

Both paths passed hand-computed examples and an independent double-precision
reference across 11 shapes each. CTest passed on ARM64 in Debug, Release, and
ASan/UBSan builds, and on x86-64 Release under Rosetta. [Test coverage](TESTING.md#step-12-coverage)

## Benchmark workload

| Case | Input H×W | Channels in → out | Kernel | Stride H×W | Padding H×W | Output H×W |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 16×16 | 1 → 1 | 3×3 | 1×1 | 1×1 | 16×16 |
| 1 | 32×32 | 8 → 16 | 3×3 | 1×1 | 1×1 | 32×32 |
| 2 | 24×32 | 16 → 24 | 1×1 | 1×1 | 0×0 | 24×32 |
| 3 | 31×27 | 8 → 12 | 3×5 | 2×1 | 1×2 | 16×27 |
| 4 | 48×48 | 16 → 32 | 3×3 | 1×1 | 1×1 | 48×48 |

Each timed iteration calls the public operator and consumes the output. Timing
includes validation, output allocation and destruction, and all im2col work
including patch allocation, zeroing, copying, GEMM, and patch destruction.
Input and weights are prepared outside timing. The direct path uses zero
temporary matrix bytes. Im2col uses `4 × output_pixels × kernel_height ×
kernel_width × input_channels` bytes of temporary FP32 payload. That matrix
and the result are live together during GEMM. The reported payload excludes
input, weights, allocator overhead, and stack space.

## Results

Two interleaved runs used single-threaded ARM64 Release builds with Apple
Clang 21.0.0, Google Benchmark v1.9.4, and `-O3 -DNDEBUG -std=gnu++20` on
macOS 27.0.1. Each run recorded eight samples per case and implementation.
The table reports median CPU time in microseconds per image as A / B.
[Run A](benchmark-results/curated/step12-conv2d-a.json),
[run B](benchmark-results/curated/step12-conv2d-b.json),
[build and run metadata](benchmark-results/curated/step12-conv2d-metadata.json)

| Case | Direct CPU µs | Im2col CPU µs | Direct / im2col | Output KiB | Im2col temporary KiB | Im2col peak output + temporary KiB |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 3.811 / 3.776 | 9.710 / 9.716 | 0.39× / 0.39× | 1 | 9 | 10 |
| 1 | 689.810 / 688.044 | 66.500 / 66.178 | 10.37× / 10.40× | 64 | 288 | 352 |
| 2 | 140.861 / 139.585 | 11.181 / 11.124 | 12.60× / 12.55× | 72 | 48 | 120 |
| 3 | 387.048 / 386.679 | 57.809 / 57.373 | 6.70× / 6.74× | 20.25 | 202.5 | 222.75 |
| 4 | 6069.144 / 6205.477 | 269.462 / 269.274 | 22.52× / 23.05× | 288 | 1296 | 1584 |

The faster implementation's CPU samples were entirely below the slower one's
in both runs for every case. CPU-time coefficients of variation ranged from
0.24% to 3.99%. Wall-time measurements are included in the raw results.

The single-channel case uses the portable narrow-output multiplication path.
It paid for 9 KiB of temporary patches and took about 2.6× as long as the
direct loop. Case 4 reduced CPU time from about 6.1 ms to 0.27 ms and used
1,296 KiB of temporary payload. A separate allocation check on the measured
build confirmed one output allocation for the direct path and two allocations
for im2col, with the requested byte totals matching the table. The timings
measure the combined effect of patch lowering, loop order, and SIMD on these
workloads.

## Reproduce

```sh
cmake -S . -B build/step12-release -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=ON
cmake --build build/step12-release -j 2
ctest --test-dir build/step12-release --output-on-failure
for run in a b; do
  build/step12-release/conv2d_bench --benchmark_min_time=0.2s \
    --benchmark_min_warmup_time=0.2 --benchmark_repetitions=8 \
    --benchmark_enable_random_interleaving=true --benchmark_counters_tabular=true \
    --benchmark_out_format=json --benchmark_out="build/step12-conv2d-$run.json"
done
```
