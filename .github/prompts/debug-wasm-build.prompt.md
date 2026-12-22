# Debug WASM Build Failures

Use this prompt when the WASM CI workflow fails (ci-pr-wasm.yml).

Use the [WASM build skill](../skills/wasm-build-test/SKILL.md) and the
[Release workflow](../workflows/ci-pr-wasm.yml) at the failing SHA.
Match `EMSDK_REF` and `EMSDK_VERSION`, the six dependency builds and the
full `emcmake` invocation. Check the first failed fetch or configure step
before investigating missing loaders or binaries.

Run `node test_all.js` in the staged package. For #3225 check both
converters, the generated ICC bytes, the interpolation argument and the
first output field before the semicolon. The first sample gives 0.09375
in linear mode and 0.25 in tetrahedral mode. Both echo an input of 0.25.
For `node regression.js`, inspect the creation log in the printed work
directory and the missing or unexpected ICC paths.
