# Reproduce an iccDEV Issue in a Container

Record the image tag and digest, source SHA, affected tool, durable input, and
expected failure. Build the affected tool in the selected source tree. Invoke
the iccDEV executable directly and preserve the exact command, raw output,
sanitizer report, and exit status. Compare with the host reproduction when the
environment matters. Report image and source revisions with the result.

Do not mount credentials or the Docker socket into untrusted code. Use
`docs/regression-container.md` for container setup.
