---
name: avx2-clut-diagnostics
description: >
  Diagnose runtime-dispatched AVX2 3D CLUT interpolation, collect trace
  evidence, validate vector and masked-tail output, and prepare optimization
  handoff data.
allowed-tools:
  - bash
  - read
  - grep
  - glob
  - shell(git:*)
---

# AVX2 CLUT Diagnostics

Use this skill for source-level AVX2 CLUT debugging and performance handoff.
Do not use diagnostic traces as throughput benchmarks.

## 1. Build the Diagnostic Configuration

On Windows:

```cmd
cmake --preset vs2022-clangcl-x64-avx2-diagnostics -S Build/Cmake -B out/vs2022-clangcl-x64-avx2-diagnostics
cmake --build out/vs2022-clangcl-x64-avx2-diagnostics --config Debug -- /m /maxcpucount
```

On Linux, configure with `-DICCDEV_ENABLE_AVX2=ON` and
`-DICC_AVX2_CLUT_DEBUG=ON`.

The default `ci-regression-checks` build does not enable
`ICCDEV_ENABLE_AVX2`; it validates the portable fallback rather than the AVX2
kernel. The Windows PR ClangCL lane enables AVX2, but use this explicit
diagnostic configuration when trace evidence is required.

## 2. Inspect the Dispatch

Set breakpoints in `IccTraceAvx2ClutDispatch()` and
`IccTraceAvx2ClutKernel()` in `IccProfLib/IccSignatureUtils.h`. Confirm AVX2
is selected only with CPU support and the measured winning output count: 15.
Record offsets, weights, vector outputs, masked outputs, and elapsed time.

## 3. Measure and Validate

Reconfigure with `ICC_AVX2_CLUT_DEBUG=OFF` before measuring. Preserve CPUID,
XGETBV, scalar/SSE fallback behavior, and bit-exact per-lane output.

Run the same `iccBenchApply` workload from matched baseline and AVX2 Release
builds for the performance decision:

```powershell
C:\path\to\baseline-build\bin\Release\iccFromXml.exe `
  Testing\CLUT\avx2-3d-15-output.xml out\avx2-3d-15-output.icc
C:\path\to\baseline-build\bin\Release\iccBenchApply.exe `
  -repeats 11 1 out\avx2-3d-15-output.icc 0
C:\path\to\avx2-build\bin\Release\iccBenchApply.exe `
  -repeats 11 1 out\avx2-3d-15-output.icc 0
```

Repeat for every tracked `Testing/CLUT` fixture. Windows AVX2 measurements use
ClangCL; native MSVC remains on SSE2 because its AVX2 implementation regressed.
Require identical checksums from both builds.

Do not enable `ICC_AVX2_CLUT_DEBUG` or coverage while comparing cycle counts.
Keep instrumented timings separate from the ordinary throughput baseline.

## Handoff

Provide the branch and commit, target CPU, compiler, diagnostic trace summary,
benchmark command, p50/p95 timing, output-vector comparison, and any pending
Windows-specific investigation.

## Reference

`../../../docs/avx2-clut-diagnostics.md`
