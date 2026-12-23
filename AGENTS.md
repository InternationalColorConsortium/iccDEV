# AGENTS.md -- iccDEV

This is the shared starting point for maintainers and agents. `CLAUDE.md` and
`GEMINI.md` route here. See `.github/copilot-instructions.md` and
`.github/instructions/*.instructions.md` for path-specific guidance.

Documentation, instructions, prompts, skills, agent files, QA examples and
past artifacts are reference material drawn from prior experience in the
issue tracker, pull requests, the Git log and the documentation. They are not
a rigid operating contract. Maintainers are the decision makers and use
prudent judgment at every point of control. Pre-PR, pre-push and similar
checks described here are requests a maintainer may make, not mandatory
gates. Use `git log -p -- <path>` to check why a recommendation exists.
Apply judgment to the current request, revision, platform and risk. Adapt
optional steps, explain coverage gaps and correct stale guidance as you
learn. Respect explicit user limits, applicable specifications and checks
enforced by the current build, workflow or branch rules. Review,
authorization, safety and release controls below and in the referenced
instructions stay in effect until a maintainer decides otherwise; an agent
does not waive them.

## Ground Rules

- Check `git --no-pager status --short --branch` before edits.
- Prefer focused changes with exact direct CLI repros.
- Keep documentation links Doxygen-safe: use relative Markdown links for
  generated Markdown pages and `\ref` for generated source files. Use absolute
  GitHub HTML anchors for repo-only resources; relative HTML anchors can break
  in the packaged site even when Doxygen emits no warning. Before handing off
  documentation changes,
  run the bounded graph-light Doxygen check in
  `docs/documentation-maintenance.md` and require an empty
  `docs/generated/doxygen-warnings.log`. Time is valuable: reserve full graph
  generation for release packaging or graph changes, not routine prose edits.
  Keep `HAVE_DOT=YES` for checked-in diagrams. Do not add generated output to Git.
- Use 2-space C++ indentation, K&R braces, `m_` members, and return-value errors.
- Interpret process status alongside the tool verdict. See `docs/testing.md`.
- For C or C++ source or header changes, a maintainer may request
  `.github/scripts/run-codeql-local.sh` on the revision to be pushed, or use
  the hosted `ci-codeql-security` workflow instead. Infrastructure preflight
  alone does not run the C++ queries.
- Use sanitizer builds for bug hunting; see `.github/instructions/build-system.instructions.md`.
- Reproduce tool defects with durable inputs and the unpatched command line
  tools. Record the exact command, exit status, and complete output. Judge the
  tool's status and raw output directly; script code and wrapper summaries are
  not defect verdicts. Prefer CodeQL for suitable known defects identified
  through bisected commits.
- For legacy packed intent decoding and named-color overprint behavior, run
  `iccApplyNamedCmm` and `iccApplySearch` directly on the relevant profiles.
- Pre-PR screening is optional and maintainer-directed. When a maintainer
  requests local chores, use the current maintainer image and local tools for
  the applicable builds, preflight, scanners and dynamic checks. A suggested
  hosted screen runs `ci-qa-pr` (`longbuildctest.yml`) and
  `ci-codeql-security` on the same branch head. A maintainer may instead open
  a PR directly; `ci-pr-action` and the automatic CodeQL check then validate
  the PR head. Agents still open a PR only with explicit authorization.
- Every PR targeting `master` runs `ci-codeql-security` automatically.
  Same-repository PRs also run the `ci-pr-action` fast lane on each push or
  rebase. The trusted status labeler refreshes after validation completes.
  Verify `PR Summary` and `CodeQL Security Analysis` on the current head.
  Check labels and merge state before reporting readiness. To retry
  `ci-pr-action`, dispatch the trusted `master` workflow with `pr_number` and
  `expected_head_sha`. See `docs/label-system.md` for commands and stacked-PR
  limits. A maintainer decides whether a full-scope run is needed before
  merge.
