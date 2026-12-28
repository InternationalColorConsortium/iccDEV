#!/usr/bin/env bash
###############################################################################
# Build/Cmake/wasm-package/stage.sh
#
# Stage Emscripten WASM build outputs into an npm-shaped bundle.
#
# Inputs:
#   $1 = build directory containing built WASM tools (e.g. build-wasm)
#   $2 = output staging directory (e.g. wasm-stage)
#   $3 = (optional) version string for package.json (default: 0.0.0-dev)
#   --validate <stage-dir> checks an existing staged or unpacked npm package.
#
# Output layout (mirrors npm package "iccdev"):
#   <stage>/
#     index.js
#     test_all.js
#     test.icc                (if present alongside this script)
#     README.md
#     LICENSE
#     package.json
#     IccDumpProfile/iccDumpProfile.{js,wasm}
#     IccToXml/iccToXml.{js,wasm}
#     ... (17 tool dirs)
#     IccProfLib/*.a
#     IccXML/*.a
#     IccJSON/*.a
#     Testing/                (full upstream Testing tree)
###############################################################################
set -euo pipefail

VALIDATE_ONLY=false
if [[ "${1:-}" == --validate ]]; then
    VALIDATE_ONLY=true
    STAGE_DIR="${2:?usage: stage.sh --validate <stage-dir>}"
else
    BUILD_DIR="${1:?usage: stage.sh <build-dir> <stage-dir> [version]}"
    STAGE_DIR="${2:?usage: stage.sh <build-dir> <stage-dir> [version]}"
    VERSION="${3:-0.0.0-dev}"
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"

# 17 tools: dir name -> built js basename (camelCase)
TOOLS=(
    "IccDumpProfile:iccDumpProfile"
    "IccPawgReport:iccPawgReport"
    "IccToXml:iccToXml"
    "IccFromXml:iccFromXml"
    "IccToJson:iccToJson"
    "IccFromJson:iccFromJson"
    "IccRoundTrip:iccRoundTrip"
    "IccFromCube:iccFromCube"
    "IccApplyNamedCmm:iccApplyNamedCmm"
    "IccApplyProfiles:iccApplyProfiles"
    "IccApplySearch:iccApplySearch"
    "IccApplyToLink:iccApplyToLink"
    "IccTiffDump:iccTiffDump"
    "IccJpegDump:iccJpegDump"
    "IccPngDump:iccPngDump"
    "IccSpecSepToTiff:iccSpecSepToTiff"
    "IccV5DspObsToV4Dsp:iccV5DspObsToV4Dsp"
)

# Validate package structure without loading a module or
# instantiating WebAssembly. Also used on the downloaded/published npm payload.
validate_stage() {
    node - "$STAGE_DIR" "${TOOLS[@]}" <<'JS'
const { execFileSync } = require('child_process');
const fs = require('fs');
const path = require('path');
const root = path.resolve(process.argv[2]);
const tools = process.argv.slice(3).map(entry => entry.split(':'));
function required(relative) {
  const file = path.join(root, relative);
  const stat = fs.statSync(file);
  if (!stat.isFile() || stat.size === 0) throw new Error(`Empty package file: ${relative}`);
  return file;
}
for (const relative of ['package.json', 'index.js', 'README.md', 'LICENSE']) {
  required(relative);
}
const pkg = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8'));
if (pkg.main !== 'index.js') throw new Error('Package main must be index.js');
const entry = fs.readFileSync(path.join(root, 'index.js'), 'utf8');
const imports = [...entry.matchAll(/\b(Icc\w+):\s*require\(['"]\.\/([^'"]+)['"]\)/g)];
const expected = new Map(tools.map(([dir, base]) => [dir, `${dir}/${base}.js`]));
if (imports.length !== tools.length || new Set(imports.map(match => match[1])).size !== tools.length ||
    imports.some(match => expected.get(match[1]) !== match[2])) {
  throw new Error('Package entry point does not reference every expected tool module');
}
for (const [dir, base] of tools) {
  const loader = `${dir}/${base}.js`;
  required(loader);
  const wasm = required(`${dir}/${base}.wasm`);
  const header = Buffer.alloc(8);
  const fd = fs.openSync(wasm, 'r');
  let bytes;
  try { bytes = fs.readSync(fd, header, 0, header.length, 0); }
  finally { fs.closeSync(fd); }
  if (bytes !== 8 || header.toString('hex') !== '0061736d01000000') {
    throw new Error(`Invalid WebAssembly header: ${dir}/${base}.wasm`);
  }
}
for (const relative of ['index.js', ...expected.values()]) {
  execFileSync(process.execPath, ['--check', path.join(root, relative)], { stdio: 'inherit' });
}
console.log(`Validated ${tools.length} JS/WASM pairs and package entry point`);
JS
}

