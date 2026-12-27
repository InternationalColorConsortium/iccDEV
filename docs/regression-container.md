# Maintainer container

The image build runs all registered CLI CTests with sanitizers and
`ctest --no-tests=error -V`. A failed CTest stops the build. Tests for
expected violations can match the report with `PASS_REGULAR_EXPRESSION`,
which ignores the tool's exit code.
For #987, `iccDumpProfile --read --diag 1` omits `-v` so a parse failure
exits 1. The test also rejects `Unable to parse` and `1936077618` in the
output.

Build from the repository root:

```bash
docker build -t iccdev:local .
```

Run a built tool directly:

```bash
docker run --rm iccdev:local /workspace/build/Tools/IccDumpProfile/iccDumpProfile -v 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc
```

With `-v`, valid profiles and warning-only results exit 0.
Noncompliance exits 1. A critical error, including a parse
failure, returns `-1` (reported as `255` in the Linux container and `-1` by
PowerShell for a native Windows build).

Use an immutable image digest for comparisons across revisions. For a crash
report, give the exact tool command and durable input, plus the full sanitizer
output and process status. A container or script summary is not a substitute
for that evidence.

The manual `ci-docker` workflow validates image dependencies and runtime
tool availability. Publishing or changing a remote tag requires a separate
maintainer decision.