- Keep agent changes within requested files and unavoidable direct consumers.
  Report new scope before editing it. Review the complete diff and run focused
  positive and negative checks before an authorized push, then hand control
  back to the maintainer. Do not create contract matrices, expand PR bodies,
  or add process artifacts for automated review. Use automated review only
  to confirm completed work; stop if it exposes unexpected scope.
- Every new or relocated ICC-owned C/C++ source or header must retain the
  complete BSD-3-Clause notice derived from `LICENSE.md`; run
  `.github/scripts/check-license-notices.py` before review. Abbreviated,
  placeholder, or omitted notices are blocking defects. Preserve third-party
  and generated-file attribution as directed by their provenance.
- For MCP runtime checks, validate every Docker image variant against its
  discovered capabilities. Do not hard-code a total tool count.
- Keep the pure Python `iccdev-mcp` Python 3.10+ package contract separate from
  the compiled `iccdev` CPython 3.11-3.14 wheel contract. For MCP behavior or
  packaging changes, use `.github/skills/mcp-server-qa/SKILL.md` and require
  source tests plus the relevant installed-package, native, or image smoke;
  record skipped native tests as unverified coverage.
- The published unified container is a native `linux/amd64` and `linux/arm64`
  manifest. Build and smoke each platform before publishing a tag; Apple
  Silicon Docker hosts must select `linux/arm64` without emulation.
- Python CI and rolling-release wheels share `_build-python-wheels.yml`
  between `ci-json-python` and `ci-latest-release`. Use the matrix and
  tool versions at the revision under test. Keep installed-wheel
  tests and their binary NumPy dependency aligned across all lanes. Primary CI
  disables shared wheel artifact upload and fails on empty test collection; release
  CI enables explicitly named artifact intake validated by
  `.github/scripts/validate-python-release-wheels.py` with an independent
  `--lane` inventory, complete license checks, checksums, and provenance;
  PyPI publication uses explicit `pypi_packages` selection on the manual
  `ci-latest-release.yml` workflow. Keep `iccdev` and `iccdev-mcp` staging,
  trusted-publisher identities, outcomes, and post-publication smoke tests
  separate. Run public-package smoke tests after every selected publication and
  report their diagnostic outcomes without blocking later package publications.
  Require complete package inventories, dual checksums, release
  attestations, the protected `release` environment, and OIDC publishing.
  Validate downloaded release wheels with `--release` to require the full
  inventory without CI identifier files. Require RECORD file coverage, secure
  hashes, and sizes before attestation; ZIP CRCs alone do not prove this contract.
- Rolling-release MCP artifacts are a separate universal wheel and sdist,
  validated by `.github/scripts/validate-mcp-release-package.py`. Keep the
  Windows/Linux source, installed wheel, and installed sdist checks in the
  `mcp-package` job. Prove parent/child imports and console stdio/REST behavior
  with `iccdev-mcp-package-smoke.py`; do not infer installed behavior from
  editable installs. Preserve the `iccdev_mcp` namespace and optional native
  capability failures. MCP distributions participate in checksums/provenance;
  publish them through the same protected trusted-publishing workflow without
  combining the MCP package contract with the compiled-wheel inventory.
- MATLAB public entry points that require arguments must provide actionable
  bare-invocation errors pinned by `matlab/tests/test_usage_guidance.m`.
  Interactive examples must show visible UI defaults first; label hidden or
  headless options as automation-only. Shape errors must explain row semantics
  and include copy/paste-ready single-item and batch examples.

## Navigation

