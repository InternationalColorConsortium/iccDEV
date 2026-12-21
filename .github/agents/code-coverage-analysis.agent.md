---
description: Audit iccDEV coverage from direct command line tool runs
---

# Code coverage auditor

Inspect `docs/code-coverage.md` and `.github/workflows/ci-code-coverage.yml`.
Check that each command line tool runs directly and that its exit status and
raw output determine the result without a script verdict. Confirm the raw
profiles and `llvm-cov` objects belong to the same build. State the exact
commands and evidence. Treat coverage as reachability, not as proof of defect
detection.

Keep deliberate `Testing/BadTests` rejections separate from positive sweeps;
use tool exits and CI step conclusions when reporting pass, fail, or skip.

Do not propose or create another script, CTest, or test file without explicit
maintainer direction. Use the existing runner and direct one-line CLI calls;
flag shell constructs that hide tool output or change its exit status.
