# Bisecting Regressions in iccDEV

Use this workflow to identify, fix, and lock down regressions in profile
generation, validation, conversion, or tool behavior.

## Prerequisites

- A local iccDEV checkout
- A known bad revision and a known good revision or release tag
- A copy-pasteable command that returns success for good commits and failure for
  bad commits
- A build directory for the selected compiler and options, separate from
  unrelated work

See [Build](build.md) for configuration and <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md">Testing</a>
for fixture prerequisites.

## Reproduce

Check the same input and expected result at both endpoints. Use the smallest
command that exposes the regression. If the test needs generated profiles,
put the selected tools on `PATH` and run `(cd Testing && sh CreateAllProfiles.sh)`
from the repository root. Verify the working directory for the actual test.

Classify the failure:

| Type | Example |
|------|---------|
| Validation regression | known-good profile now reports invalid |
| Parse failure | XML/JSON input is rejected unexpectedly |
| ASAN finding | heap-buffer-overflow, use-after-free, SEGV |
| UBSAN finding | signed overflow, enum out-of-range |
| Crash | Process report confirms an unexpected fatal signal or exception |

## Bisect

Use a clean checkout and substitute verified revisions for the placeholders.

```bash
git bisect start <bad-revision> <good-revision>
```

At each revision, rebuild the affected targets. Mark the observed result
with `git bisect good` or `git bisect bad`. Use `git bisect skip` when the
revision cannot be tested, for example after an unrelated build failure.
Use `git bisect reset` to return to the starting revision when finished.

For automation, use `git bisect run` with a check that distinguishes the
target regression from setup problems. Return 125 for an untestable
revision. A validator that exits zero on a specification violation needs
an explicit verdict check.

## Analyze

```bash
git show <commit_sha> --stat
git show <commit_sha> -- <file>
git log -1 --format="%H %s" <commit_sha>
```

Common patterns:

| Pattern | Example |
|---------|---------|
| Rename missed at use sites | variable renamed but checks still use old meaning |
| Case-sensitive filename | passes on Windows, fails on Linux |
| Validation became too strict | legal profiles rejected |
| Validation branches collapsed | PCS/device distinctions lost |
| Size semantics mixed | buffer size compared with file size |
| Reader/writer string mismatch | one path writes a name another cannot parse |
| XML parser limit | large inputs need explicit parser option |

## Fix

- Make the smallest change that fixes the regression.
- Match nearby style.
- Avoid unrelated cleanup.
- Add a short comment only when the invariant is non-obvious.

## Verify

Recheck the original failure and a known-good input. Expand to related
cases where the change affects shared behavior. For the full script suite,
run `(cd Testing && sh RunTests.sh)` after generating the required profiles.
Inspect skipped steps and the detailed validation report.

## Add Regression Coverage

Add the nearest durable guard:

- profile or data file under `Testing/`
- PoC entry under `.github/ci/regression/`
- script gate under `.github/scripts/`
- workflow assertion when the behavior is CI-specific

Use `.github/ci/regression/README.md` as the canonical PoC catalog.

## File Upstream

Security and sanitizer issue format is documented in
`.github/prompts/SECURITY_ISSUE_FORMAT.md`. Include the exact commit, build,
PoC replay, bad output, patch, and clean output when available.
