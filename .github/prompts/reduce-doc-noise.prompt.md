# Reduce documentation noise

For the selected branch, audience, and files, identify the canonical source
for each procedure. Delete stale text and replace duplication with links.
Keep commands, paths, platform syntax, safety controls, and regression gates
that a reader needs. Verify examples against the current code and run the
commands when practical. Keep Windows MATLAB setup in PowerShell with the
`repo\msvc` build root, `setenv`, existing Testing profiles, and packaged PAWG
support files.

Follow [documentation maintenance](../../docs/documentation-maintenance.md)
for Doxygen-safe links, LF/CRLF rules, and the bounded graph-light check.
Require an empty Doxygen warning log; do not commit generated output. Report
the canonical sources, what was reduced, and any behavior-sensitive edits.
