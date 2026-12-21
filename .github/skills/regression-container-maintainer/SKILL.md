---
name: regression-container-maintainer
description: Reproduce iccDEV tool issues in the published container.
---

# Container Tool Reproduction

Read `docs/regression-container.md`. Record the selected image tag, resolved
digest, source revision, and exact durable input. Build the affected native
tool in the selected tree, then invoke its executable directly. Preserve the
full command line, output, sanitizer diagnostics, and process exit status.

For a PR, fetch the selected head and report its SHA. Keep credentials and the
Docker socket out of untrusted containers. For a crash, classify the finding
from stack-frame paths and replay it against the unpatched command line tool
before proposing a source change.
