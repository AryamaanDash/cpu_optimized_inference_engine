# Step 9 compiler inspection

[Diagnostics for the original kernels](vectorization.txt) report that Clang
auto-vectorizes the `ikj` column loop at width 4 with interleave count 4. The
[linked `ikj` disassembly](binary-ikj.txt) confirms four vector FMA instructions
per main-loop iteration. The vector path checks the span and possible overlap,
then loads B and C, performs the FMA, and stores C at each step of K. For
N=256 the checked loop leaves a 16-column scalar suffix.

The [linked contiguous control](binary-ikj-contiguous.txt) also emits four
vector FMA instructions per wide iteration, adds a four-wide vector remainder
path, and omits `Matrix` element bounds checks. For N=256 its nonoverlapping
vector path covers all columns. Each step of K still loads and stores C.

In the [linked NEON kernel](binary-neon.txt), the main 4×16 reduction loop
starts at `0x100005620`. It loads four B vectors once, reads four A values,
and executes 16 `fmla.4s` instructions per K step. The accumulators are zeroed
before the loop and stored to C after the loop exits. The loop body has no
accumulator memory traffic, calls, or SIMD register spills. Stack accesses
outside the reduction loop save registers and hold outer-loop state. The
tail paths contain four-wide FMAs and scalar `fmadd` for the final columns.

[Source assembly](matmul_neon.s) shows the same main reduction loop at
`LBB1_11`. The [intrinsics diagnostics](matmul_neon.txt) concern automatic
loop transformations, while the linked instructions confirm the explicitly
vectorized arithmetic. [Baseline assembly](matrix.s) and the linked output
document the comparison paths. The [manifest](manifest.json) pairs these files
with the exact measured binary and compiler options, and lists the hashes of
the [Debug](debug-tests.log), [sanitizer](sanitizer-tests.log), and
[x86-64](x86-tests.log) verification logs.
