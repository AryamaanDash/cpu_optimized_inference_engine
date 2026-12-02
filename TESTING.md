# Correctness checks

Run from the repository root. Checks remain active in Release builds.

```sh
cmake -S . -B build/step7-debug -DCMAKE_BUILD_TYPE=Debug -DINFERENCE_BUILD_BENCHMARKS=OFF
cmake --build build/step7-debug -j 2
ctest --test-dir build/step7-debug --output-on-failure

cmake -S . -B build/step7-release -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=OFF
cmake --build build/step7-release -j 2
ctest --test-dir build/step7-release --output-on-failure

cmake -S . -B build/step7-sanitize -DCMAKE_BUILD_TYPE=Debug -DINFERENCE_BUILD_BENCHMARKS=OFF \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"
cmake --build build/step7-sanitize -j 2
ctest --test-dir build/step7-sanitize --output-on-failure
```

## Step 7 coverage

All multiplication tests take a kernel function and run for both `matmul_reference`
and `matmul_ikj`; failure output identifies the implementation. Coverage includes
hand-computed products, incompatible and empty shapes, K=0, mixed signs, zeros,
identities, cancellation, immutable inputs, and shared-input/output ownership.
The original 1,536 deterministic oracle cases run for each implementation with
unchanged small-case tolerances.

Each implementation also runs 136 larger-oracle cases: all 29 registered benchmark
shapes (the seven baseline cases and vector/width sweeps) plus (3,255,5),
(5,257,3), (1,1024,17), (17,1024,1), and (3,1025,7), each with four input patterns. Patterns are deterministic random seeds 17 and 20260912,
the exact benchmark formulas, and alternating-sign binary fractions. Oracle
fixtures use separate A rows and B columns, double accumulation, and comparison
to the unrounded double result. They do not use a production kernel as the oracle.

For these bounded inputs and round-to-nearest arithmetic, let S be the computed
double sum of absolute products, u32 = 2^-24, u64 = 2^-53, and
`gamma(p,u) = p*u / (1-p*u)`. The per-element absolute error allowance is:

```
(gamma(2*K,u32) + gamma(2*K,u64)) * S / (1-gamma(2*K,u64))
```

At most 2*K rounding operations cover separate FP32 multiplication/addition and
also conservatively cover fused multiply-add. Products of these FP32 fixtures
are exact in double; the double term accounts for oracle summation error, and
the denominator accounts for possible underestimation of S. This bound depends
on product magnitudes rather than the final sum, so cancellation near zero is
covered without arbitrarily increasing a fixed tolerance. It is intentionally
conservative and applies to these fixtures without overflow/underflow or fast-math;
it is not a universal accuracy specification for every possible FP32 input.

Binary-fraction cancellation cases additionally require exact answers (zero for
even K, one residual product for odd K). Error-bound helper tests reject excess
error, nonzero results for zero products, and NaN. Failures include shape, pattern,
element, actual/expected values, and allowed error. Pattern 0 uses seed 17;
pattern 1 uses seed 20260912; patterns 2 and 3 are the fixed formulas above.

The shared tests exposed the original `matmul_ikj` allocation of M-by-K instead
of M-by-N: ten test groups failed before the one-line result-shape correction.


## Benchmark collector checks

With `INFERENCE_BUILD_BENCHMARKS=ON`, CTest also runs
`benchmark_results_validation` (ten Python regression tests). Run it independently:

```sh
python3 tests/benchmark_results_tests.py
```

It covers historical and expanded shape manifests, rejects invalid manifests, and checks
two implementations sharing shapes, incomplete comparisons, missing
shapes/repetitions, duplicate indices, incorrect settings, invalid measurements,
and exclusion of aggregate rows from repetition counts. The Release benchmark
build passed all four CTest targets before each Step 7 capture.

## Step 8 coverage

`matmul_blocked` runs the shared contract tests and 1,536 small deterministic
oracle cases for each of (BM,BK,BN) = (8,32,64), (16,32,64), (16,64,64).
The large oracle suite now includes 512-square and (129,257,131): 36 shapes,
four patterns each, for 144 cases per kernel across all five kernels. This
covers every Step 8 benchmark shape with the existing error bound unchanged.

