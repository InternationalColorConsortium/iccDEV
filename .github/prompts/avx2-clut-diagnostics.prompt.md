# AVX2 CLUT Diagnostics and Optimization

Follow [the AVX2 skill](../skills/avx2-clut-diagnostics/SKILL.md) and
[the build and benchmark commands](../../docs/avx2-clut-diagnostics.md).

Trace linear mode (`0`) on the 15-output CLUT. Verify eight vector lanes
and seven masked lanes. Check smaller fixtures for fallback. Preserve
CPUID, XGETBV, scalar/SSE and AVX-512 behavior. Keep `/arch:AVX2` scoped
to `IccTagLutAvx2.cpp`.

Compare Release checksums on every fixture before reporting throughput.
Distinguish the Windows AVX-512 compile check from runtime dispatch.
For a packed CPU or GPU comparison, follow the
[TIFF example](../../Tools/CmdLine/IccApplyProfiles/Readme.md) and report
the native reference, worker or device counters and any fallback.
Include the SHA, CPU, compiler, presets, trace, command, repeat count,
median throughput in Mpx/s and any lane differences. Report p95 only
when individual measurements are available and identify their source.
