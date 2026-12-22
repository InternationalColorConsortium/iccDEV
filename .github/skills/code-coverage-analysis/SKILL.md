---
name: code-coverage-analysis
description: Review iccDEV Clang source coverage from direct command line tool runs.
---

# Code coverage analysis

Use [the coverage guide](../../../docs/code-coverage.md) and
[the workflow](../../workflows/ci-code-coverage.yml). Match raw profiles
to ELF build IDs. Compare runs with the same compiler, flags, inputs,
commands and `llvm-cov` objects. Record the SHA and preserve CLI output,
exit codes and sanitizer diagnostics.

Coverage measures execution. Check results in the raw tool output.
For #3225, match `scripts/nonlinear15.tsv` to the traced modes and first
output field in `RunTests.log`. Check pairwise errors and #3227 table parity
in `scripts/apply-summary.md`. Check the six 15-hit calculations in each
`interpolation.txt` and distinguish CPU fallback from SIMD execution.

Keep `Testing/BadTests` separate. Record each expected failure in
`RunBadTests.sh` independently of the runner status. Identify skipped
phases from CI step conclusions.

Follow `.github/instructions/testing.instructions.md` before adding tests.
Remove directed CTests that show no net coverage gain.
