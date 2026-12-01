# Step 11 — Minimal model execution

**Step 11 is complete.** For the measured four-layer model, workspace reuse
removed all four heap allocations from each forward pass and reduced median
CPU latency by about 15–16% at batch size 1 on an Apple M3 Pro.

`inference::SequentialModel` owns an ordered list of FP32 dense layers. Each
layer specifies its weights, bias, and activation. Construction validates bias
widths and checks that each layer's output width matches the next layer's
input width.

```cpp
#include "inference/model.hpp"
#include <utility>

int main() {
    inference::Matrix first(2, 2);
    first(0, 0) = 1.0f;
    first(0, 1) = -1.0f;
    first(1, 0) = 2.0f;
    first(1, 1) = 1.0f;
    inference::Matrix second(2, 1);
    second(0, 0) = 2.0f;
    second(1, 0) = -1.0f;

    std::vector<inference::DenseLayer> layers;
    layers.push_back({std::move(first), {-1.0f, -2.0f}, inference::Activation::relu});
    layers.push_back({std::move(second), {1.0f}});
    const inference::SequentialModel model(std::move(layers));

    auto workspace = model.make_workspace(1);
    inference::Matrix input(1, model.input_features());
    inference::Matrix output(1, model.output_features());
    input(0, 0) = 1.0f;
    input(0, 1) = 2.0f;
    model.forward_into(input, output, workspace);
    return output(0, 0) == 9.0f ? 0 : 1;
}
```

Allocate a workspace for the largest batch you plan to pass. `forward_into`
accepts smaller batches in the same workspace and requires a separate output
matrix sized to the current batch. Hidden layers alternate between two buffers,
each sized for the widest hidden layer that uses it. The last layer writes
directly to the output matrix. Each layer initializes and writes only its
active elements. Each concurrent call needs its own workspace and output.

The tests cover a hand-computed four-layer model and a separate double-precision
reference for the measured model. They also check repeated calls with different
batch sizes, validation, and empty shapes. CTest passed on ARM64 in Debug,
Release, and ASan/UBSan builds, and on x86-64 Release under Rosetta.
[Correctness checks](TESTING.md#step-11-coverage)

## Benchmark workload

The measured model has widths `32 → 64 → 48 → 24 → 8`, with three ReLU layers
and an identity output layer. It uses deterministic weights, biases, and inputs.
The baseline calls `dense` four times and releases the previous activation after
each call. The reused path calls `forward_into` with its workspace and output
already prepared. Both paths execute the same FP32 dense arithmetic and the
tests compare their outputs element by element.

The timing covers all four layers and materializes the final result. The
allocating path includes output allocation, initialization, and destruction.
The reusable path includes clearing the active buffers. Weights and inputs
are prepared outside the timed loop in both paths. A benchmark-only scalar
`operator new` counts allocations and requested bytes in a separate observed
call. Peak activation payload follows from buffer lifetimes and widths. The
payload counts hidden and final activations and excludes parameters, inputs,
and allocator overhead.

## Results

Two interleaved runs on an Apple M3 Pro used Apple Clang 21.0.0 and Google
Benchmark v1.9.4. Each run recorded ten single-threaded samples per case.
The table shows median time in microseconds per complete batch as A / B.
[Run A](benchmark-results/curated/step11-model-a.json),
[run B](benchmark-results/curated/step11-model-b.json),
[build and run metadata](benchmark-results/curated/step11-model-metadata.json)

| Batch | Allocating CPU µs | Reused CPU µs | Allocating wall µs | Reused wall µs |
|---:|---:|---:|---:|---:|
| 1 | 0.734 / 0.754 | 0.625 / 0.636 | 0.735 / 0.755 | 0.626 / 0.636 |
| 32 | 19.789 / 19.089 | 19.110 / 18.908 | 20.401 / 19.089 | 19.129 / 18.909 |

At batch 1 all reuse samples were faster than all allocating samples in both
runs. At batch 32 the median CPU reductions were 3.4% and 1.0%, with overlap
between the two sample ranges in each run. CPU-time coefficients of variation
ranged from 0.58% to 3.50% across all cases. These measurements include the
execution paths' differences in validation and buffer management.

| Batch | Mode | Allocations / forward | Requested bytes / forward | One-time activation setup | Peak activation payload |
|---:|---|---:|---:|---:|---:|
| 1 | Allocate each layer | 4 | 576 B | 0 | 448 B |
| 1 | Reuse workspace | 0 | 0 B | 3 allocations, 480 B | 480 B |
| 32 | Allocate each layer | 4 | 18,432 B | 0 | 14,336 B |
| 32 | Reuse workspace | 0 | 0 B | 3 allocations, 15,360 B | 15,360 B |

The allocating path holds its two widest consecutive outputs (64 and 48
floats per example) at peak. The reused path retains those buffer capacities
and the 8-float output per example across calls. The reused path trades
that persistent output storage for zero steady-state allocations.

## Reproduce

```sh
cmake -S . -B build/step11-release -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=ON
cmake --build build/step11-release -j 2
ctest --test-dir build/step11-release --output-on-failure
for run in a b; do
  build/step11-release/model_bench --benchmark_min_time=0.25s \
    --benchmark_min_warmup_time=0.2 --benchmark_repetitions=10 \
    --benchmark_enable_random_interleaving=true --benchmark_counters_tabular=true \
    --benchmark_out_format=json --benchmark_out="build/step11-model-$run.json"
done
```