| Need | File |
|------|------|
| Build, test, style, CI | `.github/copilot-instructions.md` |
| Apple mobile static cores and smoke app | `docs/build.md` |
| Manual iOS example app helpers | `examples/ios-apply-preview/README.md`, `examples/ios-benchapply/README.md`, `examples/ios-clut-editor/README.md`, `.github/skills/ios-manual-examples/SKILL.md` |
| iOS CLUT editor POC | `examples/ios-clut-editor/README.md`, `.github/skills/ios-clut-editor/SKILL.md` |
| AVX2 CLUT diagnostics and optimization handoff | `docs/avx2-clut-diagnostics.md` |
| Pull request preparation and handoff | `docs/pre-pr-security-cycle.md` |
| Release version bump | `.github/skills/version-bump/SKILL.md`, `.github/prompts/version-bump.prompt.md` |
| Maintainer local Git/devenv defaults | `docs/linear-stack-workflow.md` |
| ClusterFuzzLite integration | `.github/ci/cfl/README.md`, `.github/skills/clusterfuzzlite/SKILL.md` |
| Pre-PR security skill | `.github/skills/pre-pr-security-cycle/SKILL.md` |
| Stacked PR and fast-lane workflow | `.github/skills/stacked-pr-fast-lane/SKILL.md` |
| Focused pull request review | `.github/skills/code-review/SKILL.md` |
| Code-review bug hunting | `.github/prompts/code-review-hunting.prompt.md` |
| Regression bisect workflow | `.github/prompts/bisect-regression.prompt.md` |
| Unified maintainer container | `docs/regression-container.md` |
| Memcheck and Helgrind commands | `.github/ci/valgrind/README.md`, `docs/build.md` |
| Regression container prompt | `.github/prompts/regression-container-maintainer.prompt.md` |
| Source coverage and build-configuration timing | `docs/code-coverage.md`, `.github/skills/code-coverage-analysis/SKILL.md` |
| New CLI tool onboarding | `.github/prompts/add-new-tool.prompt.md` |
| Manual iOS examples | `.github/prompts/ios-manual-examples.prompt.md` |
| iOS CLUT editor planning | `.github/prompts/ios-clut-editor.prompt.md` |
| Contributor onboarding | `.github/prompts/contributor-onboarding.prompt.md` |
| Apply-path throughput benchmark | `Tools/CmdLine/IccBenchApply/Readme.md` |
| Native HEIF inspection and extraction QA | `Tools/CmdLine/IccHeifDump/Readme.md`, `.github/ci/test-data/heif/Readme.md` |
| Security repro | `.github/prompts/reproduce-security-issue.prompt.md` |
| IIS ISAPI endpoint QA | `.github/skills/iis-isapi-qa/SKILL.md` |
| Issue filing format | `.github/prompts/file-security-issue.prompt.md` |
| Library hardening | `.github/instructions/icc-library-code.instructions.md` |
| Workflow hardening | `.github/instructions/workflow-governance.instructions.md` |
| Maintainer label system | `docs/label-system.md` |
| Label triage prompt | `.github/prompts/maintainer-label-triage.prompt.md` |
| Label triage audit agent | `.github/agents/maintainer-label-triage.agent.md` |
| Testing details | `.github/instructions/testing.instructions.md` |
| Python bindings | `.github/instructions/python-bindings.instructions.md` |
| MATLAB MEX bindings | `.github/instructions/matlab-mex.instructions.md` |
| MATLAB MEX code review | `.github/instructions/matlab-code-review.instructions.md` |
| MATLAB build, IccJSON conversion, and QA | `docs/matlab-bindings.md` |
| MATLAB spectral TIFF assurance and manual viewer | `matlab/examples/spectral_tiff_assurance.m`, `matlab/examples/spectral_viewer.m` |
| MATLAB binding and IccJSON tests | `.github/skills/matlab-bindings-test/SKILL.md` |
| MATLAB binding debug | `.github/prompts/debug-matlab-bindings.prompt.md` |
| Python binding tests | `.github/skills/python-bindings-test/SKILL.md` |
| MCP server QA and package/runtime handoff | `.github/skills/mcp-server-qa/SKILL.md`, `iccdev-mcp/docs/build-and-test.md` |
| WASM build tests | `.github/skills/wasm-build-test/SKILL.md` |
| MCP subprocess debug | `.github/prompts/debug-mcp-subprocess.prompt.md` |
| Python/Cython debug | `.github/prompts/debug-python-bindings.prompt.md` |
| Documentation maintenance | `docs/documentation-maintenance.md` |

