# Durable ICC inputs

This directory holds ICC, XML, JSON, and text inputs from issue investigations.
The `poc-*` profile names retain their issue numbers. Replay an input with the
unpatched iccDEV command line tool and record the exact command, exit status,
and complete sanitizer output in the issue.

For a known valid profile, a direct tool check is:

```bash
Build/Tools/IccDumpProfile/iccDumpProfile -v 1 Testing/sRGB_v4_ICC_preference.icc
```

Build the tools with the required sanitizer flags first. Use the same binary,
input, and arguments when comparing a fuzz report to a CLI reproduction.
