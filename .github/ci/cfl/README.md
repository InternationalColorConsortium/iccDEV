# CFL Smoke Fuzzing

This directory contains the local CFL smoke entry point: six command-line
wrappers and eight in-process targets that exercise iccDEV library surfaces.

The six command-line wrappers are local exploratory checks. The eight
in-process targets also run in the official ClusterFuzzLite workflow. Neither
replaces source-level regression tests. Promote findings only after replay
with an existing iccDEV tool and a durable input artifact.

- `dump`: `iccDumpProfile input.icc ALL`
- `toxml`: `iccToXml input.icc output.xml`
- `fromxml`: `iccFromXml input.xml output.icc`
- `tojson`: `iccToJson input.icc output.json`
- `fromjson`: `iccFromJson input.json output.icc`
- `roundtrip`: `iccRoundTrip input.icc 1 0`
- `profileparse`: validates an ICC buffer, forces tag loading, and calls every
  loaded tag's public `Describe()` path
- `cmmapply`: builds a `CIccCmm` directly from a memory-backed profile and
  applies one bounded profile-derived pixel. It always covers both
  interpolation modes using the profile's declared rendering intent; when the
  input contains bytes beyond its declared ICC size, the first three trailing
  bytes independently select direction, intent, and interpolation
- `xmlparse`: parses an XML buffer with network and file includes disabled,
  then drives `CIccProfileXml::ParseXml()` and validation
- `jsonparse`: parses a JSON buffer and drives
  `CIccProfileJson::ParseJson()` and validation
- `connectconfig`: drives the public IccConnect `fromJson()`/`toJson()`
  round-trip paths for top-level and nested configuration objects in reset and
  non-reset modes, including a bounded set of later array elements, without
  launching a tool or opening a configured path
- `pawgreport`: calls the purpose-built `AssessPawgFromMemory()` and
  `PawgCompressionVerdict()` assessment seams
- `profilevisualize`: parses an in-memory ICC profile, enumerates public
  `IccVizModel.hpp` descriptors, and renders every graph or raster descriptor
