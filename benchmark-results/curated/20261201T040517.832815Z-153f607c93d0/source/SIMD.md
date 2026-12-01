# Step 9 — SIMD and register blocking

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
