---
name: regression-workflow-governance
description: Review direct iccDEV command line checks in GitHub Actions.
---

# Tool Workflow Governance

For an issue, first reproduce the behavior with a built iccDEV command line
tool and a durable input. Record the exact command, full output, exit status,
and sanitizer stack. Keep the same command visible in the relevant workflow
when hosted validation adds value.

Preserve tool output in workflow logs. Avoid wrappers that reinterpret exit
codes or replace the command line path with custom API code. Do not add a
separate helper for a command that fits directly in a workflow step.

Read `docs/regression-workflow-governance.md` and
`.github/instructions/workflow-governance.instructions.md` for workflow trust
boundaries. Validate changed workflow YAML and build the affected native tool
locally before handoff.
