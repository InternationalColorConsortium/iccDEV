# Packed CPU and GPU benchmark results

These historical measurements predate the branch rebase. The original benchmark revisions are unavailable in the current history. Each TIFF timing covers a fresh `iccApplyProfiles` process from launch through final TIFF close and exit. Each GPU batch reused one context, one compiled program or module, and one lookup-table upload. The TIFFs contained RGB8 pixels and used a trilinear RGB-to-eight-channel DeviceLink.

## Where the GPU won

| Host and workload | Result against both packed CPU settings |
|---|---|
| Xeon w5-2465X, RTX 3060, Ubuntu WSL2 CUDA, 4096 × 1024 | At 15 TIFFs the GPU won 21/24 paired trials. At 16, the largest batch tested, it won 24/24. Median times at 16 were 515.2 ms on CUDA, 575.8 ms on CPU16 and 573.0 ms on CPU32. |
| Same Xeon and RTX, Windows OpenCL, 4096 × 1024 | The GPU won 22/24 trials at 16 TIFFs. In a separate 25–32 TIFF sweep with 16-row output strips, 26 was the first size with a lower GPU median than both CPUs. It won 12/24 trials at 26 and 14/24 at 32 across the initial and repeat runs. No consistent crossover was observed through 32. |
| Apple M1, macOS OpenCL, 4096 × 1024 | Both packed CPU settings beat the GPU in all 160 paired trials across batches of 1–8. At eight TIFFs, ordinary eight-worker NEON took 930.0 ms, packed eight-worker NEON took 259.4 ms, and the GPU took 445.2 ms. |

## Image width and strip height

On a 31 × 8193 TIFF, width-adaptive GPU bands cut kernel launches from 129 to 3 compared with the previous 64-row cap. Across 12 pairs, median Windows time fell from 167.8 to 162.1 ms and M1 time fell from 115.8 to 47.6 ms. At 4096 × 1024 both policies needed 45 launches.

The packed CPU beat the adaptive GPU in every paired trial for batches of 1–8 tall/narrow or mixed-width TIFFs on both hosts. For eight mixed-width images with 16-row output strips, Windows medians were 116.7 ms on CPU16, 117.1 ms on CPU32 and 275.4 ms on the RTX 3060. M1 medians were 84.7 ms on CPU4, 80.7 ms on CPU8 and 150.4 ms on the GPU.

## Matched CPU baselines

All five environments processed the same eight 4096 × 1024 inputs with one-row output strips. Times are median milliseconds across 12 complete batch processes. Worker counts, compilers and storage differed across hosts.

| Host | Workers | Ordinary CPU | Packed CPU |
|---|---:|---:|---:|
| Xeon w5-2465X, Windows | 16 | 1034.6 | 312.9 |
| Dell Core i7-14700, Windows | 16 | 835.0 | 232.8 |
| Xeon w5-2465X, WSL2 | 16 | 736.3 | 193.3 |
| Dell Core i7-14700, WSL2 | 16 | 625.1 | 142.3 |
| Apple M1, macOS | 8 | 926.4 | 247.5 |

In a separate six-trial Dell Windows strip-height sweep, packed CPU16 processed eight 4096 × 1024 TIFFs in 228.70 ms with one-row strips, 182.63 ms with 16-row strips and 176.83 ms with 32-row strips. Decoded pixels and non-layout tags matched across strip heights.

## Telemetry overhead

The earlier telemetry comparison in `cd6eac58` measured throughput relative
to an uninstrumented build. On an M1 with NEON and a one-megapixel,
eight-output CLUT, the telemetry build reached 0.74–0.75× with reporting
off, 0.31× with `ICC_PERF_STATS_FILE` set and 0.56–0.60× with
`ICC_PERF_CLUT_TIMING_STRIDE=64`. The sweep used 1, 4 and 8 threads.
Linux x86-64 Clang reached 0.29–0.35× with reporting on and 0.72–0.88×
at stride 64 using 1, 8 and 16 threads. Checksums matched within each sweep.

## Output comparisons

The M1 comparison covered all 16,777,216 RGB8 inputs on an affine 2³ and a nonlinear 17³ CLUT. Four- and eight-worker NEON, both packed CPU modes and the GPU each matched the native M1 CPU reference byte for byte at the same strip height. WSL CUDA also matched its native CPU across both exhaustive tables.

The Windows and WSL 9–16 TIFF sweeps and repeat runs produced 11,439 TIFFs. Every whole-file and ordered-strip hash matched its native CPU reference. The Windows 25–32 TIFF series matched its 16-row references for all 11,154 outputs. Host-specific references matter. In the matched CPU baseline, one M1 output differed from the Xeon output by one code value in 35,106 of 33,554,432 channel bytes.