- `writerserialize`: renders the same descriptors and then serializes them
  through `Mini{PDF,SVG,TIFF}` -- the IFD layout and offset arithmetic, the PDF
  object graph and xref table, and `SVGOut` (#2116)

Run the local smoke with:

```bash
.github/ci/cfl/build.sh --seconds 30
```

## ClusterFuzzLite

The official ClusterFuzzLite integration lives in `.clusterfuzzlite/` and
builds eight in-process targets in three independently budgeted groups:

- `core`: `profileparse`, `cmmapply`, `profilevisualize`, and
  `writerserialize`
- `formats`: `xmlparse`, `jsonparse`, and `connectconfig`
- `assessment`: `pawgreport`

The six CLI-fidelity wrappers remain local smoke targets because coverage from
their child processes is not visible to the parent libFuzzer process.

The dedicated `ci-clusterfuzzlite` workflow runs on manual dispatch and a
nightly schedule. Manual dispatch defaults to one `address`/`core` smoke job;
select `run_mode=full` for the complete matrix. Scheduled runs always use the
full `address`, `undefined`, and `memory` matrix; libFuzzer is the engine for
every matrix entry, not a fourth sanitizer. The nine full-mode group/sanitizer
combinations run at most three at a time to stay within hosted-runner and
artifact API limits. Before those jobs start, a bounded refresh step uses the
GitHub artifact API's exact-name filter to republish the newest valid corpus for
each selected target with one-day retention. This keeps the pinned
ClusterFuzzLite runner from paginating the repository-wide artifact history,
while preserving accumulated corpus inputs. A target with no valid prior
artifact receives an empty TAR so its checked-in seed corpus can establish the
first persistent artifact. ICC, XML, and JSON
targets receive only the matching
tracked seed family from `.github/ci/test-data/`, plus a format-specific
dictionary and options file. `connectconfig` has a schema-shaped seed and a
dedicated configuration dictionary rather than relying on profile-JSON tokens.
Focused seeds preserve current image options and later nested array entries,
and the runner's `max_len` remains the single input-length policy for the
harness.
The address-sanitizer prune job uses `!cancelled()` after configuration so one
real finding does not indefinitely starve corpus maintenance while cancellation
still stops cleanup. An optional manual input builds all targets with the coverage
sanitizer and uploads the ClusterFuzzLite coverage report artifact.
The official GitHub artifact backend emits one identically named corpus per
sanitizer. After pruning, only a separate cleanup job receives `actions: write`;
it preserves the newest same-run corpus for each of the eight exact target
names and deletes only the superseded duplicates from that run.

Local validation uses an OSS-Fuzz checkout. Give the external source directory
a lowercase basename because the helper derives its Docker repository name
from that basename, and Docker rejects uppercase repository names:

```bash
iccdev_source=/path/to/iccdev-clean-source
source_sha="$(git -C "$iccdev_source" rev-parse HEAD)"
source_digest="$("$iccdev_source/.github/scripts/iccdev-cfl-source-digest.sh" "$iccdev_source")"
python3 infra/helper.py build_image --external --pull "$iccdev_source"
python3 infra/helper.py build_fuzzers --external --clean \
  -e "ICCDEV_CFL_SOURCE_SHA=$source_sha" \
  -e "ICCDEV_CFL_SOURCE_DIGEST=$source_digest" \
  --engine libfuzzer --sanitizer address "$iccdev_source"
python3 infra/helper.py check_build --external \
  --engine libfuzzer --sanitizer address "$iccdev_source"
python3 infra/helper.py run_fuzzer --external \
  --engine libfuzzer --sanitizer address \
  "$iccdev_source" icc_profilevisualize_fuzzer -- -max_total_time=30
```

Repeat the last three commands with every emitted target and with `undefined`
and `memory`. The memory adapter builds the repository-pinned MSan libc++ and
libc++abi. The `formats` group additionally builds pinned, instrumented
libxml2; the adapter rejects `icc_xmlparse_fuzzer` if `ldd` resolves a system
copy. Every MSan target is rejected if it resolves libstdc++ or cannot resolve
the bundled libc++ runtime, and the exact #2687 input is replayed before the
targets are accepted. This prevents uninstrumented standard-library or XML
dependency writes from leaving poisoned shadow state and being misattributed
to iccDEV.
Manual workflow dispatch accepts a whole-number `fuzz_minutes` input from 2
through 45 as the budget for each selected target group and sanitizer pair.
The smoke mode therefore consumes one two-minute `address`/`core` fuzz budget
by default and skips pruning and coverage. The runner divides a full-mode group
budget across only the sequential targets in that group, so adding a format
target does not dilute core-profile fuzzing. Scheduled full runs use 2 minutes
per group. Corpus pruning has a 2-minute minimum per sequential target, for a
16-minute total budget across all eight targets.

All CFL modes require a matching Clang C/C++ pair at major version 21 or 22.
The local builder prefers 22, falls back to 21, and rejects older or mismatched
compilers. The pinned ClusterFuzzLite builder currently supplies Clang 22.
The builder, `base_os_version` in `.clusterfuzzlite/project.yaml`, and both
ClusterFuzzLite action images use the OSS-Fuzz Ubuntu 24.04 line; keep them
together because fuzzers built against glibc 2.39 do not start on 20.04.
Non-MSan `icc_xmlparse_fuzzer` builds load the system `libxml2.so.2`, which the
24.04 ClusterFuzzLite action images provide but plain `base-runner:ubuntu-24-04`
does not, so the helper's `check_build` and `run_fuzzer` reject that target.

The local builder runs unpatched by default. Use `--patches` to apply
`.github/ci/fuzz-patches/cfl` before configuring iccDEV; the official
`ci-clusterfuzzlite` workflow defaults to patched mode:

```bash
.github/ci/cfl/build.sh --patches --seconds 30
```

The default patch directory is `.github/ci/fuzz-patches/cfl`. The six command-
line harnesses are CLI-fidelity wrappers: each libFuzzer input is written to a
temporary file and replayed through the matching sanitized iccDEV tool.

`profilevisualize` and `writerserialize` are in-process. They compile the engine
sources as separate translation units and consume only public headers; do not
include a CLI implementation file or call `processLuts()` from either.
`writerserialize` links `Mini{PDF,SVG,TIFF}.cpp` in addition, because the
serialization entries it drives are not reachable from `IccVizModel` alone.

Build and run all in-process harnesses with:

```bash
.github/ci/cfl/build.sh \
  --targets profileparse,cmmapply,profilevisualize,writerserialize,xmlparse,jsonparse,connectconfig,pawgreport \
  --seconds 30
```

The official adapter reads `.clusterfuzzlite/target-group`; set it to `core`,
`formats`, `assessment`, or `all`. `ICCDEV_CFL_TARGET_GROUP` provides the same
override for direct local adapter invocations. The GitHub workflow forwards its
matrix selection as `CFL_EXTRA_ICCDEV_CFL_TARGET_GROUP`, because the official
ClusterFuzzLite action builds a fresh clone of `GITHUB_SHA` and therefore does
not see files rewritten in the Actions checkout before the container step.

The official ClusterFuzzLite adapter applies the temporary source-only patch
stack in `.github/ci/fuzz-patches/cfl` by default. Each open libFuzzer MSan
issue has an individual patch, including a duplicate atomic patch for the
shared #2699/#2703 root cause. Every patch is attempted independently: stale
or drifted patches warn and are skipped while later patches and the build
continue. This lets a normal source fix land without stopping unrelated fuzz
lanes. A manual
`ci-clusterfuzzlite` dispatch can select `unpatched` to reconfirm the original
signals. Local OSS-Fuzz builds can do the same by changing
`.clusterfuzzlite/known-bug-patch-mode` to `unpatched`, or by exporting
`ICCDEV_CFL_KNOWN_BUG_PATCH_MODE=unpatched` when invoking the adapter directly.
Remove only the corresponding issue patch after its source fix lands on
`master`. The strict patch dry-run remains a local maintenance gate, while the
default workflow path is deliberately non-blocking. See
`.github/ci/fuzz-patches/cfl/README.md` for the issue inventory and retirement
rules.

Every successful adapter build writes its requested source SHA, verified
source-content digest, target group, and patch mode to
`build-out/iccdev-cfl-build-provenance.txt`. The workflow computes the digest
from the Actions checkout and forwards it with the SHA through `CFL_EXTRA_*`.
The adapter recomputes the digest from the snapshot supplied by the official
builder and rejects a mismatch before compiling. This catches the builder's
fallback to its current clone when a queued run's commit becomes unreachable
after branch history is rewritten. The workflow verifies the complete record
before fuzzing, pruning, or coverage and reports any fallback binaries by name.

Successful MSan builds print the resolved libc++, libc++abi, and, for the XML
target, libxml2 paths before reporting the result of each pinned #2687 replay.
The XML harness installs process-local libxml error callbacks so routine
malformed-input diagnostics do not bury sanitizer output; sanitizer reports and
iccDEV validation behavior remain unchanged.

A CLUT-bearing seed has to survive into the corpus for either visualization
target to render a raster, and two independent gates used to remove the only
such seed (#2120):
`max_seed_bytes` deleted it from the corpus, and libFuzzer's `max_len`
truncated whatever survived. Both defaults are now above it, and pruning a seed
committed under `.github/ci/test-data` is a hard error rather than a silent
`rm`, so a future oversized regression seed forces a decision about the cap
instead of quietly costing coverage.

The shared `icc_profile_fuzzer.options` and `icc_text_fuzzer.options` templates
are copied to target-specific names in the build output. They are not read by
`build.sh` -- libFuzzer binaries do not consume them; they are the
ClusterFuzz/OSS-Fuzz runner convention. `build.sh`
passes `-max_len`, `-timeout`, `-rss_limit_mb` and `-use_value_profile`
explicitly, so changing a value means changing it in both places.

Do not commit generated `.github/ci/cfl/bin`, `.cfl-smoke`, build trees, crash artifacts,
coverage output, or profiler data.

## Expansion Order

Improve an existing target before adding another target that reaches the same
library surface. The next additions, in priority order, are:

1. A separately attributable multi-profile CMM chain target covering hints,
   NamedColor transforms, search weights, and boundary pixels.
2. Separate XML and JSON serialization/round-trip targets so parser and writer
   failures remain distinguishable.
3. An in-process V5 display-observer conversion target using a fixed observer
   profile and a fuzzed display profile.
4. TIFF apply-row and TIFF/PNG/JPEG carrier targets only after every external
   dependency has an instrumented MSan boundary.

Do not port local research harnesses wholesale. Every official target needs a
public in-process seam, a useful structured seed, sanitizer-compatible runtime
dependencies, and a distinct attribution boundary.
