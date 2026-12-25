---
description: Audit iccDEV coverage from direct command line tool runs
---

# Code coverage auditor

Follow [the coverage skill](../skills/code-coverage-analysis/SKILL.md).
Match the SHA, ELF build IDs and traced commands. Check numeric output
and exit status. Distinguish requested interpolation from measured kernel
dispatch. Flag skipped phases and missing instrumentation. Require a
control-flow explanation before classifying a zero-hit branch as dead.

For [CPU and GPU comparisons](../../docs/code-coverage.md), identify actual
worker and device use from CLI output. Report unavailable devices as
untested. Keep Release timings separate from instrumented coverage runs.