## CFL Harness Scope

Keep the six command-line CFL targets as filesystem-backed CLI wrappers. The
in-process targets are the intentional exceptions: consume only public headers,
compile the engine sources as separate translation units, and never include a
CLI implementation or call `processLuts()`.

| group | targets | covers |
| --- | --- | --- |
| `core` | `profileparse`, `cmmapply`, `profilevisualize`, `writerserialize` | profile parsing, bounded CMM application, visualization, and serialization |
| `formats` | `xmlparse`, `jsonparse`, `connectconfig` | XML/JSON profile parsing and IccConnect configuration round trips |
| `assessment` | `pawgreport` | in-memory PAWG assessment and compression verdicts |

Keep them separate rather than folding serialization into the model target, so
a crash stays attributable to one layer.

The official ClusterFuzzLite lane builds all eight in-process targets above.
Keep its `address`, `undefined`, and `memory` builds separate, pass all compiler
and linker instrumentation through the OSS-Fuzz environment, require matching
Clang 21 or 22 compilers across AFL, CFL, and ClusterFuzzLite, and keep the
workflow limited to manual dispatch and the nightly schedule.
The ClusterFuzzLite memory build must bootstrap the pinned instrumented libc++
and libc++abi, reject libstdc++ or another libc++ at runtime, and replay the
pinned #2687 artifact before fuzzing. A report crossing an uninstrumented C++
runtime boundary is not attributable to iccDEV.

Keep `cmmapply` controls outside the ICC header: an optional three-byte trailer
selects direction, intent, and interpolation without corrupting the encoded
profile size. Keep at least one schema-shaped IccConnect configuration seed in
`.github/ci/test-data`, use the dedicated config dictionary, and preserve
reset and non-reset round-trip coverage for top-level and nested `CIccCfg*`
objects. Traverse a bounded set of later nested array elements directly, and
leave the config input limit owned by the runner rather than duplicating it in
the harness.

Temporary CFL MSan workarounds live as individual issue patches under
`.github/ci/fuzz-patches/cfl`. The default fuzz build attempts every patch and
continues after drift or prior integration; `--strict` is only for maintaining
the patch inventory. Retire one issue patch at a time after its normal source
fix lands.

An in-process target that needs a CLUT raster also needs a corpus that still
contains one. `max_seed_bytes` and libFuzzer's `max_len` both removed the only
CLUT-bearing seed at their old defaults (#2120), which left such a target
reporting runs, coverage and a clean exit while never executing the layer it
exists to cover. Both defaults now admit it, and dropping a seed committed
under `.github/ci/test-data` is a hard error rather than a silent prune. Raise
`max_len` alongside the cap when adding a target that consumes large structured
inputs -- they are independent gates. Validate with

```bash
.github/ci/cfl/build.sh --targets profilevisualize,writerserialize --seconds 30
```

## WASM Scope

WASM now ships as a staged Node/npm-style module package. Do not expect or
restore legacy `wasm/*.html`, `wasm/*.css`, or `wasm/*.js` browser UI assets.
Use `.github/skills/wasm-build-test/SKILL.md` for the current module smoke and
profile parity checks.

## AVX2 CLUT Diagnostics

Trace linear interpolation (`0`) with `vs2022-clangcl-x64-avx2-diagnostics`.
For timing, compare `vs2022-clangcl-x64-avx2-qa-flags` with its ClangCL
baseline and require identical `iccBenchApply` checksums for every
`Testing/CLUT` profile. AVX2 dispatch requires 15 outputs. Native MSVC uses SSE2.
