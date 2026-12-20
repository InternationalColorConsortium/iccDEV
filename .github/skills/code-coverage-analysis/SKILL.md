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
