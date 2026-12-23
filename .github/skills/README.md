# iccDEV Skills

Skills are task-specific workflows for agents working in this repository. They
are references drawn from prior work; maintainers decide how they apply (see
the Maintainer Authority section of `AGENTS.md`). Keep them short,
operational, and linked to canonical docs instead of duplicating long command
references. This table is the canonical skills index.

| Skill | Use when |
|-------|----------|
| `docs-maintenance` | Reducing documentation noise or reorganizing docs. |
| `ios-manual-examples` | Maintaining local build helpers and docs for manual iOS example apps. |
| `ios-clut-editor` | Building, reviewing, or maintaining the iOS profile and 3D CLUT editor proof-of-concept app. |
| `pre-pr-security-cycle` | Optional, maintainer-requested pre-PR screening: build/test, SAST/CodeQL, sanitizer/DAST-style checks, fixes and handoff. |
| `clusterfuzzlite` | Building, testing, or updating the ClusterFuzzLite libFuzzer integration across ASan, UBSan, and MSan. |
| `code-review` | Reviewing pull requests with changed-line evidence, including focused MATLAB MEX checks, without duplicate or speculative findings. |
| `stacked-pr-fast-lane` | Managing related short-window PR stacks and guarded maintainer fast-lane validation. |
| `sanitizer-repro` | Reproducing ASAN/UBSAN findings or security advisories. |
| `json-config-regression` | Editing JSON/profile config parsing or tests. |
| `iis-isapi-qa` | Building, deploying, and validating the Windows IIS ISAPI HTTP and browser assessment surface. |
| `code-coverage-analysis` | Reviewing deterministic LLVM coverage, coverage workflow signal, or local build-configuration timing variance. |
| `maintainer-label-system` | Maintaining label taxonomy, path labeler rules, issue triage, PR status labels and required-check verification. |
| `matlab-bindings-test` | Building and validating the MATLAB MEX gateway, IccJSON conversion, profiles, examples, dependencies, and lifecycle tests. |
| `python-bindings-test` | Building and validating the Python/Cython bindings and package-facing tests. |
| `mcp-server-qa` | Checking MCP/REST behavior, optional native backends, Docker capabilities, and installed release distributions. |
| `regression-container-maintainer` | Using the published maintainer container for smoke tests, PR validation, issue reproduction, sanitizer review, and CI handoff. |
| `regression-workflow-governance` | Adding regression gates or updating tool-test workflows. |
| `vcpkg-export-consumer-debug` | Fixing vcpkg, install/export, uninstall, or packaged consumer CI failures. |
| `version-bump` | Updating iccDEV release version references. |
| `wasm-build-test` | Building and validating the staged WASM Node/npm-style module package. |
| `avx2-clut-diagnostics` | Debugging AVX2 CLUT dispatch, collecting trace evidence, and preparing a performance handoff. |

Prompts remain better for one-off drafting. Skills are better for repeatable
multi-step repository workflows.
