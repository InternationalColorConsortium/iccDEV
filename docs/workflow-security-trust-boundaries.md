# Workflow Security Trust Boundaries

Maintainer quick reference for workflow, script, sanitizer, cache, artifact,
release, labeler, or PR automation changes.

## Visual Model

```mermaid
flowchart LR
    PR[PR checkout] --> Test[Build/test PR code]
    Base[trusted base or reviewed fixed helper commit] --> Helpers[.github/scripts + sanitizers]
    Helpers --> Summary[sanitized summaries]
    Helpers --> Scan[preflight + risk scanners]
    Base --> Labelers[labelers]
    Labelers --> WriteToken[least-privilege write token]
    PR -. never supplies helpers .-> Helpers
    PR -. never reaches write token .-> WriteToken
```

## Rules

| Area | Rule |
|------|------|
| PR code | Build/test with read-only credentials and `persist-credentials: false`. |
| Helpers | Source `.github/scripts` and sanitizers from `${{ github.event.pull_request.base.sha || github.sha }}`, not the PR checkout; the fixed scanner compatibility exception below supports older bases. |
| Privileged automation | `pull_request_target`, releases, package pruning, and labelers must not execute PR-head content before mutation. |
| Fork PRs | Never run. Every PR-triggered job requires a same-repository head; the `Fork Automation Gate` fails every fork PR. |
| Exceptions | Mark reviewed exceptions with `preflight: allow-* reason=<short-reason>` so maintainers see them in logs and summaries. |

For the scanner-isolation migration, preflight and risk audits may use the
reviewed immutable helper foundation
<a href="https://github.com/InternationalColorConsortium/iccDEV/commit/dbec0b2aeaa18c7d107aad359558d6772d3e3e44">dbec0b2aeaa18c7d107aad359558d6772d3e3e44</a>
only when the trusted base lacks that capability. The existing workflows
verify the exact checkout and capability before using it, retain every check,
and report the selected helper revision. PR inputs cannot choose the fallback.
A capable base is preferred automatically. This permits one PR without a
separate base update or a CI override.

## Fork Pull Requests Never Run

This is the canonical fork policy; other files link here. It follows
GitHub's guidance on
<a href="https://docs.github.com/en/actions/reference/security/secure-use">secure use of GitHub Actions</a>
and
<a href="https://securitylab.github.com/resources/github-actions-preventing-pwn-requests/">preventing pwn requests</a>.

- Every job triggered by `pull_request`, `pull_request_target` or
  `workflow_run` runs only when the head repository is this repository
  (`github.event.pull_request.head.repo.full_name == github.repository`, or
  `github.event.workflow_run.head_repository.full_name` for `workflow_run`),
  directly or through a guarded `needs` dependency without `always()`.
  `.github/tests/test_ci_maintainer_label_dispatch.py` fails if any job
  can start for a fork PR.
- The single exception is `ci-fork-automation-gate.yml`. It runs on
  `pull_request_target` for every base branch, checks out nothing, reads no
  PR-controlled content, applies `Governance` and fails.
- Skipped fork jobs never satisfy a required check. `PR Summary` is never
  posted, so a fork PR cannot meet the `master` branch rules.
- Manual `workflow_dispatch` paths that accept a PR number reject a fork head
  before any checkout.
- Repository Actions settings keep fork PR approval at
  **all external contributors** as a second layer. Do not approve fork
  workflow runs.
- External contributions reach CI only after a maintainer reviews them and
  recreates the change on a same-repository branch.

Treat instruction and skill content from fork PR heads as untrusted. Copilot
code review reads head-branch guidance, so review agent-policy changes against
the trusted base.
## Clean Preflight Expectations

Enumerate the current workflow surface instead of recording a branch-local
count:

```bash
find .github/workflows -maxdepth 1 -type f \( -name '*.yml' -o -name '*.yaml' \) \
  -printf '%P\n' | LC_ALL=C sort
```

A clean preflight reports no cache, artifact, authentication, PR-script, token,
or CodeQL canaries, and no failures.

Reviewed exceptions should appear as:

```text
[OK] ... reviewed ... exception reason=<short-reason>
```

Rerun the enumeration after adding or removing files under `.github/workflows/`.

## Commands

```bash
PREFLIGHT_BASE_REF=origin/master .github/scripts/preflight-safety-checks.sh --require-tools
gh workflow run ci-preflight-safety.yml --ref <branch>
gh workflow run ci-pr-risk-security-analysis.yml --ref <branch> \
  -f analysis_target='Current branch workflows'
```
