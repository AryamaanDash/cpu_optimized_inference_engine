# Step 9 — SIMD and register blocking

**Step 9 is complete.** On the Apple M3 Pro, `matmul_neon` was **3.82–3.83×**
as fast as `matmul_ikj` on the 256×256×256 benchmark and **3.54–3.55×** as
fast as the unchecked contiguous control. Keep it as an explicit kernel for
multirow products. The N=1 control favors the reference kernel.

## Experiment

The primary workload is `(M,K,N) = (256,256,256)`, the same square product
used in Step 8. Clang already vectorizes `matmul_ikj` across output columns.
That loop loads and stores each output row for every step of K. A 4×16
NEON register tile can reuse each B vector across four output rows and keep
the 16 output accumulators live across K. The hypothesis is that this schedule
reduces allocation-inclusive CPU time on the primary workload and on larger
or awkward multirow products.

The experiment compares four implementations built into the same Release
executable:

- `reference` is the original comparison kernel.
- `ikj` is the existing checked, auto-vectorized performance baseline.
- `ikj_contiguous` uses contiguous pointers and the same `i → k → j` traversal.
  It controls for removing bounds checks and provides the portable fallback.
- `neon` uses the 4×16 register tile. It keeps one to three leftover rows in
  single-row tiles, uses four-column vector tiles at the right edge, then
  processes up to three leftover columns with the contiguous loop.

The suite includes 32-, 128-, 256-, and 512-square matrices, awkward shapes
`(63,65,67)` and `(129,257,131)`, the M=1 and N=1 vector controls, and
`(32,256,N)` for N of 4, 16, 17, and 255. All four implementations allocate,
zero-initialize, and destroy the output inside the timed iteration. Inputs and
FP32 format match earlier steps. Each output accumulates in increasing K order.
The comparison uses one thread, normal compiler floating-point options, no
packing, and no cache flushes. Explicit NEON FMA is permitted by the existing
FP32 tolerance contract. The [Arm NEON intrinsics guide](https://documentation-service.arm.com/static/67a384f0e80ab6345cace1af#page=13)
describes the vector loads, stores, and fused accumulations used in the kernel.

Run two serial captures in opposite implementation order. Each uses a 0.2 s
warm-up and eight repetitions with a 0.2 s minimum measurement time. Use CPU
medians and per-case spread across both captures to judge whether the primary
result is repeatable. The suite also records throughput and wall time. NEON
changes the schedule and instruction selection together, so its comparison
with `ikj_contiguous` measures the combined effect.

## Correctness and compiler output

The new paths pass the shared multiplication contract and independent
double-precision oracle. The NEON boundary suite adds 3,696 cases across
row tiles, vector widths, scalar tails, and different reduction lengths.
All tests passed in ARM64 Debug, Release, and ASan/UBSan builds. The
portable path passed the x86-64 Release suite under Rosetta. The Release
benchmark build also passed the benchmark collector tests. [Test coverage](TESTING.md)

The actual benchmark binary has 16 `fmla.4s` instructions per 4×16
reduction iteration. Four A values update all 16 accumulators using four
B vectors shared across rows. The loop keeps the accumulators in SIMD
registers and stores them after K. The auto-vectorized control emits vector
FMA too and loads and stores C at each K step. [Compiler inspection and disassembly](profiles/step9-inspection/README.md)

## Results

Both runs used the same Release executable, Apple Clang 21.0.0, Google
Benchmark v1.9.4, macOS 27.0.1, and `-O3 -DNDEBUG -std=gnu++20 -arch arm64`.
Each preserved 384 samples. A ran `reference → ikj → ikj_contiguous → neon`.
B ran `neon → ikj_contiguous → ikj → reference`. The capture folders include
every repetition, build and test logs, compile commands, source snapshots,
and hashes. [Capture A](benchmark-results/curated/20261201T040259.627748Z-153f607c93d0/metadata.json),
[capture B](benchmark-results/curated/20261201T040517.832815Z-153f607c93d0/metadata.json),
[verified comparison CSV](benchmark-results/curated/step9-comparison.csv)

Speedup is the baseline median CPU time divided by the NEON median in the
same run. Output allocation, initialization, and destruction are included.

| (M,K,N) | NEON CPU µs A / B | Speedup vs. ikj A / B | Speedup vs. contiguous ikj A / B |
|---|---:|---:|---:|
| (32,32,32) | 0.657 / 0.657 | 10.06× / 10.05× | 5.28× / 5.30× |
| (128,128,128) | 39.830 / 39.665 | 4.43× / 4.46× | 2.75× / 2.77× |
| (256,256,256) | 320.395 / 319.818 | 3.83× / 3.82× | 3.54× / 3.55× |
| (512,512,512) | 2491.237 / 2496.624 | 3.82× / 3.81× | 3.63× / 3.63× |
| (63,65,67) | 11.321 / 10.939 | 2.07× / 2.14× | 2.05× / 2.13× |
| (129,257,131) | 128.228 / 127.831 | 2.95× / 2.97× | 3.00× / 3.02× |
| (1,256,256) | 3.886 / 3.905 | 1.24× / 1.23× | 1.16× / 1.15× |
| (256,256,1) | 49.151 / 48.236 | 3.77× / 3.84× | 1.03× / 1.06× |
| (32,256,4) | 1.798 / 1.872 | 11.81× / 11.50× | 11.14× / 10.05× |
| (32,256,16) | 2.431 / 2.431 | 19.24× / 21.22× | 10.26× / 9.98× |
| (32,256,17) | 9.310 / 9.648 | 2.80× / 2.70× | 2.66× / 2.68× |
| (32,256,255) | 59.618 / 56.105 | 3.17× / 3.37× | 3.00× / 3.27× |

On the primary workload, NEON delivered 104.7–104.9 GFLOP/s. Its slowest
sample across both runs was 324.7 µs, versus the fastest contiguous control
at 1,132.5 µs and fastest checked `ikj` at 1,221.0 µs. CPU-time coefficients
of variation stayed below 0.56% for all three on this workload.

For N=1 the new entry point uses the portable loop. The reference took
about 26.1 µs versus 48.2–49.2 µs for `matmul_neon`. At N=17, the extra
column requires a scalar pass over K, and the median is higher than at
N=16. The width-4 baselines varied substantially, reaching 32.85% CPU CV,
so the width-4 ratios are less precise than the primary result. Across the
suite the largest measured wall-to-CPU ratio was 1.027. Results describe
this machine and compiler. Core placement was unmanaged and thermal and
process-list probes were unavailable. The power probe reported AC power
with the battery discharging, from 80% to 78% across the captures.

## Reproduce

From the repository root on Apple Silicon, configure the same architecture
and run the suite in both orders:

```sh
cmake -S . -B build/step9-release -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_BUILD_TYPE=Release -DINFERENCE_BUILD_BENCHMARKS=ON
for order in reference,ikj,ikj_contiguous,neon neon,ikj_contiguous,ikj,reference; do
  python3 scripts/run_benchmarks.py --suite simd --build-dir build/step9-release \
    --warmup 0.2 --min-time 0.2 --repetitions 8 --prevent-idle-sleep \
    --implementation-order "$order"
done
```

Recheck the preserved results from the raw repetitions:

```sh
python3 scripts/summarize_benchmarks.py \
  benchmark-results/curated/20261201T040259.627748Z-153f607c93d0 \
  benchmark-results/curated/20261201T040517.832815Z-153f607c93d0 \
  --csv build/step9-comparison.csv
```
