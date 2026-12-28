# iccIisIsapi API Reference

This document covers the externally callable HTTP surface and native IIS ISAPI
exports for `iccIisIsapi.dll`. Setup and deployment instructions are in
[isapi-instructions.md](isapi-instructions.md).

Machine-readable starter spec: \ref iis-isapi.openapi.yaml "iis-isapi.openapi.yaml".

## Scope

Documented here:

- `iccIisIsapi.dll` HTTP endpoints
- capability-style `_tool-work` artifact endpoints
- native IIS ISAPI exports: `GetExtensionVersion`, `HttpExtensionProc`,
  `TerminateExtension`

Not documented here:

- full C++ API surface of `IccProfLib`, `IccLibXML`, or `IccLibJSON`
- every CLI option outside the IIS-wrapped tool flow

## Base Assumptions

- The sample is Windows-only.
- IIS maps `iccIisIsapi.dll` through `IsapiModule`.
- The handler receives every verb and returns controlled 405 responses for
  methods other than the documented `GET` and `POST` operations.
- The site root contains required runtime DLLs and wrapped tool executables.
- The default IIS binding is loopback-only.
- `_tool-work` retains at most 100 jobs for 24 hours and denies its root.

## HTTP API

### `GET /iccIisIsapi.dll`

Default summary response.

- Status: `200 OK`
- Content type: `text/plain; charset=utf-8`
- Body includes the service name, profile spec version, XML payload byte count,
  and greeting text. It does not include library versions or commit hashes.

### `GET /iccIisIsapi.dll?mode=health`

Health probe for smoke tests and monitoring.

- Status: `200 OK`
- Content type: `text/plain; charset=utf-8`
- Body: `ok`

### `GET /iccIisIsapi.dll?format=xml`

Returns a minimal ICC XML payload generated in-process.

- Status: `200 OK`
- Content type: `application/xml; charset=utf-8`

### `GET /iccIisIsapi.dll?format=json|fromjson`

Returns documented structured endpoint or optional JSON round-trip metadata.
Library versions and commit hashes are not included.

### `GET /iccIisIsapi.dll?mode=pawg[&input=icc|xml]`

Opens the PAWG upload form in a browser. The response is `303 See Other` with
`Location: ./endpoints.html?mode=pawg&input=icc` or the corresponding
`input=xml` URL. Omitting `input` selects `icc`; an unsupported input kind
returns HTTP `400`.

