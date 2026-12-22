# WASM Build and Test

Build iccDEV tools as WebAssembly modules and validate the staged module
package. The legacy browser UI under `wasm/` has been removed, so this workflow
does not assemble HTML pages or run browser/Playwright checks.

## Steps

1. **Build the Release modules** using the [WASM workflow](../../workflows/ci-pr-wasm.yml).
   Use its pinned SDK and dependency revisions, static libraries and
   Emscripten linker flags. Confirm the JS loaders and WASM binaries under
   `build-wasm/Tools/`.

2. **Stage the npm-shaped package**
   ```bash
   bash Build/Cmake/wasm-package/stage.sh build-wasm wasm-stage 0.0.0-local
   ```
   The staged package contains the generated module loaders, binaries, package
   metadata, and Node-based regression scripts.

3. **Run module smoke tests**
   ```bash
   cd wasm-stage
   node test_all.js
   ```
   Check the RGBA split and #3225 numerical results for all six RGB
   orderings in both modes from both XML and JSON.

4. **Run profile parity regression**
   ```bash
   node regression.js
   ```
   Require successful profile creation and the exact expected ICC path set.
   The total includes preserved input profiles.
