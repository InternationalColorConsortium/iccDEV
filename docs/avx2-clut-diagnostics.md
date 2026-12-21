# AVX2 CLUT Diagnostics and Optimization Handoff

## Purpose

The AVX2 3D CLUT implementation is runtime-dispatched from
`CIccCLUT::Interp3d()`. `IccSignatureUtils.h` provides opt-in tracepoints for
examining that decision and the kernel inputs without affecting normal builds.

## Diagnostic Configuration

Use the Windows ClangCL diagnostics preset:

```cmd
cmake --preset vs2022-clangcl-x64-avx2-diagnostics -S Build/Cmake -B out/vs2022-clangcl-x64-avx2-diagnostics
cmake --build out/vs2022-clangcl-x64-avx2-diagnostics --config Debug -- /m /maxcpucount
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
Capture these counters by running the affected iccDEV tool directly in a
perf-enabled build.
For lower profiling cost, set `ICC_PERF_CLUT_TIMING_STRIDE` to a power of two
from 2 through 1024. Call and output-channel counts remain exact. The elapsed
fields then estimate full-workload time from one timed call per stride within
each thread and interpolation kind; `clut_all_timed_samples_*` shows the sample
count. The default stride of 1 times every call. A kind with fewer calls than
the stride on each thread can have zero timed samples and no elapsed estimate.

### Capture Dispatch Evidence

Timing builds must leave diagnostics disabled. Build a separate Debug AVX2
configuration with `-DICC_AVX2_CLUT_DEBUG=ON`, then use the checked-in fixtures
to capture dispatch and lane evidence:

```bash
iccFromXml Testing/CLUT/avx2-3d-15-output.xml /tmp/clut-fifteen.icc
iccApplyNamedCmm Testing/CLUT/avx2-3d-8-output.txt 3 0 /tmp/clut-fifteen.icc 0 \
  > /tmp/clut-fifteen.log 2>&1
grep 'AVX2 CLUT' /tmp/clut-fifteen.log
```

An AVX2-capable host reports `selected=1`, `vector_outputs=8`, and
`masked_outputs=7` for the fifteen-output fixture. The eight-, nine-, eleven-,
and fourteen-output fixtures confirm SSE2 fallback without entering the AVX2
trace helper. This demonstrates dispatch selection and lane coverage; the
logged nanoseconds are diagnostic evidence only and must not be presented as
throughput.
ICC profile fixtures support up to 15 output channels, so a 16-lane AVX-512
case requires an in-memory test surface rather than a serializable profile.

## Tracepoints

Set source breakpoints in these functions:

| Function | Evidence |
|----------|----------|
| `IccTraceAvx2ClutDispatch()` | CPU AVX2 availability, output count, selected path, CLUT data pointer, and corner offsets |
| `IccTraceAvx2ClutKernel()` | Full-vector and masked-tail output counts, elapsed nanoseconds, and interpolation weights |

The fifteen-output fixture exercises eight full-vector outputs and seven masked
outputs. All other serializable output counts retain SSE2 after sustained-load
measurements failed to show a repeatable AVX2 benefit.

## Optimization Protocol

1. Use diagnostics to establish the selected path and inputs.
2. Rebuild with `ICC_AVX2_CLUT_DEBUG=OFF` before collecting measurements.
3. Keep the AVX2 compiler flag scoped to `IccTagLutAvx2.cpp`.
4. Preserve the CPUID and XGETBV runtime checks in `CIccCLUT::Interp3d()`.
5. Compare output values against the scalar/SSE fallback before accepting any optimization.
6. Run the same `iccBenchApply` workload on every tracked `Testing/CLUT`
   fixture in matched baseline and AVX2 Release builds.
7. Require identical checksums. `iccBenchApply` hashes raw float bit patterns,
   so a rounded aggregate cannot hide lane swaps or canceling errors.

```powershell
out\clut-baseline\bin\Release\iccFromXml.exe `
  Testing\CLUT\avx2-3d-15-output.xml out\avx2-3d-15-output.icc
out\clut-baseline\bin\Release\iccBenchApply.exe `
  -repeats 11 1 out\avx2-3d-15-output.icc 0
out\clut-avx2\bin\Release\iccBenchApply.exe `
  -repeats 11 1 out\avx2-3d-15-output.icc 0
```

Configure the Windows comparison with the same ClangCL QA preset family so
the optional AVX2 implementation is the only intentional build difference:

```powershell
$env:VCPKG_ROOT = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\vcpkg'
cmake --preset vs2022-clangcl-x64-clut-baseline-qa-flags `
  -S Build\Cmake -B out\clut-baseline
cmake --preset vs2022-clangcl-x64-avx2-qa-flags `
  -S Build\Cmake -B out\clut-avx2
cmake --build out\clut-baseline --config Release `
  --target iccFromXml iccBenchApply -- /m /maxcpucount
cmake --build out\clut-avx2 --config Release `
  --target iccBenchApply -- /m /maxcpucount
```

The Visual Studio presets run vcpkg manifest installation during CMake
configuration. A separate `vcpkg integrate install` or `vcpkg install` step is
not required. Do not compare the native MSVC preset against the ClangCL AVX2
preset when attributing a performance difference to AVX2; that also changes
the compiler. The dedicated baseline and AVX presets suppress only the
repository's existing Microsoft CRT compatibility deprecations so benchmark
build output remains actionable; normal build presets retain those warnings.

The AVX2 kernel uses full vectors plus masked loads and stores for the remaining
one through seven outputs. Dispatch is limited to 15 outputs.
Native MSVC is intentionally left on the SSE2 path:
the August 2026 Windows measurements found its AVX2 code slower. Use ClangCL
for the Windows AVX2 preset. Do not introduce FMA or a wider ISA requirement
without separate compiler flags and corresponding runtime capability checks.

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
