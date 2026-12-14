# Testing and CTest

Choose checks that answer the question for the current revision, inputs and
platform. QA guides, prompts, skills and examples reflect previous work.
Use `git log -p -- <path>` to see what changed. Reuse a prior result when the
relevant code, build options, environment and inputs still match. Expand
coverage when the change crosses those boundaries. Identify skipped checks
and any remaining uncertainty.

## Interpreting results

Read the tool's diagnostic, output and process status together. For example,
`iccDumpProfile -v` can report a warning or specification violation and still
exit 0. Check both the expected verdict and the expected exit code in
`Testing/qa-profile-manifest.tsv`. For a conversion, also check whether
the expected file was written.

An exit number alone cannot establish a crash. On POSIX a program returning
`-1` can appear as 255 in the shell. Check the process report for a signal
and the runner for a timeout. A script may also succeed after skipping an
optional step.

## Related guides

- [CTest tool suites](ctest.md)
- [Code coverage and timing analysis](code-coverage.md)
- [AFL++ smoke fuzzing](afl-fuzzing.md)
- [MATLAB bindings and QA](matlab-bindings.md)
- [Python packaging release](python-packaging-release.md)
- [AVX2 CLUT diagnostics](avx2-clut-diagnostics.md)
