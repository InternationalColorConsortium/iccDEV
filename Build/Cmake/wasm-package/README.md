# iccdev

ICC color profile CLI tools as WebAssembly. 17 modules, Node.js. Consumer
package only - no build, no browser UI, and no legacy `wasm/*.html`,
`wasm/*.css`, or `wasm/*.js` assets.

## Install

```bash
npm install iccdev
```

## Use

```js
const { IccDumpProfile } = require('iccdev');

(async () => {
  const mod = await IccDumpProfile({ noExitRuntime: true, noInitialRun: true });
  mod.FS.writeFile('p.icc', new Uint8Array(require('fs').readFileSync('input.icc')));
  mod.callMain(['p.icc', 'ALL']);
})();
```

## Modules

`IccDumpProfile`, `IccPawgReport`, `IccToXml`, `IccFromXml`, `IccToJson`, `IccFromJson`,
`IccRoundTrip`, `IccFromCube`, `IccApplyNamedCmm`, `IccApplyProfiles`,
`IccApplySearch`, `IccApplyToLink`, `IccTiffDump`, `IccJpegDump`,
`IccPngDump`, `IccSpecSepToTiff`, `IccV5DspObsToV4Dsp`.

For `IccSpecSepToTiff --split`, choose a new directory in the module's
private in-memory filesystem (MEMFS). Read the completed bands from
`mod.FS` after a successful call. Publishing a split to a mounted
filesystem is unsupported.

`IccJpegDump` parses JPEG markers directly and has no direct libjpeg link.
The maintainer WebAssembly workflows still build libjpeg for libtiff's JPEG
codec, pass it to the libtiff build, and supply `libjpeg.a` to the Emscripten
linker. The archive is included in the link command; this does not establish
that every module contains JPEG codec code.

Tool reference: ../../../docs/tools-cli-reference.md

## Test

From the installed package directory:

```bash
node test_all.js
```

The staged tree and release ZIP additionally include `regression.js`; the npm
tarball does not. From that staged or extracted ZIP directory, run:

```bash
node regression.js
```

The report converts each profile declared by `Testing/CreateAllProfiles.sh`
and its HDR generator independently, preserving tool output and exit statuses.
It continues after individual conversion failures. Exit 0 means no findings;
exit 3 means a completed report has conversion or output-inventory findings.
Other nonzero statuses indicate setup or infrastructure failure, including
unexpected JavaScript exceptions and WebAssembly traps. The standalone
`ci-pr-wasm` workflow records completed profile findings without failing the
build; infrastructure failures remain blocking.

Release packaging checks file completeness, module paths and WASM headers.
It runs `node --check` on `index.js` and all 17 loaders without executing
package code or instantiating modules.

## Maintainer release publishing

The manual `ci-latest-release.yml` workflow can publish the staged package
with npm OIDC trusted publishing. Select `iccdev` for `npm_packages` and enter
an unpublished SemVer value without build metadata for `npm_version`. Use
`npm_dist_tag=latest` for a stable release. Prerelease versions require a
non-`latest` npm dist-tag such as `next`. Dispatches outside `master` do not
stage or publish an npm release.

Before the first publication, an npm package administrator must configure
Trusted Publisher with GitHub Actions, organization
`InternationalColorConsortium`, repository `iccDEV`, workflow filename
`ci-latest-release.yml`, and environment `release`. Allow direct `npm publish`.
The workflow uses Node 24, npm's OIDC authentication, provenance, no npm token,
and then retrieves and verifies the exact public package tarball after all
selected package publications. This diagnostic smoke test records its outcome
without blocking other publication lanes during registry propagation.

## Data

`Testing/` ships canonical ICC test profiles (`*.icc`, `*.json`, `*.xml`).

## License

BSD-3-Clause.
