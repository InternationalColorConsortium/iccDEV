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

Follow `.github/skills/code-coverage-analysis/SKILL.md` for `Testing/BadTests`
separation, skipped phases, and the net-coverage gate for a new CTest.
