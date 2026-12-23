---
name: pre-pr-security-cycle
description: >
  Optional, maintainer-requested pre-PR screening: build/test, SAST/CodeQL,
  dynamic sanitizer checks, fixes, and concise handoff. Maintainers decide
  which steps apply.
allowed-tools:
  - bash
  - read
  - grep
  - glob
  - shell(git:*)
  - shell(gh:*)
---

# Pre-PR Security Cycle

Use this skill when a maintainer requests pre-PR or pre-push screening. The
canonical stages, per-surface check table, fast-lane notes and evidence rules
are in `../../../docs/pre-pr-security-cycle.md`; maintainer authority is in
`../../../AGENTS.md`. Fork PRs never run; see
`../../../docs/workflow-security-trust-boundaries.md`.

## Loop

Apply the steps the maintainer requests; skip or reorder the rest.

1. Keep the branch to one concern and identify whether it changes contributor
   code, maintainer infrastructure, or both.
2. Implement the smallest complete change.
3. Run the static and dynamic checks for the changed surface from the
   Focused Checks table in the canonical doc.
4. Fix confirmed findings and repeat only the affected checks.
5. Review the complete diff and directly affected consumers before pushing.
6. Follow the doc's Validation Stages for the optional hosted screen
   (`ci-qa-pr` and `ci-codeql-security`), PR authorization, PR-head checks
   and readiness.
7. Report the current head, checks and results, and unresolved issues
   concisely. Keep local, hosted branch and PR-head results distinct.

For focused workflow or script iteration, use
`.github/scripts/preflight-safety-checks.sh --fast-lane` (or
`--fast-lane=matlab`) as described in the doc's Local Fast Lane section.