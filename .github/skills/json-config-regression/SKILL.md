---
name: json-config-regression
description: >
  Validate iccDEV JSON/profile config parser changes with fail-closed
  direct CLI exercises.
allowed-tools:
  - bash
  - read
  - grep
  - glob
  - shell(git:*)
---

# JSON and Config Regression

Use this skill when editing `IccJSON/`, JSON serialization, or `-cfg` handling
for `iccApplyNamedCmm`, `iccApplyProfiles`, or `iccApplySearch`.

## Fail-Closed Rules

- Reject short fixed-size arrays instead of truncating.
- Reject non-numeric values for required numeric fields.
- Reject malformed struct members and propagate failed nested `ParseJson()`
  or `fromJson()` calls.
- Propagate a member's `ToJson()` failure through enclosing structs, arrays
  and profiles. Only `{"type": null}` represents an empty array slot.
  Reject a missing type or a null type with additional fields.
- Reset stale state before parse and honor reset/fromJson flags.
- Keep raw-input size bounds finite, and keep the profile reader and the `-cfg`
  reader on the same bound. When changing one, check it against what `iccToJson`
  itself emits at its documented `-indent` settings, not against an estimate.

## Validation

Reuse the existing inputs and direct CLI commands. Do not add a script,
CTest, or other test file without explicit maintainer direction; do not wrap
a CLI failure in shell code that can hide its output or exit status.

From the repository root, inspect the unsigned 16.16 array and measurement
flare from each fixture. Both `meas` dumps should show `0x0000028F` (#3218).

```bash
Build/Tools/IccFromJson/iccFromJson Testing/Format/metadata-numeric-coverage.json /tmp/metadata-numeric-json.icc
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/metadata-numeric-json.icc ufix
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/metadata-numeric-json.icc meas
Build/Tools/IccFromXml/iccFromXml Testing/Format/metadata-numeric-coverage.xml /tmp/metadata-numeric-xml.icc
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/metadata-numeric-xml.icc ufix
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/metadata-numeric-xml.icc meas
```

Run the tracked configurations from the repository root to print the IT8
result or write and inspect `output.tif`.

```bash
Build/Tools/IccApplyNamedCmm/iccApplyNamedCmm -cfg .github/ci/test-data/connect-it8-inline-coverage.json
Build/Tools/IccApplyProfiles/iccApplyProfiles -cfg .github/ci/test-data/connect-threaded-tiff-coverage.json
Build/Tools/IccTiffDump/iccTiffDump output.tif
```

The sRGB D65 matrix fixture declares the CIE 1931 two-degree observer in
`svcn` and an `enUS` profile description in `desc`. Inspect both tags after XML import.

```bash
Build/Tools/IccFromXml/iccFromXml Testing/Display/sRGB_D65_MAT.xml /tmp/srgb-d65-observer.icc
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/srgb-d65-observer.icc svcn
Build/Tools/IccDumpProfile/iccDumpProfile /tmp/srgb-d65-observer.icc desc
```

## Review Checklist

- Verify exact CLI command names and config keys.
- Replay malformed inputs with the affected CLI and record its raw output and exit status.
- For nested export failures, check that `iccToJson` with and without `-sort`
  and `iccToXml` leave the destination untouched. Compare the rebuilt ICC
  bytes for a valid control such as `Testing/Named/SparseMatrixNamedColor.xml`.
- Inspect valid profile and configuration results through the CLI without a script verdict.
- Keep test output reproducible from the repository root.

## References

- `../../copilot-instructions.md`
- `../../prompts/bisect-regression.prompt.md`
- `../../../docs/iccjson.md`
- `../../../docs/iccjson-tag-types.md`