if [[ "$VALIDATE_ONLY" == true ]]; then
    validate_stage
    exit 0
fi

if [[ ! -d "$BUILD_DIR" ]]; then
    echo "::error::stage.sh: build dir '$BUILD_DIR' not found" >&2
    exit 1
fi
mkdir -p "$STAGE_DIR"

STAGED=0
MISSING=0
for entry in "${TOOLS[@]}"; do
    dir="${entry%%:*}"
    base="${entry##*:}"
    js_src="$(find "$BUILD_DIR" -type f -name "${base}.js" -not -path '*/CMakeFiles/*' | head -1 || true)"
    wasm_src="$(find "$BUILD_DIR" -type f -name "${base}.wasm" -not -path '*/CMakeFiles/*' | head -1 || true)"
    if [[ -s "$js_src" && -s "$wasm_src" ]]; then
        mkdir -p "$STAGE_DIR/$dir"
        cp -f "$js_src"   "$STAGE_DIR/$dir/${base}.js"
        cp -f "$wasm_src" "$STAGE_DIR/$dir/${base}.wasm"
        STAGED=$((STAGED + 1))
    else
        echo "::error::stage.sh: missing or empty artifacts for $dir ($base)" >&2
        MISSING=$((MISSING + 1))
    fi
done

if [[ $MISSING -ne 0 ]]; then
    echo "::error::stage.sh: only $STAGED of ${#TOOLS[@]} tool pairs staged" >&2
    exit 1
fi

# Static libs (best effort - WASM .a files)
for libdir in IccProfLib IccXML IccJSON; do
    src="$BUILD_DIR/$libdir"
    if [[ -d "$src" ]]; then
        mkdir -p "$STAGE_DIR/$libdir"
        find "$src" -maxdepth 1 -type f -name '*.a' -exec cp -f {} "$STAGE_DIR/$libdir/" \;
    fi
done

# Wrapper files
cp -f "$SCRIPT_DIR/index.js"     "$STAGE_DIR/index.js"
cp -f "$SCRIPT_DIR/test_all.js"  "$STAGE_DIR/test_all.js"
cp -f "$SCRIPT_DIR/README.md"    "$STAGE_DIR/README.md"

# Templated package.json
sed "s/@WASM_PKG_VERSION@/${VERSION}/g" "$SCRIPT_DIR/package.json.in" > "$STAGE_DIR/package.json"

# LICENSE
if [[ -f "$REPO_ROOT/LICENSE.md" ]]; then
    cp -f "$REPO_ROOT/LICENSE.md" "$STAGE_DIR/LICENSE"
elif [[ -f "$REPO_ROOT/LICENSE" ]]; then
    cp -f "$REPO_ROOT/LICENSE"    "$STAGE_DIR/LICENSE"
fi

# Optional fallback test profile (if maintainer ships one alongside this script)
if [[ -f "$SCRIPT_DIR/test.icc" ]]; then
    cp -f "$SCRIPT_DIR/test.icc" "$STAGE_DIR/test.icc"
fi

# Testing/ tree - full upstream tree (XML sources + driver scripts).
# Driver scripts (CreateAllProfiles.sh, RunTests.sh, etc) drive the
# regression test (regression.js) via the WASM shims under PATH.
if [[ -d "$REPO_ROOT/Testing" ]]; then
    mkdir -p "$STAGE_DIR/Testing"
    cp -a "$REPO_ROOT/Testing/." "$STAGE_DIR/Testing/"
fi

# Wrapper files (post-Testing so regression.js is alongside)
cp -f "$SCRIPT_DIR/regression.js" "$STAGE_DIR/regression.js"

validate_stage

echo ""
echo "=== WASM stage summary ==="
echo "  staged tools:  $STAGED / 17"
echo "  missing tools: $MISSING"
echo "  stage dir:     $STAGE_DIR"
echo "  version:       $VERSION"
echo ""
echo "Stage contents (top level):"
ls -lh "$STAGE_DIR" | sed -n '2,40p'
