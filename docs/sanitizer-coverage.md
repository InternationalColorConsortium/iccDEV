# Detector reporting windows

A detector reporting window describes which fault a tool can report on a
particular execution path. It is separate from
[LLVM line and region coverage](code-coverage.md): executing a line does not
prove that a detector checks every operation on that line. See
[build instructions](build.md) for supported configurations and
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/testing.md">CLI status interpretation</a> for application verdicts.

## Choose the question

| Mode | Reporting objective | Important boundary |
| --- | --- | --- |
| ASan | Invalid memory accesses and lifetime errors | Preserve the reported allocation and access site. |
| UBSan | Selected undefined operations, including configured bounds, enum and vptr checks | Available checks and option groups differ between GCC and Clang. |
| MSan | Use of uninitialized values, with optional origin tracking | Instrument the relevant dependency closure and verify runtime resolution. |
| TSan | Data races and supported lifetime diagnostics | An unrelated race or lifetime report does not establish the original bounds fault. |
| Fil-C | Violations of its pointer capability and runtime rules | Capability bounds can differ from C/C++ object bounds. |
| Memcheck | Unaddressable accesses and undefined-value use | Local stack-array bounds differ from tracked heap-allocation bounds. |

An observed compiler stack-canary abort belongs to the compiler's hardening,
not automatically to the sanitizer or Valgrind mode surrounding it.
Arithmetic, conversion and type-confusion coverage need their own measured
inputs; a result from another fault class does not establish that coverage.

## Preserve provenance

For each reported case, retain:

- Issue, exact source revision and any source changes, plus the actual binary
  identity. A source checkout alone does not identify an older executable.
- Compiler version, optimization, enabled detector groups, runtime options,
  external-library versions and relevant codec or feature choices.
- Original durable inputs and companion files, their hashes and provenance.
  Record the converter revision when generated profiles affect reachability.
- Working directory and a literal invocation of the shipped CLI with its real
  arguments. A wrapper summary is not the CLI's verdict.
- Raw diagnostic, stdout/stderr, application status, observed signal and the
  phase reached. Keep host transport status separate where relevant.

A Windows host shell can transform a Linux process status. Verify the
transport used for that invocation; do not generalize one observed PowerShell
normalization to every PowerShell or WSL invocation.

## Attribute the result

Distinguish same-site detection, a different phase or allocation, an ordinary
input rejection, a compiler-canary abort, a build or startup failure, and an
execution that produced no detector report. Earlier rejection does not prove
that the historical offending operation was reached or that a detector caught it.
A written file can be partial or validator-invalid despite a completed write.
Describe truncated output and time-limited runs as incomplete evidence;
missing text is not proof that it contained no warning.

## Keep modes and runtime boundaries explicit

Use separate builds for incompatible modes and for compiler line coverage.
Record the actual flags rather than assuming that a combined sanitizer option
selects identical checks on every compiler or historical CMake revision.
MSan needs an instrumented C++ runtime and the libraries entered by the tested
path; check both instrumentation and dynamic-library resolution. A diagnostic
across an uninstrumented boundary needs attribution before it becomes an
iccDEV finding. Fil-C likewise needs its compatible private headers, runtime
and native dependencies; host libraries are not interchangeable with that ABI.
Run Memcheck against a non-sanitized build. Follow the linked build guide
rather than adding replacement scripts, harnesses or CI to fill a result table.

CodeQL analysis and alert states are separate evidence: retain the analysis
revision, query scope and distinction between fixed and dismissed alerts,
including dismissal reasons. Neither state measures runtime coverage.
Keep historical vulnerable-source results separate from current-source
controls; replaying an already fixed issue does not reopen the historical bug.
