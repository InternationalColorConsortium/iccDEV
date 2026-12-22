# Code coverage review

Use [the coverage skill](../skills/code-coverage-analysis/SKILL.md).
Report the SHA, compiler and flags, inputs, commands, exit codes, raw
output, matched profile counts and `llvm-cov` results. Identify skipped
phases, missing instrumentation and any mismatch between tool output and
the report. Check numerical results even when both calls exit 0.
Report the kernel selected at runtime for each SIMD build.
Check the exported Cube samples, imported domain curves and rejection
messages against the per-tool coverage reports.
Read `combined/line-gains.tsv` in order and report Registry gains separately.
