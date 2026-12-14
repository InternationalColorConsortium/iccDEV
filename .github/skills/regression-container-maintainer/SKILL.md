---
name: regression-container-maintainer
description: >
  Use the published unified iccDEV container for maintainer smoke testing,
  pull request validation, issue reproduction, sanitizer review, and CI handoff.
allowed-tools:
  - bash
  - read
  - grep
  - glob
  - shell(git:*)
  - shell(docker:*)
  - shell(gh:*)
---

# Unified Container Maintainer

Use this skill for repeatable maintainer operations in
`ghcr.io/internationalcolorconsortium/iccdev`.

## Required Inputs

1. Operation: basic smoke, PR validation, or issue reproduction.
2. Image selector: choose `latest`, `ci-qa-pr-docker-testing`,
   `ci-publish-colourbill-ctrl`, a full-SHA tag, or a release tag at run time;
   do not embed a particular SHA as a reusable
   default.
3. PR, issue, branch, or commit reference.
4. Affected tool and smallest focused regression.
5. Expected pass and failure signals.
6. Host evidence directory.

## Workflow

1. Read `../../../docs/regression-container.md`.
2. Pull the selected tag, resolve it to a digest, record the digest and source
   revision, and execute the digest rather than the mutable tag.
3. Confirm that the selected published tag is a `linux/amd64` and `linux/arm64`
    manifest with `docker buildx imagetools inspect --raw`. On Apple Silicon,
    require the native `linux/arm64` image; do not accept an emulated amd64
    result as ARM validation.
4. Mount only an evidence directory and start a disposable container.
5. Require a clean initial Git worktree.
6. For a PR, fetch `pull/<number>/head` and check out the ref detached.
7. For an issue, reproduce with existing project tools and saved inputs.
8. Rebuild the affected target, then run the focused regression and registered
    CTest wrapper.
9. For local PR proof, pull the matching published integration image when
    validating `ci-qa-pr-docker-testing` or `ci-publish-colourbill-ctrl`;
    otherwise pull the selected published
    image. Record its resolved digest, mount the reviewed worktree read-only,
    and copy it to container-local scratch space. Run the local canonical-image
    build, reject compiler warnings, and run CTest excluding only the `slow` and
    `calculator` labels.
10. When the PR-specific behavior is in an excluded suite, run its focused CTest
    wrapper in addition to the local container envelope.
11. For AFL/CFL work, run `iccdev-fuzz-env`, record the patch-stack counts, and
    run the smallest matching smoke (`iccdev-afl-smoke.sh --patches` or
    `.github/ci/cfl/build.sh --patches`) before broader validation.
12. Run broader CTest or GCC 15.2 strict parity only after the focused check
    passes.
13. For coverage or profiling work, use a separate build tree and inventory
    `lcov`, `genhtml`, `gcovr`, `llvm-cov`, `llvm-profdata`, `gprof`, `perf`,
    `strace`, and the pinned `$ICCDEV_FLAMEGRAPH_DIR`. Run
    `iccdev.profiling-smoke` for `ENABLE_PROFILING=ON` builds. Treat unavailable
    hardware counters as environment evidence, not a correctness failure.
14. Scan logs for compiler warnings, ASAN, UBSAN, and signal termination.
15. For authorized CI, select the workflow for the stage. See
    `docs/pre-pr-security-cycle.md` for branch QA and PR validation.
16. Use only `latest`, `ci-qa-pr-docker-testing`, `ci-publish-colourbill-ctrl`,
    full-SHA, or release tags as selectors. Resolve the selector at run time; never hardcode one SHA tag as
    a long-lived workflow default. Existing legacy tags are continuity-only; do
    not introduce, recommend, or depend on other branch, run, or image-variant
    tags.
17. Confirm the canonical image digest and hosted validation explicitly.
18. Report exact image tag, digest, source revision, commands, results, evidence,
    and workflow URLs.

For container/MCP runtime changes, run
`python3 .github/scripts/iccdev-container-smoke.py "$IMAGE"` before dispatch.
It checks real MCP and REST operations and requires native validation in the
unified image. Keep stdin open through the last response and report the dynamic
inventory. Use `python3 -m pytest iccdev-mcp/tests -q` for the focused scanner,
entrypoint, server, and REST contracts; do not use CI as the first validation.

## Safety Gates

- Do not mount the Docker socket, SSH keys, or GitHub token into untrusted code.
- Do not use custom C++ reproducers.
- Do not use `git clean` to mask a dirty image.
- Interpret tool and container status separately. See `docs/testing.md`.
- Attribute sanitizer findings by stack-frame paths.
- Preserve evidence outside the disposable container.

## References

- `../../../docs/regression-container.md`
- `../../../docs/regression-workflow-governance.md`
- `../../prompts/regression-container-maintainer.prompt.md`
- `../../instructions/build-system.instructions.md`
- `../../instructions/testing.instructions.md`
- `../../instructions/workflow-governance.instructions.md`
