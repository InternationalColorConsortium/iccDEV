# Label Inventory Audit

Use this artifact before changing the managed label manifest.

```text
branch or pull request:
managed manifest source: .github/labels.yml
live inventory command: gh label list --repo OWNER/REPOSITORY --limit 200
managed labels missing live:
legacy live labels:
automated consumers checked:
manual migration or deletion plan:
expected label API writes:
```

Product CodeQL is now manual-dispatch only and does not gate PR status labels.
The snapshots below retain the workflow policy at their recorded revisions.

## Closed-PR status and XML snapshot, 2027-01-01

```text
branch: ci-qa-pr-docker-testing
managed labels: 48 (adds XML; the live XML label keeps its color, and sync
  updates only its description)
live labels: 147
closed PRs with pending: 763 (743 merged, 20 unmerged)
closed unmerged PRs with Merge Ready: 6
automated consumers checked: update-labels.yml, pr-labeler.yml, sync-labels.yml
manual migration or deletion plan: remove the stale status labels once by API;
  update-labels.yml clears them when later PRs close; delete the retired live
  ci:docker label (one closed issue, #3160)
expected label API writes: one per stale status label, the ci:docker deletion,
  and one XML description update after merge
```

## Issue #3237 snapshot, 2026-12-23

On `ci-qa-pr-issue-3227`, all 47 managed names matched the 147 live labels
case-insensitively. GitHub stores `CI` as `ci` and `question` as `Question`.
Retain those spellings and the 100 unmanaged labels. Only three descriptions
change. `ci:codeql` and `codeql-ready` are informational now that
`ci-codeql-security.yml` runs automatically. `Merge Ready` describes the
CI, draft and merge-state checks in `update-labels.yml` without implying
review approval. No label migration or deletion is needed.

## Issue #3046 snapshot, 2026-11-08

```text
branch: ci-qa-pr-docker-testing (local staging branch ci-qa-pr-3045-scan-build-labels)
managed manifest source: .github/labels.yml
live inventory command: gh label list --repo InternationalColorConsortium/iccDEV --limit 500 --json name
managed labels: 58
live labels: 145
managed labels missing live: CI, ci:codeql, question
legacy live labels: 90 (retained; no deletion requested)
automated consumers checked: ci-maintainer-pr-dispatch.yml, ci-pr-action.yml,
  ci-codeql-security.yml, ci-docker-pr.yml, update-labels.yml, sync-labels.yml
manual migration or deletion plan: none; keep codeql-ready as an existing alias
expected label API writes after merge: create the three missing managed labels;
  sync-labels.sh may also update any color or description drift it detects
```

The count is a live-versus-branch snapshot, not a request to delete legacy
labels. No label synchronization or remote CI was started for this audit.

## PR #3050 Docker-label retirement

The maintainer chose to retain the existing manual `ci-docker.yml` workflow
and retire the duplicate PR Docker workflow and `ci:docker` control label.
The managed manifest count changes from 58 to 57. The earlier snapshot above
remains a historical record. `ci:docker` already exists in the live repository;
label sync does not delete legacy labels, so a maintainer should remove that
live label after this PR merges and the default-branch manifest no longer
declares it.
