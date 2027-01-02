# Testing

Use the built iccDEV command line tools directly. Preserve the exact command,
input, process exit status, stdout, stderr, and sanitizer report when filing a
defect. Judge success or failure from that tool output and status. Do not use
script code or a wrapper summary as the verdict.

Do not create another script, CTest, or other test file without explicit
maintainer direction. The existing CI and Testing infrastructure supplies the
entry points. Add only direct, one-line CLI calls to RunTests.sh when directed,
and keep the tool's output and exit status visible without shell logic that
could mask, obscure, or underreport a defect. For fixture changes, Testing
script updates and directed CTests, [measure the coverage change](code-coverage.md)
on the same binaries. Prefer additions with a net gain. Maintainers may retain
focused checks for concrete specification or interoperability requirements
with no coverage gain, as described in the coverage guide. Report the measured
gain and the specific behavior protected.

The removed CTest helpers often exercised custom API code instead of the
iccDEV command line path used by issue reproducers. That difference masked or
obscured real tool defects during quality assurance. Reproduce on the unpatched
tool first and keep its output visible.

From the repository root after a local build:

```bash
Build/Tools/IccDumpProfile/iccDumpProfile -v 1 Testing/sRGB_v4_ICC_preference.icc
Build/Tools/IccToXml/iccToXml Testing/sRGB_v4_ICC_preference.icc /tmp/srgb.xml
Build/Tools/IccFromXml/iccFromXml /tmp/srgb.xml /tmp/srgb-roundtrip.icc
```

`iccDumpProfile -v` exits 0 for a valid profile or warnings alone, 1 for
noncompliance and `-1` for a critical validation error in text mode.
Read the verdict and exit status together. When a conversion writes a file, inspect that
file and record whether it was produced. A shell status of 255 can be a normal
program return. Use the sanitizer and process report to identify a signal.

For compiler and detector comparisons, use the
[sanitizer and Fil-C reporting-window reference](sanitizer-coverage.md).

For a forward-only LUT input profile, `iccRoundTrip` reports the missing
reverse direction and exits 1. For vendor tags, compare the extracted
tag signatures and bytes across XML and JSON conversions. A shared
`mluc` string can be stored at different offsets after serialization.
Compare each language, country and text field. A zero two-byte country
in `dscm` is encoded as `"\u0000\u0000"` in JSON, distinct from two spaces.

`Testing/CreateAllProfiles.sh` remains a profile generation aid. It does not
replace an exact command line reproduction.
