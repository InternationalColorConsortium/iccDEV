---
description: Audit iccDEV coverage from direct command line tool runs
---

# Code coverage auditor

Follow [the coverage skill](../skills/code-coverage-analysis/SKILL.md).
Verify the source SHA, ELF build IDs and exact CLI commands. Check raw
output alongside each exit status. For #3225, confirm that the reported
values come from the first output channel in `RunTests.log`. Flag missing
instrumentation, skipped phases and discrepancies.
