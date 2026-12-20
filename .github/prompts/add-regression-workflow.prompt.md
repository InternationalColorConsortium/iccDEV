# Add Direct Tool Validation to a Workflow

Record the issue, durable input, exact iccDEV command line, expected tool
output, and exit status. Reproduce locally against an unpatched build first.

If hosted validation adds value, put the same command directly in the relevant
workflow with raw stdout, stderr, and process status visible. Judge success or
failure from the tool itself, without script code that reinterprets its result.
Keep the workflow trust boundary described in
`.github/instructions/workflow-governance.instructions.md`.

Report the local command and result, changed workflow, and any platform limit.
