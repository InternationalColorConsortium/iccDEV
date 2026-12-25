# MATLAB Bindings Validation

Build and validate the MATLAB MEX gateway and the native iccDEV tools it calls.

1. Read `docs/matlab-bindings.md` and
   `.github/instructions/matlab-mex.instructions.md`.
2. Record the branch, compiler, MATLAB release, build configuration, and exact
   input before changing anything.
3. Build the affected native library, MEX gateway, and command line tools with
   CMake. On Windows, use PowerShell and stage required runtime DLLs with
   `Build/Cmake/StageWindowsRuntime.cmake`.
4. Run the affected iccDEV tool directly on a durable input. Keep its command,
   full output, sanitizer diagnostics, and process exit status visible.
5. Run the relevant MATLAB example or QA function directly. Use MATLAB
   `setenv` for its process environment and close native handles before
   `clear mex`.
6. Compare the MATLAB result with the native tool result where both cover the
   same behavior. Do not infer native behavior from a MATLAB model alone.

For destination BPC, follow the native command in
`docs/matlab-bindings.md` under "Destination black point compensation".
Run `test_destination_bpc()` with the rebuilt MEX. The default RGB
round trip in `color_transform.m` leaves BPC disabled.

For a profile read on Unix, use the built executable directly:

```bash
Build/Tools/IccDumpProfile/iccDumpProfile -v 1 Testing/sRGB_v4_ICC_preference.icc
```

See `docs/testing.md` for direct command line reproductions. Report exact
commands, inputs, outputs, exit status, and any missing platform prerequisites.