For each candidate, all 64 combinations of dimensions B-1, B, B+1, and 2*B+1
are checked with four patterns (768 additional cases). Three further configurations
(unit tiles, odd tiles, SIZE_MAX tiles) add 12 cases. Validation checks cover zero
tile dimensions, huge empty shapes, and output-size overflow. Odd tile reductions
and cancellation fixtures exercise accumulation across reduction boundaries.

Use the commands above with `step8` in place of `step7` for Debug/Release/sanitizer
builds. The Release benchmark build also runs the Python collector/summarizer
regressions: multiple candidates, missing candidates, execution orders, saved
implementation/tile manifests, integrity failures, and historical capture support.

## Step 9 coverage

`matmul_neon` and `ikj_contiguous` run the shared contract tests, 1,536 small
deterministic oracle cases, and 144 benchmark and long-reduction cases per
implementation. NEON also runs 3,696 independent oracle cases spanning M of
1, 3, 4, 5, 7, 8, and 9, K of 1, 4, 5, and 33, and every N from 1 to 33.
These cover complete 4×16 tiles, leftover rows, partial vector tiles, and
all scalar column tails. Both new paths check huge empty output and output
size overflow. The error bound is the same one used by the other kernels.

Run the commands above with `step9` in place of `step7`. On an Apple Silicon
Mac, use `-DCMAKE_OSX_ARCHITECTURES=x86_64` in a separate Release build and
run CTest under Rosetta to exercise the portable path. [Step 9 test evidence](profiles/step9-inspection/manifest.json)

## Step 10 coverage

The `matrix` CTest target includes exact single-row and three-row dense-layer
examples with identity and ReLU. The independent oracle stores the weights
by output unit and accumulates in double across eight shapes, two seeds, and
both activations. Its error bound includes bias as an extra term. ReLU can
only reduce the absolute error. Tests also exercise empty batches, zero
features and outputs, oversized outputs, invalid shapes and activations,
immutable and shared operands, independent outputs, and nonfinite ReLU inputs.

Run the commands above with `step10` in place of `step7`. [Dense layer API and example](DENSE.md)

## Step 11 coverage

The `model` CTest target checks hand-computed outputs from a four-layer model
and compares the benchmark model against a double-precision reference for
batches 1, 7, and 32. It checks that the allocating and workspace paths return
identical benchmark outputs, and tests workspace reuse across batch sizes,
output overwrite, parameter ownership, invalid shapes, insufficient workspace,
empty shapes, and workspace size overflow. The `model_bench` executable checks
allocation counts for both measured batch sizes before collecting timings.
[Model API and benchmark procedure](MODEL_EXECUTION.md)

## Step 12 coverage

The `convolution` CTest target runs hand-computed examples and an independent
double-precision oracle for both direct and im2col convolution. The oracle
enumerates signed window origins across 11 shapes, including all five benchmark
cases, and checks channels, rectangular filters, strides, padding, and empty
outputs. Separate checks cover operand aliasing, padded products with infinite
weights, invalid geometry, and overflow in extents, output, and patch storage.
[Convolution API and benchmark procedure](CONVOLUTION.md)

## Step 13 coverage

The `parallel_matmul` target tests bounded shapes against independent double
accumulation, checks every benchmark shape and worker limit against the serial
kernel, and stresses reentrant calls with shared read-only inputs. Additional
checks cover partial row groups, narrow outputs, worker caps, empty products,
and invalid or oversized requests. The ThreadSanitizer build repeated this
target eight times. [Race-check log](profiles/step13/thread-sanitizer.log),
[reproduction commands](MULTITHREADING.md#reproduce)

## Step 14 coverage

The `quantization` target checks symmetric conversion, scale validation, rounding
ties, saturation, and finite FP32 endpoints. It compares exact INT32 products
with independent INT64 dot products, including the largest safe reduction of
131,071 values. It checks the quantized model against an independent INT64
reference and a preset FP32 error target, and covers bias, ReLU, shape validation,
workspace reuse, nonfinite input, and retry after an overflow.
[Quantization API and benchmark protocol](QUANTIZATION.md)

## Step 15 coverage

The opt-in `accelerate_accuracy` target verifies the Accelerate single-thread
setting, checks adapter shape handling, and compares every output from seven
matrix-product and five lowered-convolution workloads to independent double
accumulation. It reports max absolute error, RMSE, and the maximum fraction of
the allowed dot-product rounding error for each implementation and workload.
[Accuracy data](benchmark-results/curated/step15-accelerate-accuracy.csv),
[comparison and reproduction](FINAL_ANALYSIS.md)
