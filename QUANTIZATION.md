# Step 14 — INT8 quantization

**Step 14 is complete.** The measured model stayed within its preset FP32
output-error targets. INT8 reduced persistent numerical parameter payload
by 73.2% and took 39–42% more CPU time per forward pass on the Apple M3 Pro.

`int8_scale`, `quantize_int8`, and `dequantize_int8` expose the scalar conversion
rules. `matmul_int8` multiplies contiguous row-major signed INT8 matrices and
returns exact INT32 accumulators when its dimension checks pass.

The quantizer uses zero point 0 and codes from −127 to 127. The scale is the
largest absolute value divided by 127, with scale 1 for empty or all-zero
input. An explicit scale must be positive and finite. Quantization divides
by the scale, clamps to the code range, and rounds halfway cases away from
zero. Dequantization multiplies the code by the scale. The raw integer kernel
accepts values down to −128, so it limits K to `INT32_MAX / (128 × 128)`, or
131,071. That bound protects every partial sum as well as the final result.

`QuantizedModel` accepts the same ordered dense-layer parameters as the FP32
model. It quantizes each layer's weight matrix once and keeps its bias in FP32.
Each forward call scans and quantizes the current activations with one dynamic
scale per layer across the full batch. A layer multiplies the INT32 sums by the
activation scale and weight scale, adds bias in real units, applies the layer's
activation, and produces FP32 values. The next layer quantizes those values
again. Because the scale covers the batch, changing the other rows in a batch
can change a row's output.

```cpp
#include "inference/quantized_model.hpp"

int main() {
    inference::Matrix weights(2, 1);
    weights(0, 0) = 1.0f;
    weights(1, 0) = -1.0f;
    const std::vector<inference::DenseLayer> layers{{weights, {0.25f}}};
    const inference::QuantizedModel model(layers);
    auto workspace = model.make_workspace(1);
    inference::Matrix input(1, 2), output(1, 1);
    input(0, 0) = 2.0f;
    input(0, 1) = -2.0f;
    model.forward_into(input, output, workspace);
    return output(0, 0) == 4.25f ? 0 : 1;
}
```

A valid forward reuses its INT8, INT32, and FP32 scratch buffers and fills the
pre-sized caller output. It publishes the result only after every layer
succeeds. Nonfinite data encountered during quantization is rejected. A result
outside the finite FP32 range raises an overflow error.

## Correctness and accuracy

Tests exercise rounding and saturation, hand-computed signed products, 36
exact matrix comparisons against INT64 dot products, and the worst-case INT32
boundary. They also compare the complete model with an independently
quantized INT64 reference and
exercise bias, ReLU, workspace reuse, and failed-call recovery. The workload's
predefined FP32 output-error targets are maximum absolute error ≤ 0.05 and
root mean square error ≤ 0.015, in output units. The deterministic inputs cover
batches of 1, 7, and 32 in tests. CTest passed in ARM64 Debug, Release, and
ASan/UBSan builds and in x86-64 Release under Rosetta. [Test coverage](TESTING.md#step-14-coverage)

## Benchmark protocol

The benchmark uses the same deterministic `32 → 64 → 48 → 24 → 8` model and
inputs as Step 11. Both measured forward paths reuse their workspaces and output
buffers. INT8 timing includes activation scale scans, quantization, integer
matmul, dequantization, bias, activations, and the final output copy. Weight
quantization is one-time work. A separate benchmark measures construction
and destruction of the quantized model from existing FP32 layer parameters.
The integer kernel is portable C++ with ordinary compiler optimization.

The model has 6,464 weights and 144 bias values. Persistent numerical parameter
payload falls from 26,432 B in FP32 to 7,072 B with INT8 weights and four FP64
scales, a 73.2% reduction. The reused scratch payload grows from 448 B to
576 B per example because the quantized path keeps three scratch buffers.
These figures cover numerical payload and exclude container and allocator overhead.

## Results

Two interleaved ARM64 Release runs on the Apple M3 Pro used Apple Clang
21.0.0 and Google Benchmark v1.9.4. Each case has ten single-threaded
repetitions per run. Times are median microseconds per complete batch as
A / B. [Run A](benchmark-results/curated/step14-quantization-a.json),
[run B](benchmark-results/curated/step14-quantization-b.json),
[build and run metadata](benchmark-results/curated/step14-quantization-metadata.json)

| Batch | FP32 CPU µs | INT8 CPU µs | FP32 wall µs | INT8 wall µs | INT8 / FP32 CPU |
|---:|---:|---:|---:|---:|---:|
| 1 | 0.664 / 0.663 | 0.929 / 0.923 | 0.667 / 0.667 | 0.935 / 0.928 | 1.40× / 1.39× |
| 32 | 19.883 / 19.895 | 28.297 / 28.128 | 19.999 / 20.052 | 28.493 / 28.240 | 1.42× / 1.41× |

One-time weight preparation, including model construction and destruction,
took 6.512 / 6.642 µs of median CPU time. CPU-time coefficients of variation
ranged from 0.51% to 1.95%. The INT8 and FP32 forward sample ranges were
disjoint for both batches in both runs. The forward comparison measures the
integer kernel and the conversion work together.

| Batch | Maximum absolute error vs. FP32 | RMSE vs. FP32 |
|---:|---:|---:|
| 1 | 0.005712 | 0.002936 |
| 7 (test only) | 0.013422 | 0.005758 |
| 32 | 0.014787 | 0.004691 |

The error values describe this deterministic fixture and batch composition.

## Reproduce

```sh
cmake -S . -B build/step14-release -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=ON
cmake --build build/step14-release -j 2
ctest --test-dir build/step14-release --output-on-failure
for run in a b; do
  build/step14-release/quantization_bench --benchmark_min_time=0.2s \
    --benchmark_min_warmup_time=0.2 --benchmark_repetitions=10 \
    --benchmark_enable_random_interleaving=true --benchmark_counters_tabular=true \
    --benchmark_out_format=json --benchmark_out="build/step14-quantization-$run.json"
done
```
