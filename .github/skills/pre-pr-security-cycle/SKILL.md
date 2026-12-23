---
name: pre-pr-security-cycle
description: >
  Reference checklist for maintainer-requested pre-PR screening: code,
  build/test, SAST/CodeQL, dynamic sanitizer checks, fixes, and concise
  handoff. Maintainers decide which steps apply.
allowed-tools:
  - bash
  - read
  - grep
  - glob
  - shell(git:*)
  - shell(gh:*)
---

# Pre-PR Security Cycle

Use this skill when a maintainer requests pre-PR or pre-push screening for an
iccDEV change, most often one touching C/C++, CMake, CI, release packaging,
sanitizer policy, CodeQL, or other security automation. The steps are
reference material from prior issues, pull requests and the Git log, not
mandatory gates. Maintainers are the decision makers: they may request local
chores, the maintainer image, selected CI workflows, or open a PR directly.
Suggested hosted screening runs `ci-qa-pr` (`longbuildctest.yml`) and
`ci-codeql-security` on the branch head.

## Scope

- Keep the branch focused on one feature, fix, or governance change.
- Do not bundle opportunistic cleanup unless it is required for the check to
  pass.
- Identify whether the change is contributor code, maintainer infrastructure,
  or both.
- For maintainer infrastructure, prefer a conservative security-review loop:
  run the relevant local scanners, patch confirmed findings, retest, and record
  any accepted scanner noise with a clear rationale.
- Runner-reduction changes must retain trusted-base sanitizer sourcing,
  sanitization for every workflow output, and path-gated coverage for container
  changes.

## Loop

Apply the steps the maintainer requests; skip or reorder the rest.

1. Implement the smallest complete change.
2. Build and run the nearest deterministic tests.
3. Run SAST for the changed surface.
4. Run dynamic, sanitizer, packaging, or artifact checks for the changed
   surface.
5. Fix confirmed findings.
6. Repeat only the checks affected by the fix.
7. If hosted pre-PR screening is requested, push the branch and run
   `ci-qa-pr` (`longbuildctest.yml`), other applicable build workflows and
   `ci-codeql-security` on the same head. Wait for terminal results on that
   head.
8. Review the complete diff and directly affected consumers before pushing.
   Follow `../../../AGENTS.md` for scope and review limits.
9. Agents open a PR only with explicit user authorization; a maintainer may
    open one at any stage. `ci-pr-action` with `ci_scope=full` on the PR
    head provides final cross-platform builds, profile checks, and direct
    command line tool runs. A push or rebase on an
    open same-repository PR targeting `master` starts the bounded fast lane
    automatically. Completion refreshes status labels. Every PR targeting
    `master` also runs CodeQL automatically. Verify `PR Summary` and
    `CodeQL Security Analysis` on the current head, then check labels and
    merge state. If `ci-pr-action` is absent, dispatch its trusted `master`
    workflow with `pr_number` and `expected_head_sha`, then refresh labels
    manually. See `../../../docs/label-system.md` for commands and stacked-PR
    limits.
10. Report the current head, checks and results, and unresolved issues
    concisely.

For focused local iteration, run
`.github/scripts/preflight-safety-checks.sh --fast-lane=matlab` for MATLAB-only
work, or plain `--fast-lane` for other changed workflow/script surfaces. These
skip local CodeQL database/query work. Use direct tool calls:
MATLAB-only changes use the focused MATLAB build and QA, while the full local
or hosted preflight remains the final workflow security signal.

Use the current maintainer image and its installed local tooling where
applicable. Keep local, pre-PR hosted, and PR-head results distinct when
reporting.

## SAST Selection

| Change | Suggested static checks |
|--------|-------------------------|
| Workflow YAML | Workflow governance prompt, YAML parse, `jactionlint`, `zizmor`, CodeQL Actions analysis, expression-in-run scan |
| Python script | Python syntax check and CodeQL Python analysis |
| Shell script | ShellCheck and `zizmor`; CodeQL Actions covers inline workflow `run:` blocks, not standalone shell scripts |
| C/C++ or CMake security path | CodeQL local script or hosted `ci-codeql-security`; query changes also require a positive fixture and a safe negative control |
| Parser/profile/tool behavior | Code review hunting prompt plus sanitizer build where practical |
| Release, WASM, vcpkg | Governance prompt plus package/runtime smoke logs |
| Dockerfile or container image | `hadolint`, Trivy config/image scan, Dockle/Grype/Syft when practical |

CodeQL does not replace YAML, shell, or permissions review.

For workflow changes, also review
`../../../docs/workflow-security-trust-boundaries.md`. PR workflows that build
PR code must use trusted-base `.github/scripts` helpers for sanitizers,
summaries, and reusable workflow logic; any PR-controlled helper execution must
be test-only and explicitly visible in preflight output.

## Dynamic Checks

Choose the smallest dynamic check that proves the changed behavior:

- Direct command line tool call on a durable profile for profile/tool changes.
- ASAN/UBSAN/IntSan command for parser or untrusted input changes.
- Docker runtime smoke and image vulnerability/secret scan for container
  changes.
- MCP runtime changes must validate every affected Docker image variant. Assert
  that discovered CLI tools match `TOOL_BINARIES` and inspect optional-capability
  flags; do not use a fixed health-tool count shared across variants.
- Dockerfile checks must not be advisory-only when container files changed:
  run `hadolint` and Trivy config, then build, scan, or smoke the affected image
  when practical.
- Confirm that container-surface (`image_definition_changed`) changes select
  workflow-security gates without adding a Docker verification job or full PR
  matrix to the aggregate status.
- For container changes, validate the same helper checks that the publishing
  workflow validates, including patch checkers, applicators, environment
  banners, and direct CLI and API behavior.
- WASM validation and parity for Emscripten changes.
- Release ZIP/checksum/artifact shape check for release packaging changes.
- vcpkg consumer smoke for port/export changes.

## References

- `../../../docs/pre-pr-security-cycle.md`
- `../../../docs/workflow-security-trust-boundaries.md`
- `../../../docs/build.md`
- `../../../docs/codeql.md`
- `../../../docs/regression-workflow-governance.md`
- `../../prompts/audit-workflow-governance.prompt.md`
- `../../prompts/build-and-test.prompt.md`
- `../../prompts/code-review-hunting.prompt.md`
