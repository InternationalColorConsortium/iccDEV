# Testing

Use the built iccDEV command line tools directly. Preserve the exact command,
input, process exit status, stdout, stderr, and sanitizer report when filing a
defect. Judge success or failure from that tool output and status. Do not use
script code or a wrapper summary as the verdict.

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

`iccDumpProfile -v` can report a profile violation and exit zero. Read the
verdict and exit status together. When a conversion writes a file, inspect that
file and record whether it was produced. A shell status of 255 can be a normal
program return; use the sanitizer and process report to identify a signal.

`Testing/CreateAllProfiles.sh` remains a profile generation aid. It does not
replace an exact command line reproduction.