Open [the PAWG upload form](http://localhost:18081/iccIisIsapi.dll?mode=pawg),
choose a local file, and submit the form to send the raw POST upload described
below. This navigation presets the PAWG-only form and input kind; GET does
not execute an assessment. `GET ?mode=tools` continues to return HTTP `405`.

### `POST /iccIisIsapi.dll?mode=tools&input=icc|xml[&filename=...]`

Runs the browser tool suite against uploaded ICC or XML data.

Supported request bodies:

- `application/octet-stream` for ICC or ICM uploads
- `application/xml` or `text/xml` for XML uploads

Required request header:

- `X-ICCDEV-Request: 1`

The custom header prevents a cross-site HTML form from launching the tool
pipeline. Requests marked `Sec-Fetch-Site: cross-site` are also rejected.

Query parameters:

| Parameter | Required | Values | Purpose |
|-----------|----------|--------|---------|
| `mode` | yes | `tools` | Select wrapped tool pipeline |
| `input` | yes | `icc`, `xml` | Uploaded data type |
| `filename` | no | sanitized base name | Response metadata; the server forces `.icc` or `.xml` |

Current upload limit: `16 MiB` (`16,777,216` bytes).
Maximum active tool requests: `4`.
Each child command has a `30` second timeout.

Unknown `mode` or `format` values, conflicting selectors, and encoded null
bytes are rejected with HTTP 400 instead of falling through to the summary.

For `input=icc`, the handler writes the upload to a per-request workspace and
runs `iccToXml`, `iccFromXml`, `iccDumpProfile`, `iccPawgReport`,
`iccRoundTrip`, and JSON tools when available.

For `input=xml`, the handler writes the upload as XML and runs `iccFromXml`,
`iccDumpProfile`, `iccPawgReport`, `iccToXml`, `iccRoundTrip`, and JSON tools
when available.

The existing `mode=tools` pipeline treats `iccPawgReport` exit code `1` as a
completed assessment with findings, includes a note, and persists
`icc-pawg-report.txt` for download. The native tool can also return `1` for a
command-line or exception failure; the dedicated PAWG mode below validates the
full JSON report before accepting that exit code as a completed assessment.

The HTTP response is `200 OK` when the request is accepted and processed. Each
wrapped tool reports its own `exit_code`, `ok`, `skipped`, `output`, and artifact
links.

### `POST /iccIisIsapi.dll?mode=pawg&input=icc|xml[&filename=...]`

Runs only the PAWG assessment needed for the selected input. ICC uploads run
`iccPawgReport --json`. XML uploads first run `iccFromXml`, then assess the
converted ICC profile with `iccPawgReport --json`. This mode does not run the
other conversion, dump, or round-trip tools.

The upload uses the same `X-ICCDEV-Request: 1` header, ICC/XML media types,
filename rules, `16 MiB` upload limit, and XML `DOCTYPE` rejection as
`mode=tools`. Both modes share the four-active-job limit. Each child command
has a `30` second timeout; XML input can require two child commands.

Native XML `File`, `Filename`, and `Import` references remain enabled,
including calculator imports and `ApplyDataFiles`. The operator stages those
referenced files on the server before the request, using the relative and
nested names expected by the input and its imports, as in an AFL staged
working-directory layout. The HTTP request still uploads one ICC or XML file;
it does not supply a sidecar or bundle upload format.

For XML files with server-staged dependencies, set the application-pool
environment variable `ICCDEV_IIS_INCLUDE_ROOT` to an absolute, existing
directory on the same volume as the request workspaces. XML conversions in
both `mode=tools` and `mode=pawg` run with that directory as their current
working directory. The
private workspace input and output paths are passed relative to that directory,
while the PAWG assessment and other child commands keep their workspace
working directory. With the variable unset, XML conversion retains the legacy
workspace working directory and supports self-contained XML uploads.

The response preserves `input`, `workspace_url`, and the per-tool `tools`
array, with these PAWG fields:

| Field | Meaning |
|-------|---------|
| `mode` | Always `pawg` |
| `status` | `completed`, `conversion_failed`, `execution_failed`, or `timeout` |
| `elapsed_ms` | Elapsed wall-clock milliseconds for the PAWG request |
| `report` | Complete native PAWG JSON object, or `null` when no valid assessment completed |

`report` preserves the native report metadata, references, summary, and all
32 checklist items: `S1`-`S14`, `C1`-`C14`, and `Q1`-`Q4`. Item verdicts are
`OK`, `WARN`, `FAIL`, `N/A`, `GAP`, and `--`. The full report includes each
item's title, detail, and optional metrics; it is not assembled from a
truncated console preview.

Calculator coverage follows native PAWG C1 validation and findings, plus S10
resource-cost assessment. The report preserves those item details; this
contract does not require an execution sweep of every calculator or a separate
stream of all raw validation messages. The native `profile` field contains
the workspace-relative `./filename` passed to the assessment tool, including
the `./` prefix for filenames beginning with a hyphen.

A completed report is persisted as `icc-pawg-report.json`. For each executed
child, `log_url` links its stdout and `stderr_log_url` links its separately
captured stderr. Full PAWG stdout accepted for the JSON response is limited to
`4 MiB`; oversized stdout is an execution failure, with its raw stdout log
retained for review.

HTTP `200` and `status=completed` require a valid full assessment and native
PAWG exit code `0` or `1`. A report containing `FAIL` findings is a completed
assessment and still returns HTTP `200`. Exit code `1` without a valid full
report is an execution failure.

| HTTP status | Meaning |
|-------------|---------|
| `200` | Full assessment completed, including reports with findings |
| `400` | Invalid request, unsupported input kind, or rejected XML `DOCTYPE` |
| `403` | Missing request marker or cross-site request |
| `405` | Unsupported HTTP method |
| `415` | Media type does not match the selected input kind |
| `422` | XML input could not be converted to an ICC profile; `conversion_failed` |
| `429` | Four analysis jobs are already active |
| `500` | Child execution failure, crash, invalid or incomplete report, or oversized PAWG stdout; `execution_failed` |
| `503` | Required assessment or conversion executable is unavailable |
| `504` | A child command timed out; `timeout` |

Failures after workspace creation retain the PAWG response envelope, tool
results, and captured log links, with `report=null`. Rejections before a
workspace exists can use the existing `{"error":"..."}` response shape.

## Tool-Suite Response Shape

Top-level fields:

| Field | Meaning |
|-------|---------|
| `mode` | Always `tools` |
| `input.kind` | `icc` or `xml` |
| `input.filename` | sanitized workspace filename |
| `input.bytes` | uploaded byte count |
| `input.url` | relative URL for persisted upload |
| `workspace_url` | relative URL for request workspace |
| `tools` | per-tool result array |

Per-tool fields:

| Field | Meaning |
|-------|---------|
| `name` | wrapped tool name |
| `exit_code` | process exit code, or `-1` when skipped or launch failed |
| `ok` | true for an accepted completed result; normally exit `0`, plus PAWG exit `1` when findings were reported |
| `skipped` | true when intentionally skipped |
| `note` | timeout or skip reason |
| `output` | captured output, truncated for browser display when needed |
| `log_url` | relative URL for persisted log |
| `stderr_log_name`, `stderr_log_bytes`, `stderr_log_url` | separately captured stderr metadata for PAWG mode; omitted when stdout and stderr share the existing tools-mode log |
| `artifact_url` | relative URL for generated artifact |
| `artifact_preview` | text preview when available |

## Persisted Artifacts

Per-request workspaces live under `_tool-work/<128-bit-job-id>/`. Each job ID
contains 128 bits generated by the Windows system cryptographic random number
generator. Directory browsing is disabled and the workspace root has no index;
callers receive only their capability URL in their own response.
A workspace can contain:

- uploaded input
- stdout/stderr logs
- generated ICC, XML, or JSON artifacts
- downloadable `icc-pawg-report.txt`
- downloadable `icc-pawg-report.json` for a completed dedicated PAWG request
- `index.html` for browser navigation

Workspaces expire after 24 hours, with a maximum of 100 retained jobs. Static
responses include CSP, clickjacking, MIME-sniffing, referrer, and no-store
headers. The CSP blocks style attributes and permits only same-origin
stylesheets plus exact hashes for the three served inline stylesheet blocks;
it does not enable `unsafe-inline`.

IIS-generated 403 and 404 responses use `error.html` and do not expose physical
paths, handler mappings, authentication methods, or detailed diagnostics.

The loopback deployment uses capability URLs for local QA. Any non-loopback
deployment must add IIS authentication and authorization rather than treating
capability URLs as the sole access-control layer.

XML uploads containing a `DOCTYPE` declaration are rejected before tool
execution.

## Native ISAPI Exports

| Export | Purpose |
|--------|---------|
| `GetExtensionVersion` | Reports extension version and description to IIS |
| `HttpExtensionProc` | Handles each request |
| `TerminateExtension` | Performs extension shutdown |

## Examples

```powershell
curl.exe http://localhost:18081/iccIisIsapi.dll?mode=health
curl.exe http://localhost:18081/iccIisIsapi.dll?format=xml
curl.exe -H "Content-Type: application/octet-stream" `
  -H "X-ICCDEV-Request: 1" `
  --data-binary "@sample.icc" `
  "http://localhost:18081/iccIisIsapi.dll?mode=tools&input=icc&filename=sample.icc"
curl.exe -H "Content-Type: application/octet-stream" `
  -H "X-ICCDEV-Request: 1" `
  --data-binary "@Testing/sRGB_v4_ICC_preference.icc" `
  "http://localhost:18081/iccIisIsapi.dll?mode=pawg&input=icc&filename=sample.icc"
```
