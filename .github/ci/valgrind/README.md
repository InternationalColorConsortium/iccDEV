# Valgrind build and run

Only `build.sh` and `run.sh` are executable entry points here. `build.sh`
configures a separate non-sanitized Debug tree and builds the targets named by
the maintainer. `run.sh` forwards the supplied options, binary, and arguments
to real Valgrind with `exec`; Valgrind's output and exit code are unchanged.

Use absolute paths and literal ICC arguments. The direct Memcheck and Helgrind
commands are in `docs/build.md`.

```bash
.github/ci/valgrind/build.sh /workspace/iccDEV /workspace/valgrind/build iccDumpProfile iccBenchApply
.github/ci/valgrind/run.sh --tool=memcheck --error-exitcode=86 --leak-check=full --show-leak-kinds=all /workspace/valgrind/build/Tools/IccDumpProfile/iccDumpProfile -v 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc
.github/ci/valgrind/run.sh --tool=helgrind --error-exitcode=86 /workspace/valgrind/build/Tools/IccBenchApply/iccBenchApply -pixels 512 -repeats 1 -threads 1,2 1 /workspace/iccDEV/Testing/sRGB_v4_ICC_preference.icc 140
```
