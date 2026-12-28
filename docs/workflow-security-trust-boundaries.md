# Workflow Security Trust Boundaries

Maintainer quick reference for workflow, script, sanitizer, cache, artifact,
release, labeler, or PR automation changes.

## Visual Model

```mermaid
flowchart LR
    PR[PR checkout] --> Test[Build/test PR code]
    Base[trusted base commit] --> Helpers[.github/scripts + sanitizers]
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
| Helpers | Use the pinned PR base for `.github/scripts` and sanitizers, never the PR checkout. |
| Privileged automation | `pull_request_target`, releases, package pruning, and labelers must not execute PR-head content before mutation. |
| Fork PRs | Never run. Every PR-triggered job requires a same-repository head; the `Fork Automation Gate` fails every fork PR. |
| Exceptions | Mark reviewed exceptions with `preflight: allow-* reason=<short-reason>` so maintainers see them in logs and summaries. |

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
- `ci-pr-action.yml`, `ci-pr-risk-security-analysis.yml` and `ci-pr-win.yml`
  use `_resolve-ci-target.yml` before checkout. For a PR, it checks both
  repositories and the current head. It fetches only the iccDEV branch/tag
  commit graph into a fresh bare repository, without checking out source.
  Pull-request refs, revision expressions, ambiguous names and commits
  unreachable from those branches or tags fail closed.
- `ci-pr-action` requires an open PR targeting `master` and the exact event
  head or manually supplied `expected_head_sha` when a PR is selected. It
  classifies that head against the pinned base and passes the same commits
  to preflight, risk analysis and the selected builds. The summary checks
  out only trusted helpers. Missing base helpers fail the dispatcher rather
  than switching to PR code. Failed resolution never selects another ref.
- Risk and Windows also accept independent manual source selections, so
  they validate their inputs even when called separately. The resolver
  preserves the original PR ref names for Unicode checks, including manual
  PR risk runs. Those names are never checkout inputs. Jobs that only
  consume the dispatcher's commits or GitHub's event SHA do not need a
  separate resolver per build or matrix cell.
- Actor restrictions govern who can start a workflow; they do not prove that
  a selected source ref belongs to iccDEV. A permitted actor cannot waive the
  same-repository target checks.
- Repository Actions settings keep fork PR approval at
  **all external contributors** as a second layer. Do not approve fork
  workflow runs.
- External contributions reach CI only after a maintainer reviews them and
  recreates the change on a same-repository branch.

Treat instruction and skill content from fork PR heads as untrusted. Copilot
code review reads head-branch guidance, so review agent-policy changes against
the trusted base.

Repository settings that require approval for external contributors are an
additional control, not a GitHub-level prohibition on fork runs.
`pull_request`, `pull_request_review` and `pull_request_review_comment`
can use PR-controlled workflow definitions. Source guards describe the
reviewed definitions; they do not make those definitions immutable. A
server-enforced ban on these entry paths requires an event-policy and trusted
dispatcher design, including any workflow paths excluded from that policy.
See GitHub's
[event trust guidance](https://docs.github.com/en/actions/reference/security/securely-using-pull_request_target)
and [Actions execution policies](https://docs.github.com/en/actions/how-tos/administer/control-workflow-execution).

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
