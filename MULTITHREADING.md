# Step 13 — Multithreading

**Step 13 is complete.** The parallel path achieved a **3.77–3.84×** wall-time
speedup for the 1024×1024×1024 product with 11 workers on the Apple
M3 Pro. The one-worker path was fastest for 32×32×32, so callers choose a
worker limit explicitly.

`inference::matmul_parallel(a, b, max_workers)` runs the existing FP32 NEON
matrix product in parallel. The portable row kernel remains the fallback on
targets without AArch64 NEON. Step 9 established a strong single-thread control
for this operation. [Step 9 results](SIMD.md#results)

```cpp
#include "inference/matrix.hpp"

int main() {
    inference::Matrix a(8, 2), b(2, 1);
    for (std::size_t row = 0; row < a.rows(); ++row) {
        a(row, 0) = static_cast<float>(row);
        a(row, 1) = 1.0f;
    }
    b(0, 0) = 2.0f;
    b(1, 0) = 3.0f;
    const auto result = inference::matmul_parallel(a, b, 2);
    return result(0, 0) == 3.0f && result(7, 0) == 17.0f ? 0 : 1;
}
```

The worker limit is positive and includes the caller. Participation is capped
by the number of four-row groups and the host's hardware concurrency hint.
The implementation uses one worker when that hint is unavailable. Each worker
gets whole groups in a contiguous band, with any partial final tile assigned
to the caller. The bands keep each output's accumulation order and restrict
possible cache-line sharing to their boundaries. Empty products return after
shape validation and result construction.

The operands stay read-only and the result owns fresh storage. Each call joins
all launched workers before returning, including during unwinding if thread
creation fails. The worker limit applies per call. Concurrent callers can
share read-only inputs and can collectively use more workers than the host hint.

## Correctness and race checks

The tests cover 40 bounded cases against an independent double-precision oracle
and check every benchmark shape and worker limit against the serial NEON or
portable result. They also exercise empty and incompatible shapes, row and
column tails, oversized worker requests, and concurrent calls with shared
operands. Debug, Release, ASan/UBSan, and x86-64 Release under Rosetta passed.
The ARM64 ThreadSanitizer build passed eight consecutive runs of the parallel
test target. [Race-check log](profiles/step13/thread-sanitizer.log),
[test coverage](TESTING.md#step-13-coverage)

## Benchmark protocol

The benchmark runs one Google Benchmark driver thread per case. It times
wall latency for the full call, including output allocation, zeroing, worker
creation, joins, and output destruction. The process CPU timer tracks the
combined CPU use of the caller and its workers. Inputs are prepared outside
timing. The comparison uses the one-worker version of `matmul_parallel`,
which calls the same row kernel as the multiworker path. Each shape also has
a separate direct `matmul_neon` control. Wall throughput uses `2*M*K*N`.

## Results

Two interleaved ARM64 Release runs used Apple Clang 21.0.0 and Google
Benchmark v1.9.4 on the Apple M3 Pro, which has five performance cores and
six efficiency cores. The operating system managed placement. Both runs
collected seven repetitions per shape and worker limit. The table shows
median wall latency in microseconds as A / B. [Run A](benchmark-results/curated/step13-parallel-a.json),
[run B](benchmark-results/curated/step13-parallel-b.json),
[build and run metadata](benchmark-results/curated/step13-parallel-metadata.json)

| (M,K,N) | Direct NEON | 1 worker | 2 workers | 4 workers | 8 workers | 11-worker limit |
|---|---:|---:|---:|---:|---:|---:|
| (32,32,32) | 0.67 / 0.67 | 0.67 / 0.66 | 14.75 / 14.46 | 23.75 / 24.77 | 50.97 / 54.53 | 52.08 / 54.27 |
| (256,256,256) | 323.44 / 322.81 | 322.93 / 322.46 | 234.90 / 236.95 | 127.34 / 128.15 | 142.15 / 145.17 | 150.20 / 151.64 |
| (512,512,512) | 2504.02 / 2509.94 | 2516.91 / 2509.11 | 1338.85 / 1332.16 | 764.11 / 764.22 | 663.90 / 662.82 | 636.95 / 641.73 |
| (1024,1024,1024) | 22004.33 / 22524.27 | 21777.60 / 22162.59 | 11470.71 / 11611.42 | 6579.81 / 6681.62 | 5952.16 / 5952.92 | 5771.59 / 5776.84 |
| (513,769,255) | 3130.49 / 3127.84 | 3170.18 / 3161.73 | 1871.01 / 1855.85 | 896.02 / 917.96 | 772.54 / 778.30 | 751.75 / 755.81 |

The one-worker medians were within 2% of the direct NEON control. An 11-worker
limit on 32×32×32 used eight workers because there were only eight row groups.
For that shape, even two workers took about 14.5–14.8 µs versus about 0.67 µs
with one worker. Four workers had the lowest medians on 256×256×256, yielding
a 2.52–2.54× speedup. Eleven workers gave the lowest medians on the three
larger workloads, with speedups of 3.91–3.95× on 512×512×512, 3.77–3.84× on
1024×1024×1024, and 4.18–4.22× on the rectangular shape.

On 1024×1024×1024, going from eight to eleven workers shaved about 3% off
median wall latency, with overlapping sample ranges. Eleven workers used
1.81–1.82× the process CPU time of one worker for that operation. The caller
allocates and zeroes the output before launching workers, and every worker
reads the same B matrix. The measurements capture the combined effect of
those costs, thread lifecycle, and scheduling across the two core types.
Wall-time coefficients of variation ranged from 0.34% to 10.93% across all
cases, with the highest variability in one eight-worker 256×256×256 run.

## Reproduce

```sh
cmake -S . -B build/step13-release -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=ON
cmake --build build/step13-release -j 2
ctest --test-dir build/step13-release --output-on-failure
for run in a b; do
  build/step13-release/parallel_matmul_bench --benchmark_min_time=0.12s \
    --benchmark_min_warmup_time=0.15 --benchmark_repetitions=7 \
    --benchmark_enable_random_interleaving=true --benchmark_counters_tabular=true \
    --benchmark_out_format=json --benchmark_out="build/step13-parallel-$run.json"
done
```

Run the race checks in a separate build with a compiler that supports
ThreadSanitizer.

```sh
cmake -S . -B build/step13-tsan -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-O1 -fsanitize=thread -fno-omit-frame-pointer"
cmake --build build/step13-tsan --target parallel_matmul_tests -j 2
TSAN_OPTIONS=halt_on_error=1 ctest --test-dir build/step13-tsan \
  -R '^parallel_matmul$' --repeat until-fail:8 --output-on-failure
```
