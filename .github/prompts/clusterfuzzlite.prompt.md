# ClusterFuzzLite Maintainer Prompt

Use `.github/skills/clusterfuzzlite/SKILL.md` and
`.github/ci/cfl/README.md` to build, test, or update the official iccDEV
ClusterFuzzLite lane.

Keep libFuzzer as the engine and validate distinct `address`, `undefined`, and
`memory` builds. Preserve the `core`, `formats`, and `assessment` in-process
target groups, matching tracked seed families, target dictionaries,
immutable action and image pins, manual plus nightly scheduled triggers,
matching Clang 21 or 22 compilers, and repository workflow-governance rules.
Keep CMM control bytes beyond the declared ICC payload so mutations do not
corrupt the profile-size header. Keep a schema-shaped IccConnect seed, a
dedicated config dictionary, and top-level plus nested configuration round
trips in reset and non-reset modes. Compare stable serialization, traverse a
bounded set of later nested array elements, and keep config input length owned
by the runner rather than a duplicate harness guard. Require the complete
canonical BSD-3-Clause notice derived from
`LICENSE.md` in every ICC-owned C/C++ harness source; verify it with
`.github/scripts/check-license-notices.py`.
Preserve the validated manual duration input from 2 through 45 whole minutes,
pass it as a separate budget for each target group, and retain a 2-minute
per-group budget for scheduled runs. Default manual dispatch to one
`address`/`core` smoke job; require full mode before pruning or coverage. Keep
pruning runnable after a full-matrix fuzz finding and retain the optional
manual coverage-report artifact.
For the memory build, require the pinned instrumented libc++/libc++abi and the
pinned instrumented libxml2 for the XML target. Prove every fuzzer resolves the
expected runtime rather than libstdc++, prove the XML target resolves bundled
libxml2, and replay the pinned #2687 artifact before accepting the build.
Keep temporary open-issue MSan fixes as independent patches. The default fuzz
path must attempt each patch, warn on drift or prior integration, and continue
to later patches and the build. Use strict application only for maintaining the
patch stack, and retire patches one issue at a time after normal fixes land.
Require the builder snapshot's deterministic content digest to match the
Actions checkout before accepting source SHA, target-group, or patch evidence.

Strengthen existing targets before expanding the matrix. Prioritize a
multi-profile CMM chain target, separate XML/JSON serializer targets, and V5
display-observer conversion. Defer image/carrier targets until their external
libraries have instrumented MSan boundaries.

Before handoff, run the relevant iccDEV tool directly, workflow linters, preflight safety
checks, and the OSS-Fuzz `build_fuzzers`, `check_build`, and bounded
`run_fuzzer` commands for every target under every sanitizer. Report exact
commands, results, skips, image digest, resolved MSan runtime, #2687 replay,
branch, and commit.
