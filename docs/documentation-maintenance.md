# Documentation Maintenance

Keep a single source for each procedure and link to it from prompts, skills
and agent files. Check `git log -p -- <path>` for the original rationale and
verify examples against the current code or workflow. Distinguish suggested
QA steps from enforced checks. When experience changes a recommendation,
update its source and direct references. Keep historical results tied to the
revision and environment that produced them.

## Canonical Sources

| Topic | Canonical source |
|-------|------------------|
| User install and packaging | `docs/install.md` |
| Hands-on use of prebuilt tools, Python, MATLAB, WebAssembly, and MCP | `docs/using-iccdev.md` |
| MCP server source, capability, and package QA | `iccdev-mcp/docs/build-and-test.md` and `.github/skills/mcp-server-qa/SKILL.md` |
| User build instructions | `docs/build.md` |
| Apple mobile static cores and smoke app | `docs/build.md`, `.github/instructions/build-system.instructions.md`, and `.github/skills/maintainer-ci-ctest/SKILL.md` |
| Manual iOS example apps | `docs/build.md`, `examples/ios-*/README.md`, and app-specific skills or prompts |
| MATLAB bindings and Windows PowerShell setup | `docs/matlab-bindings.md` |
| MATLAB MEX code review | `.github/instructions/matlab-code-review.instructions.md` and `.github/skills/code-review/SKILL.md` |
| MATLAB IccJSON conversion, PAWG Q1 runtime, native contract, and release support files | `docs/matlab-bindings.md`, `docs/iccjson.md`, and `.github/skills/matlab-bindings-test/SKILL.md` |
| CTest tool suites and add-test process | `docs/ctest.md` |
| CLI tools and shared option tables | `docs/tools-cli-reference.md` |
| Apply tool and TIFF pipeline diagrams | `docs/iccapply/README.md`, `docs/iccapply/tiff-processing-pipeline.dox`, `docs/iccapply/diagrams/*.dot`, and `docs/tiff/` |
| JSON workflow | `docs/iccjson.md` |
| JSON tag examples | `docs/iccjson-tag-types.md` |
| IccXML library, API, and command-line entry points | `docs/iccxml.md` |
| IccConnect library and `CIccConnectCmm` factory | `docs/icc-connect.md` |
| IccConnect JSON config schema | `docs/icc-connect-config.schema.json` |
| Threaded CMM apply (`CIccThreadedCmm`) | `docs/icc-cmm-threading.md` |
| Bisect workflow | `docs/bisect.md` |
| Pre-PR security cycle | `docs/pre-pr-security-cycle.md` and `.github/skills/pre-pr-security-cycle/SKILL.md` |
| Maintainer local Git and linear-history defaults | `docs/linear-stack-workflow.md` |
| Maintainer regression container operations | `docs/regression-container.md`, `.github/skills/regression-container-maintainer/SKILL.md`, and `.github/prompts/regression-container-maintainer.prompt.md` |
| Regression workflow updates | `docs/regression-workflow-governance.md` |
| Maintainer label system | `docs/label-system.md`, `.github/labels.yml`, `.github/labeler.yml`, and `.github/skills/maintainer-label-system/SKILL.md` |
| CodeQL queries | `.github/codeql-queries/README.md` |
| Security issue format | `.github/prompts/SECURITY_ISSUE_FORMAT.md` |
| Agent routing | `.github/copilot-instructions.md` |
| Agent instructions | `AGENTS.md` (canonical); root `CLAUDE.md` and `GEMINI.md` mirror it |
| Build and sanitizer policy | `.github/instructions/build-system.instructions.md` |
| Source coverage and configuration timing | `docs/code-coverage.md` and `.github/skills/code-coverage-analysis/SKILL.md` |
| Test and regression policy | `.github/instructions/testing.instructions.md` |
| Workflow hardening | `.github/instructions/workflow-governance.instructions.md` |
| vcpkg port policy | `.github/instructions/vcpkg-port.instructions.md` |
| Agent skills | `.github/skills/README.md` |
| Maintainer CI and CTest workflow | `.github/skills/maintainer-ci-ctest/SKILL.md` and `.github/prompts/maintainer-ci-ctest.prompt.md` |
| Maintainer label workflow | `.github/skills/maintainer-label-system/SKILL.md` and `.github/prompts/maintainer-label-triage.prompt.md` |
| IIS sample setup | `Tools/Winnt/IccIisIsapi/isapi-instructions.md` |
| IIS API reference | `Tools/Winnt/IccIisIsapi/api.md` |

## Editing Checklist

- Keep quickstart docs short and link to the canonical source for detail.
- Verify command names against CMake targets or existing scripts.
- Keep exact paths reproducible from the repository root.
- Keep Windows MATLAB commands in PowerShell, use `repo\msvc` as the documented
  build root, use MATLAB `setenv` for MATLAB environment changes, and label
  shell `export` examples as Unix-only.
- Runnable MATLAB smoke examples must use existing `Testing/...` profiles
  rather than placeholder filenames.
- Route workflow, CTest, CPack, sanitizer, release packaging, and security
  automation changes through iccDEV maintainers.
