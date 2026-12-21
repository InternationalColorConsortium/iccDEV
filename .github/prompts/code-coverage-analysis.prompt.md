# Code coverage review

Read `docs/code-coverage.md` and `.github/workflows/ci-code-coverage.yml`.
Report the source SHA, instrumented build flags, exact command line tool calls,
their exit codes and output, raw profile count, and `llvm-cov` report. Identify
missing instrumentation and any tool failure hidden by script code or a wrapper.
Use the tool's exit status and raw output for its verdict. Compare
coverage only with an identical compiler, command selection, input set, and
object set.
Separate positive profile conversions from `Testing/BadTests` rejection
controls. Compare each tool exit with its stated expectation, even when an
output file exists. Use job step conclusions to report skipped phases.

Do not add scripts, CTests, or other test files without explicit maintainer
direction. Reuse the existing CI and Testing infrastructure. For RunTests.sh,
use one-line direct CLI invocations with literal arguments and no shell logic
that changes the tool's output or exit status.
