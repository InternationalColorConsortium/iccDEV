# AVX2 CLUT Diagnostics and Optimization Handoff

## Purpose

The AVX2 3D CLUT implementation is runtime-dispatched from
`CIccCLUT::Interp3d()`. `IccSignatureUtils.h` provides opt-in tracepoints for
examining that decision and the kernel inputs without affecting normal builds.

## Diagnostic Configuration

From the repository root in a Visual Studio 2022 Developer Command Prompt, run

```cmd
set "VCPKG_ROOT=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg"
cmake --preset vs2022-clangcl-x64-avx2-diagnostics -S Build/Cmake -B out/clut-debug
cmake --build out/clut-debug --config Debug -- /m
```

The preset enables `ICCDEV_ENABLE_AVX2=ON` and
`ICC_AVX2_CLUT_DEBUG=ON`. The latter is compiled into IccProfLib only and must
remain disabled for release builds and throughput measurements.

## Performance Telemetry

Configure a separate release build with
`-DICCDEV_ENABLE_TELEMETRY=ON` to collect aggregate, opt-in library
telemetry. The library remains silent unless `ICC_PERF_STATS_FILE` names a
report file. The report records CLUT calls by scalar/SSE2/AVX2/AVX-512 path,
output-channel counts, aggregate CLUT elapsed nanoseconds, and threaded-CMM
call, pixel, strip, active-worker, and elapsed-time totals. The original
`clut_calls_*`, `clut_calls_outputs_*`, and `clut_elapsed_ns` fields count only
linear 3D interpolation. Additive `clut_all_*` fields count every CLUT entry
point: 1D, 2D, linear and tetrahedral 3D, 4D, 5D, 6D, and ND. They include
per-kind calls and elapsed nanoseconds, total calls and elapsed nanoseconds,
aggregate scalar/SSE2/AVX2/AVX-512 dispatch counts, output-channel counts
through 16, and an over-16 count. The elapsed totals
sum call durations; when calls overlap across threads, they are not wall time.
`threaded_elapsed_ns` measures the wall duration inside the worker-pool Apply
calls and includes synchronization. Each process appends one report block.
If live thread counters cannot be read within one second, the block starts
with `report_partial=1` and counts only threads that have exited.
Capture these counters by running the affected iccDEV tool directly in a
perf-enabled build.
For lower profiling cost, set `ICC_PERF_CLUT_TIMING_STRIDE` to a power of two
from 2 through 1024. Call and output-channel counts remain exact. The elapsed
fields then estimate full-workload time from one timed call per stride within
each thread and interpolation kind; `clut_all_timed_samples_*` shows the sample
count. The default stride of 1 times every call. A kind with fewer calls than
the stride on each thread can have zero timed samples and no elapsed estimate.

### Capture Dispatch Evidence

With the Debug AVX2 tools on PATH, select linear interpolation (`0`).
Tetrahedral mode (`1`) uses `Interp3dTetra()` and bypasses the AVX2 kernel.

```bash
iccFromXml Testing/CLUT/avx2-3d-15-output.xml /tmp/clut-fifteen.icc
iccApplyNamedCmm Testing/CLUT/avx2-3d-8-output.txt 3 0 /tmp/clut-fifteen.icc 0
```

On an AVX2-capable host, expect `selected=1`, `vector_outputs=8` and
`masked_outputs=7`. In the AVX2 preset, the 8-, 9-, 11- and 14-output
fixtures exercise SSE2. Outside Windows, the AVX-512 preset can take
precedence for all these sizes; Windows keeps the AVX2 and SSE2 paths.
Trace times include instrumentation overhead.

## Tracepoints

Set source breakpoints in these functions:

| Function | Evidence |
|----------|----------|
| `IccTraceAvx2ClutDispatch()` | CPU AVX2 availability, output count, selected path, CLUT data pointer, and corner offsets |
| `IccTraceAvx2ClutKernel()` | Full-vector and masked-tail output counts, elapsed nanoseconds, and interpolation weights |

## Optimization Protocol

