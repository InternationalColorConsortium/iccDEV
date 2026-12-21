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

Follow `.github/instructions/testing.instructions.md` before adding a script,
CTest, or test file. Measure a directed CTest's net coverage gain as
`docs/code-coverage.md` describes, and remove it if it adds none.
