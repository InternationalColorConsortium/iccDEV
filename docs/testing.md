# Testing and CTest

Choose checks that answer the question for the current revision, inputs and
platform. QA guides, prompts, skills and examples reflect previous work.
Use `git log -p -- <path>` to see what changed. Reuse a prior result when the
relevant code, build options, environment and inputs still match. Expand
coverage when the change crosses those boundaries. Identify skipped checks
and any remaining uncertainty.

## Interpreting results

Read the tool's diagnostic, output and process status together. For example,
the invalid HDR ColorSpace controls exercise three separate outcomes.

- `iccFromXml` and `iccFromJson` return 1 and still save a profile.
- The converter output identifies the violating field.
- Python validation of the saved profile reports `NON_COMPLIANT` for that field.

For the same profiles, `iccDumpProfile -v` reports a specification violation
and exits 0. See `Testing/qa-profile-manifest.tsv` for separate expected
verdicts and exit codes.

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