Use a Visual Studio 2022 Developer PowerShell session at the repository root.
Build both variants with ClangCL. These targeted builds share the same
vcpkg dependencies and skip the default DLL staging step.

```powershell
$env:VCPKG_ROOT = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg'
cmake --preset vs2022-clangcl-x64-clut-baseline-qa-flags -S Build\Cmake -B out\clut-baseline
cmake --preset vs2022-clangcl-x64-avx2-qa-flags -S Build\Cmake -B out\avx2
cmake --build out\clut-baseline --config Release --target iccFromXml iccBenchApply -- /m
cmake --build out\avx2 --config Release --target iccBenchApply -- /m
$env:Path = "$PWD\out\clut-baseline\vcpkg_installed\x64-windows\bin;$env:Path"
.\out\clut-baseline\bin\Release\iccFromXml.exe Testing\CLUT\avx2-3d-15-output.xml out\clut15.icc
.\out\clut-baseline\bin\Release\iccBenchApply.exe -repeats 11 0 out\clut15.icc 0
.\out\avx2\bin\Release\iccBenchApply.exe -repeats 11 0 out\clut15.icc 0
```

Repeat for every `Testing/CLUT` profile, including `nonlinear15.xml`.
Require identical checksums of the raw float outputs. The [build guide](build.md)
explains the runtime layout. For the interpolation check, compare channel
one of `nonlinear15` using the commands in
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md">Testing/README.md</a>.

Keep diagnostics, telemetry and coverage off for timing. The comparison
presets suppress existing CRT deprecation warnings. Preserve scalar/SSE
fallbacks, CPUID and XGETBV checks, and per-file ISA flags. Any additional
instruction set, including FMA, needs its own compiler and runtime checks.
Keep the CPUID checks and the offset and weight arrays in the wide-path
helpers that `CIccCLUT::Interp3d()` calls. A local array in `Interp3d()`
gives every call, including 3-output CLUTs, a stack frame and canary under
`-fstack-protector-strong` or `/GS`. Confirm with a disassembly that
`Interp3d()` has no stack-check reference.

## Independent interpolation check

The 2 × 2 × 2 grid in `nonlinear15.xml` stores 15 adjacent float32 outputs
at each node, with the blue input changing fastest
([ICC.2:2023 §11.2.3, Table 113](https://archive.color.org/specification/ICC.2-2023.pdf#page=147)).
Only the white corner contributes to channel 1. Trilinear interpolation
therefore gives `R*G*B` and tetrahedral interpolation gives `min(R,G,B)`.
For the first input (0.25, 0.5, 0.75), the exact results are 0.09375 and
0.25. For channels 2 through 15, both methods reproduce the affine function
`0.32*R + 0.16*G + 0.08*B + (channel-1)/100` before float rounding.

For an independent MATLAB calculation, let `V` be the 15-by-8 matrix of
big-endian float32 table values read as doubles and `x` one RGB row.

```matlab
[v,j] = sort(x,'descend');
corners = 1 + [0 cumsum(2.^(3-j))];
tetra = -diff([1 v 0]) * V(:,corners).';
linear = interpn(reshape(V(1,:),2,2,2),1+x(3),1+x(2),1+x(1));
```

Using each row of `V` in `interpn`, the six inputs in `nonlinear15.txt`
gave maximum absolute differences of 4.10e-8 (linear) and 3.25e-8
(tetrahedral) against the ten-decimal `iccApplyNamedCmm` output on Clang 22.
These are observed differences across 180 components. They do not replace
the byte comparison between optimized and reference implementations.

## Handoff Record

Record the following with each optimization attempt:

| Item | Record |
|------|--------|
| Revision | Branch and commit SHA |
| Environment | Windows version, CPU model, compiler, and preset |
| Diagnostics | Dispatch decision, output count, vector/tail split, and trace summary |
| Correctness | Scalar/SSE output comparison |
| Measurement | Release command, workload, iteration count, and results |
| Decision | Accepted change, rejected experiment, or pending investigation |

Use `.github/prompts/avx2-clut-diagnostics.prompt.md` for one-off work and
`.github/skills/avx2-clut-diagnostics/SKILL.md` for the repeatable workflow.
