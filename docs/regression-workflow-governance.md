# Workflow guidance

The build workflows configure and compile iccDEV. `ci-iccdev-tool-tests.yml`
builds the tools under the selected instrumentation and runs the direct CLI
CTest suite. `ctest -V` preserves each tool's output and exit status in the job
log.

When an issue needs a reproduction, use the unpatched CLI tool with a durable
input and provide a one-line command. Record the exact binary path, build
options, process status, and complete sanitizer report. Do not use a script
summary as proof that the tool passed or failed.

The retired CTest helpers often used custom API code and could mask defects in
the command line paths that issues actually exercised. Keep direct tool output
visible when adding workflow coverage.

Do not add a script, CTest, or other test file without explicit maintainer
direction. Reuse the existing workflow and Testing entry points. New
RunTests.sh checks must call the tool directly on one line with literal
arguments and preserve its raw output and exit status.

CI workflow changes should retain the exact checkout SHA, fail on a nonzero
tool exit, and avoid stale options or targets. The user decides when to open a
pull request; local branches and commits do not imply publication.
