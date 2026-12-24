---
applyTo: "Testing/**"
---

# Testing instructions

For a defect report, run the unpatched iccDEV command line tool on a durable
input. Give the exact one-line command, exit status, complete output, and
sanitizer stack. Use the CLI's status and raw output as the verdict; script
code and wrapper summaries cannot establish what the tool did.

Do not create another script, CTest, or test file without explicit maintainer
direction. Reuse the existing CI and Testing infrastructure. New RunTests.sh
checks must invoke the real CLI tool with literal arguments on one line; do
not add shell substitutions, pipes, redirections, wrappers, or exit-status
handling that can mask or underreport a defect. Replay `ci-code-coverage`
locally before and after changing fixtures, `CreateAllProfiles.sh`,
`RunTests.sh`, `RunBadTests.sh` or directed CTests. Prefer additions that
increase combined coverage on the same binaries. Focused checks for concrete
specification or interoperability requirements may be retained with no gain
under the guidance in `docs/code-coverage.md`. Report the measured coverage
change and the behavior protected.

Use `Build/Tools/<Tool>/<Tool>` from a local build or put the tool directories
on `PATH` before working inside `Testing`. Check the selected executable path
when several builds exist. Profile generation scripts in `Testing` can prepare
inputs, but replay the final input with the actual tool.

`Testing/BadTests` contains deliberate rejection inputs. Keep them out of
broad positive profile sweeps; use `Testing/RunBadTests.sh` for their explicit
exit and diagnostic expectations. A written output file does not turn a
nonzero tool exit into a successful conversion.

Read `docs/testing.md` for status interpretation. Keep the commands in issue
reports runnable from a clean checkout with only the stated build options and
tracked inputs.
