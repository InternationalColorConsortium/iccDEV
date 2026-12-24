# Pre-PR Security Cycle

Reference checklist for optional, maintainer-requested screening of a branch
before or after opening a PR. Maintainers choose which steps apply, as
described in the Maintainer Authority section of
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/AGENTS.md">AGENTS.md</a>.
It is most useful for C/C++, CMake, CI, release packaging, sanitizer or
security automation changes. This page is the canonical source for
screening, PR-head checks, readiness and handoff.

## Validation Stages

1. Local (when requested): in a clean worktree, use the current maintainer
   image and applicable local tools to build, test, preflight, scan, and run
   dynamic checks. Record the image digest and source revision.
2. Hosted branch screen (suggested): push the branch and run `ci-qa-pr`
   (`gh workflow run longbuildctest.yml --ref BRANCH`) and
   `ci-codeql-security` (`gh workflow run ci-codeql-security.yml --ref BRANCH`)
   on its exact head. Record run IDs, head SHA, failures and skips; repeat
   affected checks after a fix.
3. Open the PR: a maintainer may do so at any stage, including without
   screening. Agents open or reopen a PR only with explicit user
   authorization.
4. Each PR push or rebase starts the bounded `ci-pr-action` fast lane. The status
   labeler refreshes afterward. Preflight and Linux risk analysis run once for
   every resolved same-repository PR head, including `synchronize`, and must
   succeed for `PR Summary` to pass. Changed paths and `ci_scope` do not skip
   these security gates. The expensive core, sanitizer, JSON, MCP and MATLAB
   lanes do not run on `synchronize`. A maintainer may dispatch `ci-pr-action`
   with `ci_scope=full` for final
   cross-platform builds, profile checks and direct command line tool runs.
   After a rebase, `ci-rebase-safety` adds only the `Rebase Safety` context.
   Before reporting readiness, verify `PR Summary` and any maintainer-requested
   `CodeQL Security Analysis` on the current head, then labels and merge
   state. If `ci-pr-action` is absent, dispatch the trusted `master` workflow
   with `pr_number` and `expected_head_sha`, then refresh labels; see
   `label-system.md` for commands and stacked-PR limits.
5. Handoff: report the branch and commit, changed surface, local and hosted
   results (run IDs, not raw logs), known skips or deferrals, and the
   merge-readiness signal.

## Focused Checks

Keep the branch to one concern; for maintainer branch grooming, apply the
repository-local Git defaults in `linear-stack-workflow.md`. Pick the
smallest checks that prove the changed surface, fix confirmed findings within
scope, and rerun only the affected checks.

| Changed surface | Static checks | Dynamic checks |
|-----------------|---------------|----------------|
| Workflow YAML | `audit-workflow-governance.prompt.md`, YAML parse, `jactionlint`, `zizmor`, preflight canaries, CodeQL Actions, expression-in-run scan; review `workflow-security-trust-boundaries.md` | Runner-reduction changes keep trusted-base helpers, sanitized outputs and path-gated container coverage |
| Python script | Syntax check and CodeQL Python | Focused tests |
| Shell script | ShellCheck and `zizmor` (CodeQL covers inline `run:` blocks only) | Focused tests |
| C/C++ or CMake | `.github/scripts/run-codeql-local.sh` or hosted `ci-codeql-security`; query changes add a positive fixture and a safe negative control | ASan/UBSan/IntSan builds and direct tool runs on durable profiles |
| Parser, profile or tool behavior | `code-review-hunting.prompt.md` | Sanitizer build and direct CLI runs |
| MATLAB MEX or wrapper | `.github/instructions/matlab-code-review.instructions.md` | Focused MATLAB checks in `matlab-bindings.md` |
| Dockerfile or container | `hadolint`, Trivy config; Dockle/Grype/Syft when practical | Build, scan and smoke the affected image, including the helpers the publishing workflow validates; confirm `image_definition_changed` selects workflow-security gates only |
| MCP runtime | Source tests | Validate every affected image variant: discovered CLI tools match `TOOL_BINARIES` and optional-capability flags are reported; no fixed tool count |
| Release, WASM, vcpkg | Governance prompt | Release ZIP/checksum/artifact shape, WASM parity, or vcpkg consumer smoke |

CodeQL does not replace YAML, shell or permissions review. Keep maintainer
infrastructure findings classified as fixed, accepted with rationale, or
deferred.
## Stacked PR and Fast-Lane Handoff

Use `.github/skills/stacked-pr-fast-lane/SKILL.md` only when the maintainer
explicitly requests a stack. Keep each layer focused,
synchronize the stack before handoff, and report the stack order with each PR's
head SHA. Fast lane is a maintainer-only, same-repository PR accelerator; it
complements the PR checks and never runs for forks.

## Fork Pull Requests

Fork PRs never run; see `workflow-security-trust-boundaries.md`. Because
Copilot code review reads head-branch guidance, compare same-repository
agent-policy changes with the trusted base.
## Local Fast Lane

During focused iteration, scan only changed workflows and scripts and skip the
expensive local CodeQL databases and query-resolution pass:

```bash
.github/scripts/preflight-safety-checks.sh --fast-lane=matlab
```

The MATLAB fast lane limits changed-file discovery to `ci-matlab.yml` and the
preflight script itself. It still runs YAML parsing, available workflow
linters, cache and security canaries, injection/trust checks, ShellCheck when
     needed, and the permission audit. Pair it with only the
focused MATLAB dynamic tests in `docs/matlab-bindings.md`. Use plain
`--fast-lane` for changed-only checks across other workflow/script surfaces.

Before finalizing maintainer-owned workflow or security changes, a maintainer
may request the full local preflight without `--fast-lane`. The hosted
preflight and Linux risk-analysis gates remain mandatory for each resolved
same-repository PR head. The automatic risk call enables blocking findings
and sets `run_windows_audit: false`. A manual risk dispatch can run both
platforms. `--require-tools` remains available when every optional local
scanner must be present.

## SAST, DAST, and CodeQL Boundaries

Preflight runs CodeQL for workflow and Python script changes. Product C/C++
analysis runs through manual `ci-codeql-security` dispatch. Maintainers choose
local or hosted CodeQL for the current change.
The local fast lane intentionally defers CodeQL to the full local or hosted
run; it is an iteration aid, not the final security signal.
Pair it with workflow-governance checks, jactionlint, yamllint, ShellCheck, and
container scanners because no single tool covers the full CI threat model.

DAST in this repository usually means exercising built binaries and packaged
artifacts with hostile or representative profiles, not a web scanner. Use
sanitizer runs, direct CLI checks, Docker runtime checks, WASM parity, and
release-asset validation as the dynamic phase.

## Minimal Evidence

Record only evidence that informs the maintainer's merge decision:

- exact command or workflow name;
- exit status or GitHub conclusion;
- key sentinel count, artifact name, checksum, or alert status;
- known skip, suppression, or post-merge follow-up.

Preserve complete tool output and sanitizer stacks for defect reproductions.

## References

- `build.md`
- `codeql.md`
- `linear-stack-workflow.md`
- `workflow-security-trust-boundaries.md`
- `regression-workflow-governance.md`
- `.github/skills/pre-pr-security-cycle/SKILL.md`
- `.github/prompts/audit-workflow-governance.prompt.md`
- `.github/prompts/build-and-test.prompt.md`
- `.github/prompts/code-review-hunting.prompt.md`
