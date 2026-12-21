# Maintainer container

`Dockerfile` builds the current iccDEV source and command line tools with
sanitizers. The image build runs the 12 direct CLI CTests, including the
issue #987 `iccDumpProfile` reproduction. `ctest -V` keeps each tool's output
visible; a nonzero tool exit fails the build. The issue test runs
`iccDumpProfile --read --diag 1` without `-v`. A parse failure exits 1 in
this mode. The test also rejects `Unable to parse` and `1936077618` in the
output.

Build from the repository root:

```bash
docker build -t iccdev:local .
```

Run a built tool directly:

```bash
docker run --rm iccdev:local /workspace/build/Tools/IccDumpProfile/iccDumpProfile -v 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc
```

With `-v`, read the validation report even on exit 0: warnings and noncritical
violations do not change the exit status. A critical error, including a parse
failure, returns `-1` (reported as `255` in the Linux container and `-1` by
PowerShell for a native Windows build).

Use an immutable image digest for comparisons across revisions. For a crash
report, give the exact tool command and durable input, plus the full sanitizer
output and process status. A container or script summary is not a substitute
for that evidence.

The manual `ci-docker` workflow validates image dependencies and runtime
tool availability. Publishing or changing a remote tag requires a separate
maintainer decision.
