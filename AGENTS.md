# AGENTS.md -- iccDEV

This is the single agent entry point for iccDEV. GitHub Copilot, Claude Code
and other `AGENTS.md`-aware agents read it directly. Repository-wide Copilot
rules are in `.github/copilot-instructions.md`, and path-specific rules are in
`.github/instructions/*.instructions.md`.

## Maintainer Authority

Documentation, instructions, prompts, skills, agent files, QA examples and
past artifacts are reference material drawn from the issue tracker, pull
requests, the Git log and the documentation, not a rigid operating contract.
Maintainers are the decision makers and use prudent judgment at every point
of control. Pre-PR, pre-push and similar checks are requests a maintainer may
make, not mandatory gates; checks enforced by the current build, workflow or
branch rules still apply, and the fork pull request security stop is never
optional. Use `git log -p -- <path>` to see why a
recommendation exists, fit optional steps to the current request, revision,
platform and risk, explain coverage gaps and correct stale guidance. Respect
explicit user limits and applicable specifications. Review, authorization,
safety and release controls stay in effect until a maintainer decides
otherwise; an agent does not waive them. Other files link here rather than
restating this section.

## Ground Rules

- Check `git --no-pager status --short --branch` before edits.
- Prefer focused changes with exact direct CLI repros.
- For documentation changes, follow `docs/documentation-maintenance.md` for
  Doxygen-safe links and the bounded graph-light check; require an empty
  `docs/generated/doxygen-warnings.log` and do not add generated output to Git.
- Use 2-space C++ indentation, K&R braces, `m_` members, and return-value errors.
- Interpret process status alongside the tool verdict. See `docs/testing.md`.
- Fork pull requests never run in CI, and no change may let one run; see
  `docs/workflow-security-trust-boundaries.md`.
- Use sanitizer builds for bug hunting; see `.github/instructions/build-system.instructions.md`.
- Reproduce tool defects with durable inputs and the unpatched command line
  tools. Record the exact command, exit status, and complete output. Judge the
  tool's status and raw output directly; script code and wrapper summaries are
  not defect verdicts. Prefer CodeQL for suitable known defects identified
  through bisected commits.
- For legacy packed intent decoding and named-color overprint behavior, run
  `iccApplyNamedCmm` and `iccApplySearch` directly on the relevant profiles.
- Optional pre-PR screening, PR-head checks, readiness and handoff follow
  `docs/pre-pr-security-cycle.md`. Create or reopen a PR only with explicit
  user authorization; a push, CI request or review request does not authorize
  one. Before reporting a PR ready, verify `PR Summary` on its current head
  and any CodeQL analysis requested by the maintainer. Hosted preflight and
  Linux risk analysis are required summary gates for every resolved
  same-repository PR head, including `synchronize`. Product C/C++ CodeQL
  runs only by manual dispatch and is not a required PR check.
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
- Keep the pure Python `iccdev-mcp` Python 3.10+ package contract separate from
  the compiled `iccdev` CPython 3.11-3.14 wheel contract. For MCP behavior or
  packaging changes, use `.github/skills/mcp-server-qa/SKILL.md` and require
  source tests plus the relevant installed-package, native, or image smoke;
  record skipped native tests as unverified coverage.
- The published unified container is a native `linux/amd64` and `linux/arm64`
  manifest. Build and smoke each platform before publishing a tag; Apple
  Silicon Docker hosts must select `linux/arm64` without emulation.
- Python CI and rolling releases share `.github/scripts/build-python-wheels.sh`.
  `ci-json-python` uses all five lanes in `_build-python-wheels.yml`.
  `ci-latest-release` disables its separate macOS lane and builds arm64
  wheels before desktop CMake, MATLAB MEX and mobile cores on one Mac.
  Use the matrix and tool versions at the revision under test. Keep installed-wheel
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
| CPU and GPU presets, packed TIFFs and historical benchmarks | `docs/build.md`, `Tools/CmdLine/IccApplyProfiles/Readme.md`, `Testing/gpu-local/CLI-results.md` |
| Pull request screening, readiness and handoff | `docs/pre-pr-security-cycle.md`, `.github/skills/pre-pr-security-cycle/SKILL.md` |
| Release version bump | `.github/skills/version-bump/SKILL.md`, `.github/prompts/version-bump.prompt.md` |
| Maintainer local Git/devenv defaults | `docs/linear-stack-workflow.md` |
| ClusterFuzzLite integration | `.github/ci/cfl/README.md`, `.github/skills/clusterfuzzlite/SKILL.md` |
| Stacked PR and fast-lane workflow | `.github/skills/stacked-pr-fast-lane/SKILL.md` |
| Focused pull request review | `.github/skills/code-review/SKILL.md` |
| Code-review bug hunting | `.github/prompts/code-review-hunting.prompt.md` |
| Regression bisect workflow | `.github/prompts/bisect-regression.prompt.md` |
| Unified maintainer container | `docs/regression-container.md` |
| Memcheck and Helgrind commands | `.github/ci/valgrind/README.md`, `docs/build.md` |
| Regression container prompt | `.github/prompts/regression-container-maintainer.prompt.md` |
| Source coverage | `docs/code-coverage.md`, `.github/skills/code-coverage-analysis/SKILL.md` |
| Detector and Fil-C reporting windows | `docs/sanitizer-coverage.md` |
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
The package comes from `Build/Cmake/wasm-package/stage.sh`; validate it with
`wasm-stage/test_all.js` and `wasm-stage/regression.js` as described in
`.github/skills/wasm-build-test/SKILL.md`.

## AVX2 CLUT Diagnostics

Trace linear interpolation (`0`) with `vs2022-clangcl-x64-avx2-diagnostics`.
For timing, compare `vs2022-clangcl-x64-avx2-qa-flags` with its ClangCL
baseline and require identical `iccBenchApply` checksums for every
`Testing/CLUT` profile. AVX2 dispatch requires 15 outputs. Native MSVC uses SSE2.
Windows ClangCL compiles AVX-512 for QA but keeps AVX2 and SSE2 dispatch.
For packed CPU and GPU work, compare against the same host's single-threaded
CMM and verify actual backend use before reporting timings.
