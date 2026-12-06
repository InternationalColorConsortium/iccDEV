# AVX2 CLUT Diagnostics and Optimization

Use this prompt to inspect the runtime-dispatched AVX2 3D CLUT path without
changing scalar, SSE, or AVX-512 behavior.

## Windows Debug Build

```cmd
cmake --preset vs2022-clangcl-x64-avx2-diagnostics -S Build/Cmake -B out/vs2022-clangcl-x64-avx2-diagnostics
cmake --build out/vs2022-clangcl-x64-avx2-diagnostics --config Debug -- /m /maxcpucount
```

Set source breakpoints in `IccTraceAvx2ClutDispatch()` and
`IccTraceAvx2ClutKernel()` in `IccProfLib/IccSignatureUtils.h`. Capture:

- CPU AVX2 availability and selected dispatch path.
- Output channel count, corner offsets, and interpolation weights.
- Eight-lane vector work and the seven-output masked tail for fifteen outputs.

## Optimization Rules

1. Preserve CPUID and XGETBV runtime dispatch in `CIccCLUT::Interp3d()`.
2. Keep ISA flags scoped to `IccTagLutAvx2.cpp`; never apply `/arch:AVX2`
   globally.
3. Measure throughput only with `ICC_AVX2_CLUT_DEBUG=OFF`; trace timing is
   diagnostic evidence, not a benchmark.
4. Retain scalar/SSE fallback behavior for unsupported CPUs and output counts.
5. Do not treat the default `ci-regression-checks` result as AVX2 execution:
   it does not enable `ICCDEV_ENABLE_AVX2`. The Windows PR ClangCL lane does;
   use an explicit diagnostics build when trace evidence is required.
6. Compare all output counts from 8 through 16 with
   `.github/scripts/iccdev-windows-clut-avx2-benchmark.ps1`.
   Require `output_vector_match=True` for every row; aggregate checksums are
   not sufficient to prove per-lane parity.
7. Treat native MSVC as SSE-only unless new measurements demonstrate a
   repeatable improvement; the supported Windows AVX2 measurement compiler is
   ClangCL.

## Handoff

Record the branch, commit, compiler, CPU model, build preset, trace summary,
benchmark command, p50/p95 timing, and the bit-exact output-vector comparison
in the handoff. See
`docs/avx2-clut-diagnostics.md` for the complete checklist.
