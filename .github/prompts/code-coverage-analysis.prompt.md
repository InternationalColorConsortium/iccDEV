# Code coverage review

Read `docs/code-coverage.md` and `.github/workflows/ci-code-coverage.yml`.
Report the source SHA, instrumented build flags, exact command line tool calls,
their exit codes and output, raw profile count, and `llvm-cov` report. Identify
missing instrumentation and any tool failure hidden by script code or a wrapper.
Use the tool's exit status and raw output for its verdict. Compare
coverage only with an identical compiler, command selection, input set, and
object set.
Separate positive profile conversions from `Testing/BadTests` rejection
controls, and use job step conclusions to report skipped phases. For a new
CTest, follow `.github/skills/code-coverage-analysis/SKILL.md`.