- Prefer tables for indexes and terse prose for workflows.
- Remove duplicate explanations after preserving any unique details.
- Keep prompts operational; move long reference material into a named reference
  file when it is reused by templates or prompts.
- Keep Doxygen-friendly Markdown links within the documented INPUT tree. Use
  relative Markdown links for generated Markdown pages and `\ref` for generated
  source files. When a reference points
  outside the generated package (for example the repo-root `python/README.md`),
  use an explicit absolute source link such as
  `<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/python/README.md">python/README.md</a>`.
- Keep the Doxygen package focused on libraries, tools, examples, and
  maintainer guidance. CTest implementation, fixtures, QA script sources, and
  `docs/ctest.md` stay outside the generated package. Link to the source CTest
  guide with an absolute GitHub HTML anchor rather than adding it back as a generated page.
- Time is valuable: validate documentation with Doxygen parsing and warnings
  first, without rendering call/caller/include graphs. The release package
  retains graphs; a prose or input-scope change does not require regenerating
  them locally. From the repository root on a Unix/WSL shell, run:

  ```bash
  {
    cat .github/ci/doxygen/Doxyfile
    printf '\nCLASS_GRAPH = NO\nCOLLABORATION_GRAPH = NO\nGROUP_GRAPHS = NO\n'
    printf 'INCLUDE_GRAPH = NO\nINCLUDED_BY_GRAPH = NO\nCALL_GRAPH = NO\n'
    printf 'CALLER_GRAPH = NO\nGRAPHICAL_HIERARCHY = NO\nDIRECTORY_GRAPH = NO\n'
  } | doxygen -
  test ! -s docs/generated/doxygen-warnings.log
  python3 .github/scripts/doxygen-accessibility.py docs/generated/html
  python3 .github/scripts/doxygen-accessibility.py --check docs/generated/html
  python3 .github/scripts/check-doxygen-html.py docs/generated/html
  ```

  Bound the command with an external timeout when a wall-clock budget applies.
  For the full release manual, generate with `doxygen .github/ci/doxygen/Doxyfile`
  and run the same warning, accessibility and link checks. The first Python
  command writes static HTML titles for SVG frames and alternative text for
  images in Doxygen figures. The second verifies the saved HTML without
  changing it. Give each authored diagram or informative image a descriptive
  caption. For generated API graphs, the publisher uses the graph's subject
  and purpose. The publisher also makes collapsible graph sections and SVG
  zoom, pan and reset controls keyboard-operable. Linked graph nodes take
  their names from their visible labels. For a browser check, open the HTML
  from disk, use Tab to reach a collapsed graph, press Space to expand it,
  activate a zoom control, then Tab out and Shift+Tab back. The pass runs
  entirely offline.
  Keep `HAVE_DOT=YES` so the small, checked-in `\dotfile` diagrams are still
  validated. On WSL, use native Linux scratch without previous generated
  output; scanning an NTFS tree containing old HTML can dominate runtime.
- Do not add generated artifacts, logs, crash files, or local environment paths.
- New or relocated ICC-owned C/C++ sources and headers must retain the complete
  BSD-3-Clause notice derived from `LICENSE.md`. Run
  `.github/scripts/check-license-notices.py` before handoff; do not use
  abbreviated or placeholder notice text, and preserve third-party and
  generated-file attribution.
- Follow `.gitattributes`: use LF for documentation, prompts, skills, MATLAB,
  CMake, YAML/JSON, Dockerfiles, and Unix scripts; preserve CRLF for
  Windows-native PowerShell, batch, and command scripts.
- When editing `AGENTS.md`, keep the root `CLAUDE.md` and `GEMINI.md` mirrors in
  sync; they should only route back to `AGENTS.md`, never duplicate its rules.

## Copilot Instruction and Review Model

GitHub supports three complementary repository instruction surfaces:

- `.github/copilot-instructions.md` for concise repository-wide rules.
- `.github/instructions/**/*.instructions.md` for path-specific rules.
- the nearest `AGENTS.md` for agent context; the root `CLAUDE.md` and
  `GEMINI.md` remain thin compatibility mirrors in this repository.

Copilot code review reads these instructions and relevant `.github/skills` from
the pull request head branch, so instruction changes can be reviewed in the
same PR. Keep review guidance actionable and scoped to the owning surface.
Copilot submits advisory `Comment` reviews rather than approvals or requests
for changes, so it does not replace required human review or branch protection.
Use `matlab-code-review.instructions.md` for concise MATLAB MEX review checks;
keep implementation rules in `matlab-mex.instructions.md` and broader review
process in `.github/skills/code-review/SKILL.md`.

References:

- <https://docs.github.com/en/copilot/how-tos/copilot-on-github/customize-copilot/add-custom-instructions/add-repository-instructions>
- <https://docs.github.com/en/copilot/how-tos/use-copilot-agents/request-a-code-review/use-code-review>
- <https://docs.github.com/en/copilot/tutorials/customize-code-review>

## Validation

Before handing off documentation changes, run:

```bash
git diff --check
```

Also check local Markdown links, ASCII-only output, and `.gitattributes`
line-ending compliance for changed or new files. If a file is deleted, search
for stale references to that path.
