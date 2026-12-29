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

Use the build and benchmark commands in
[AVX2 CLUT diagnostics](../../../docs/avx2-clut-diagnostics.md).

1. Select linear mode (`0`). The default `ci-regression-checks` lane exercises
   the fallback. The Windows PR ClangCL lane enables AVX2. Verify dispatch
   in a diagnostic build with `ICCDEV_ENABLE_AVX2=ON` and `ICC_AVX2_CLUT_DEBUG=ON`.
2. Break at `IccTraceAvx2ClutDispatch()` and `IccTraceAvx2ClutKernel()` in
   `IccProfLib/IccSignatureUtils.h`. Check CPU support, corner offsets,
   weights and the 8 + 7 output split. Preserve CPUID, XGETBV and fallbacks.
3. Compare every `Testing/CLUT` profile on matched ClangCL baseline and AVX2
   Release builds without tracing or coverage. Require bit-identical output
   and matching `iccBenchApply` checksums. Native MSVC uses SSE2.
4. Treat Windows AVX-512 as a compile/link check. For comparisons with other
   [opt-in backends](../../../docs/build.md), match the host, compiler and
   input first. Verify the packed TIFF samples against that host's ordinary
   CMM. Check `packed-cpu-fused` or `packed-gpu` in stderr before attributing
   a timing result to that implementation. Keep telemetry off for timing.

Report branch, SHA, CPU, compiler, dispatch trace, benchmark command,
repeat count, median Mpx/s, output comparison and unresolved Windows issues.
`iccBenchApply -csv` reports the median, minimum and maximum. A p95
requires individual measurements from a separate source.
