# MCP source, native, and image checks

Use this guide from the repository root. For user installation and transport
setup, see [the MCP README](../README.md). For native compiler prerequisites
and platform builds, see [the build guide](../../docs/build.md).

`iccdev-mcp` is pure Python and supports Python 3.10+. The separate compiled
`iccdev` bindings require a supported CPython 3.11-3.14 build. CLI tools and
the C validation ABI are optional MCP backends; record unavailable capabilities
as skips rather than treating package-only tests as native validation.

## Package-only source check

Create and activate an isolated environment so the `iccdev-mcp` console
command is on `PATH`. Run the package suite from the repository root:

```bash
python3 -m venv /tmp/iccdev-mcp-venv
source /tmp/iccdev-mcp-venv/bin/activate
python -m pip install -e "./iccdev-mcp[dev,rest]"
python -m pytest iccdev-mcp/tests -q -rs
python .github/scripts/iccdev-mcp-package-smoke.py --source-tree
```

The source smoke checks parent and child imports, stdio discovery and tool
calls, and REST health. The package suite also tests optional-backend failure
behavior. Review each skip reason.

## Native backends

Use a matching local iccDEV build with tools, a shared IccProfLib validation
library, and a static IccProfLib library for the Python bindings. For example,
on Linux:

```bash
cmake -S Build/Cmake -B out/mcp-local -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_TOOLS=ON -DENABLE_SHARED_LIBS=ON -DENABLE_STATIC_LIBS=ON
cmake --build out/mcp-local --parallel 8
export ICCDEV_BUILD_DIR="$PWD/out/mcp-local"
export ICCDEV_TOOLS_DIR="$PWD/out/mcp-local/Tools"
export ICCDEV_VALIDATION_LIBRARY="$PWD/out/mcp-local/IccProfLib/libIccProfLib2.so"
export ICCDEV_TESTING_DIR="$PWD/Testing"
python -m pip install "./python[numpy]"
python -m pytest iccdev-mcp/tests -q -rs
python .github/scripts/iccdev-mcp-package-smoke.py --source-tree
```

Check the imported extension and the discovered CLI paths when multiple
builds exist. `ICCDEV_VALIDATION_LIBRARY` is an explicit path and takes
precedence over build-directory discovery. Confirm required capabilities in
`health_check` and run a real operation; tool inventory alone does not show
that a backend works. Use the
[MCP QA skill](../../.github/skills/mcp-server-qa/SKILL.md) for installed wheel
and sdist checks.

## Docker image

The unified image includes the MCP package, CLI tools, bindings, and Testing
profiles. Build and exercise the image from the checkout when Docker-facing
files change:

```bash
docker build --check -f Dockerfile .
docker build -t iccdev:mcp-local -f Dockerfile .
python3 .github/scripts/iccdev-container-smoke.py iccdev:mcp-local
```

The smoke checks MCP stdio and REST requests against discovered capabilities.
The entrypoint accepts `mcp`/`stdio`, `rest`/`api`, `sse`, and
`streamable-http`/`http`. See the [MCP README](../README.md) for runtime
commands and the [container guide](../../docs/regression-container.md) for
image identity and maintainer operations.

## Coverage and defect reproduction

Use [the coverage guide](../../docs/code-coverage.md) for matched Clang
profiles, tool output, and HTML reports. Use
[the test guide](../../docs/testing.md) for direct CLI reproductions and
status interpretation. Preserve the tool's complete output and exit status;
do not suppress diagnostics in a batch loop. A coverage increase establishes
reachability, not that a historical defect remains or was detected.
