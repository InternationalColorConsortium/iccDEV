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
Keep the published summary focused on measured coverage and test status.
Keep PR-specific tables and correctness checks in the detailed artifacts.

For #1199, compare both localized text exports in `scripts/Format/` to
the authored inputs. Check for `A\x00B` and `A\x01B` in both tag dumps
and compare the four returned ICC files byte for byte.

For #3218, check both returned `meas` dumps in `RunTests.log` for
`0x0000028F` and the numeric flare in both `scripts/Format/` exports.
The four ICC files should be identical.

For #3225, match `scripts/nonlinear15.tsv` to the traced modes and first
output field in `RunTests.log`. Check the six 15-hit calculations in each
`interpolation.txt` and read `dispatch.txt` for CPU fallback.
For #3096 and #3231, check the three imported ranges, xCLR tags, Cube
samples and rejection diagnostics. Review the per-tool function and
branch counts in `combined/tools/` before classifying unexecuted code.
Replay the Cube, pairwise, #3227 column and spectral checks with
`python3 .github/scripts/check-apply-coverage.py coverage-report/scripts`.

Read `combined/line-gains.tsv` in column order. Each group adds to the
preceding groups. Registry gains stay outside combined totals. Check
`registry/results.tsv` for PAWG failures and dump verdicts separately.

Keep `Testing/BadTests` separate. Record each expected failure in
`RunBadTests.sh` independently of the runner status. Identify skipped
phases from CI step conclusions.

Follow `.github/instructions/testing.instructions.md` before adding tests.
Measure fixture and Testing script changes locally with the same binaries
before and after. Prefer additions with a net gain in combined coverage.
Use the coverage guide's focused specification and interoperability examples
when assessing a check with no gain. Report its measured coverage change and
the concrete behavior protected.
