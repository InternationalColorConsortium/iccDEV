# Debug MATLAB Bindings

Read `docs/matlab-bindings.md` and
`.github/instructions/matlab-mex.instructions.md`. Record the MATLAB release,
compiler, platform, branch, build configuration, input profile, and full error.

Build the affected library, MEX gateway, and native iccDEV tool. On Windows,
use PowerShell and stage runtime DLLs. Run the native command line tool on the
same durable profile, with its raw output and exit status visible. Then run the
relevant MATLAB function or example and compare results. Preserve sanitizer
diagnostics and distinguish a native tool failure from a MATLAB gateway error.

For issue #3257, compare the three CMYK rows from the destination BPC
command in `docs/matlab-bindings.md` with `test_destination_bpc()`. Check
that both profiles use relative intent with BPC and tetrahedral interpolation.

For Unix profile inspection:

```bash
Build/Tools/IccDumpProfile/iccDumpProfile -v 1 Testing/sRGB_v4_ICC_preference.icc
```
