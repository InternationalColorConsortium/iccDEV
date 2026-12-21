---
name: code-coverage-analysis
description: Review iccDEV Clang source coverage from direct command line tool runs.
---

# Code coverage analysis

Read `docs/code-coverage.md` and the exact commands in
`.github/workflows/ci-code-coverage.yml`. Record the source SHA, compiler,
profile inputs, commands, tool exit codes, and `llvm-cov` object set. Preserve
raw tool output and sanitizer diagnostics. Do not infer tool success from script
code or a wrapper summary. Compare coverage only with the same
build and command selection. A covered line is not proof that the tool detected
a defect.

Keep `Testing/BadTests` out of positive sweeps. Verify its deliberate failures
through `Testing/RunBadTests.sh`, recording the actual tool exits separately
from the runner's success. Count skipped phases from CI step conclusions, not
from summary text or the existence of a log file.

Do not add a script, CTest, or other test file without explicit maintainer
direction. Reuse the existing CI and Testing inputs. A new RunTests.sh check
must be a one-line invocation of the iccDEV CLI with literal arguments, with
its raw output and exit status visible; reject shell logic that can mask or
underreport a failure.
