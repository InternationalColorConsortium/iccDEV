# Testing Script and Batch File Guide

This directory contains portable, manually runnable ICC profile-generation and
application lanes. Run a script from the directory that contains it unless its
command line below says otherwise. The normal automated entry point is CTest;
these files are also useful for focused developer and quality-assurance work.

Shell scripts use the tools on `PATH`. `CreateAllProfiles.sh` and
`RunTests.sh` source `Testing/path.sh` when it is present. Their matching batch
files call `path.bat` when it is present. The CTest Windows wrapper supplies
the build-tree tool and runtime paths itself. The hybrid batch lane also accepts
tools one directory above its working directory through `TOOLDIR`.

## Command-Line Conventions

The application tools accept a data or TIFF input, encoding and interpolation
controls, then a profile sequence. A profile is always followed by its integer
rendering intent. `-pcc` introduces the connection-conditions profile that
precedes the following destination profile. `-ENV:name value` inserts a named
environment value into the current transform. The active scripts use:

| Value | Meaning in these lanes |
| --- | --- |
| `0` | encoded-value data representation or linear interpolation, depending on position |
| `1` | percent data representation, tetrahedral interpolation, or relative intent |
| `3` | float data representation or absolute intent |
| `80` | material-color-space connection intent |
| `10000 + intent` | select the v5 sub-profile before applying the base intent |
| `-embedded N` | read the embedded TIFF profile with intent `N` |

`iccApplyNamedCmm` takes `data_file encoding interpolation` before the profile
sequence. `iccApplyProfiles` takes `input.tif output.tif
output_encoding compression planar embed interpolation` before the sequence.
`iccApplySearch` uses the same data and profile conventions, followed by
`-INIT` and its initial profile list. `iccTiffDump` takes one TIFF path, and
`iccV5DspObsToV4Dsp` takes exactly `display-v5.icc observer-v5.icc output-v4.icc`.

## Primary Generation and Application Lanes

### `CreateAllProfiles.sh` and `CreateAllProfiles.bat`

Run from `Testing/`:

```sh
./CreateAllProfiles.sh
./CreateAllProfiles.sh clean
```

```cmd
CreateAllProfiles.bat
CreateAllProfiles.bat clean
```

The default action converts the XML fixtures in Calc, Display, Encoding, ICS,
Named, Overprint, MCS, PCC, SpecRef, and V2 into generated ICC profiles. The
`clean` argument removes only generated profiles in directories that contain
only generated outputs; it deliberately preserves the checked-in invalid
Calculator fixtures in `CalcTest`. The V2 fixtures exercise `mft1`, `mft2`,
matrix/TRC, gray-TRC, and the legacy Lab/XYZ PCS paths. No other positional
argument is supported by the shell form.

### `RunTests.sh` and `RunTests.bat`

Run after profile generation from `Testing/`:

```sh
./RunTests.sh
```

```cmd
RunTests.bat
```

This is the broad `iccApplyNamedCmm` suite. It covers Calculator MPEs,
NamedColor, display links with ambient luminance, fluorescent colors,
six-channel reflectance, and two spectral-reflectance-to-XYZ applications. The
NamedColor baseline explicitly applies the D50 Lab PCC before the v4 sRGB
destination; this now matches on Unix and Windows. The spectral variants select
named D50, D65, D93, Illuminant A, and observer profiles using `-pcc`.

The final section performs an optional JSON round trip and invokes
`iccProfileVisualize`. Missing JSON tools are a skip unless
`ICCDEV_REQUIRE_JSON_ROUNDTRIP=1` in the shell lane. A failed command produces
a failing script status: the shell stops at the failed command, while the batch
lane records failures and completes the remaining independent cases. The shell
lane copies the visualization input into a temporary directory and removes its
generated TIFF/PDF artifacts before returning, so CTest does not dirty the
source `Testing/` tree.

### `RunJsonTests.sh`

Run from any directory with an optional build or tools directory:

```sh
./Testing/RunJsonTests.sh
./Testing/RunJsonTests.sh build-qa
./Testing/RunJsonTests.sh build-qa/Tools
```

This Bash-only exhaustive JSON parity lane finds every `Testing/**/*.icc`,
writes JSON and ICC round-trip files in a private per-invocation temporary
directory, and compares their byte sizes. Concurrent invocations therefore do
not remove or replace one another's outputs.
Known malformed Calculator under-stack fixtures are reported as expected
failures. A profile rejected by either JSON tool is a skip; size differences
outside `CalcTest` fail the script.

## Authored XML and JSON Fixtures

To inspect the unsigned 16.16 values 32768 and 65535.5 in the
`metadata-numeric-coverage` fixtures, run these commands from the repository
root with the iccDEV tools on `PATH`.

```sh
iccFromXml Testing/Format/metadata-numeric-coverage.xml Build/metadata-xml.icc
iccDumpProfile -v Build/metadata-xml.icc ufix
iccFromJson Testing/Format/metadata-numeric-coverage.json Build/metadata-json.icc
iccDumpProfile -v Build/metadata-json.icc ufix
```

To exercise the writers, take the XML-derived profile through JSON or the
JSON-derived profile through XML.

```sh
iccToJson Build/metadata-xml.icc Build/metadata-returned.json
iccFromJson Build/metadata-returned.json Build/metadata-via-json.icc
iccToXml Build/metadata-json.icc Build/metadata-returned.xml
iccFromXml Build/metadata-returned.xml Build/metadata-via-xml.icc
```

For a color-transform round trip on the same display profile, run
`iccRoundTrip Build/metadata-xml.icc`.

## JSON command-line configurations

Run these commands from the repository root so the profile and image paths
in the configurations resolve. The first command writes two IT8 data sets to
standard output. The second writes `output.tif` in the current directory
using two CPU workers. The third displays that TIFF's metadata.

```sh
Build/Tools/IccApplyNamedCmm/iccApplyNamedCmm -cfg .github/ci/test-data/connect-it8-inline-coverage.json
Build/Tools/IccApplyProfiles/iccApplyProfiles -cfg .github/ci/test-data/connect-threaded-tiff-coverage.json
Build/Tools/IccTiffDump/iccTiffDump output.tif
```

For a search configuration, see the [iccApplySearch export and replay example](../Tools/CmdLine/IccApplySearch/Readme.md#export-and-replay-example).

## Standard observers and localized descriptions

From the repository root, convert the two tracked XML profiles and read their
`svcn` tags. The camera profile names the CIE 1931 two-degree observer. The
D65 profile names the CIE 1964 ten-degree observer.

```sh
iccFromXml Testing/Calc/CameraModel.xml Build/observer-1931.icc
iccDumpProfile Build/observer-1931.icc svcn
iccFromXml Testing/PCC/Spec400_10_700-D65_10deg-MAT.xml Build/observer-1964.icc
iccDumpProfile Build/observer-1964.icc svcn
```

## Localized Unicode text

Build the sRGB profile and read its `desc` tag. The tag table should show
52 bytes for `desc`, and the English (US) text should read `sRGB D65 MAT`.

```sh
iccFromXml Testing/Display/sRGB_D65_MAT.xml Build/srgb-mluc.icc
iccDumpProfile Build/srgb-mluc.icc desc
```

For a non-ASCII example, the projector description contains `1024×768`.
Read the binary profile back into XML to inspect that text.

```sh
iccFromXml Testing/Calc/RGBWProjector.xml Build/projector-mluc.icc
iccToXml Build/projector-mluc.icc Build/projector-mluc.xml
```

## Specialized Profile Lanes

| Scripts | Working directory | Purpose |
| --- | --- | --- |
| `CalcTest/checkInvalidProfiles.sh`, `CalcTest/checkInvalidProfiles.bat` | `Testing/CalcTest` | `iccDumpProfile -v` must reject each Calculator stack-overflow and stack-underflow fixture. Both preflight the tool so a missing executable cannot be mistaken for correct rejection. |
| `CalcTest/runtests.sh`, `CalcTest/runtests.bat` | `Testing/CalcTest` | Run the invalid-profile check, build `calcCheckInit.icc` and `calcExercizeOps.icc`, then exercise the two valid Calculator MPE execution cases with `-debugcalc`. |
| `Display/RunProtoTests.sh`, `Display/RunProtoTests.bat` | `Testing/Display` | Applies Rec. 2020 colorimetric and spectral display profiles to the RGB data. The four `-pcc` calls select D65 age-dependent observers (20, 40, 60, and 80 years). |
| `HDR/mkprofiles.sh`, `HDR/mkprofiles.bat` | `Testing/HDR` | Builds HLG and PQ BT.2100 scene and display profiles plus their scene-to-display links. |
| `Overprint/RunTests.sh`, `Overprint/RunTests.bat` | `Testing/Overprint` | Applies the 17-channel overprint profile to its 17-channel data. |
| `mcs/updateprev.sh`, `mcs/updateprev.bat` | `Testing/mcs` | Builds the six-channel selector and 18-channel spot MCS profiles, then renders `CMYKSS-Numbered-Overprint.tif` to `prev.tif`. |
| `mcs/updateprevWithBkgd.sh`, `mcs/updateprevWithBkgd.bat` | `Testing/mcs` | Same MCS preview with D50-relative background XYZ values (`0.4014`, `0.2391`, `0.0272`) injected before the 18-channel profile. |

## Hybrid TIFF, Spectral, and V5-to-V4 Lane

`hybrid/BuildAndTest.sh` and `hybrid/BuildAndTest.bat` are the most complete
image workflow. Run them from `Testing/hybrid`:

```sh
./BuildAndTest.sh
```

```cmd
BuildAndTest.bat
```

They create `ICC/`, `Results/`, and `config/`, then execute these phases:

1. Build hybrid CMYK, multi-spectral RGB, observer, PCC, and overprint profiles
   from the local XML fixtures.
2. Inspect the source spectral TIFF with `iccTiffDump`, convert it to a
   multi-spectral TIFF through `iccApplyProfiles`, and inspect the generated
   TIFF again. The `-embedded 3` and `-embedded 10003` arguments explicitly
   select the embedded profile and, for the latter, its v5 sub-profile.
3. Render the reference and generated spectral TIFFs through Illuminant A and
   F11 PCCs into the v4 sRGB preference profile. This checks both embedded
   profile selection and spectral-to-colorimetric consistency.
4. Convert the v5 LCD display profile for the custom Cat8 observer with
   `iccV5DspObsToV4Dsp`; the three argv values are input display, input
   observer PCC, and output display in that order.
5. Apply the hybrid CMYK profile to spectral values with `iccApplyNamedCmm`,
   then estimate the values with `iccApplySearch -INIT`. Both commands export
   their parsed configuration and data to JSON for inspection.
6. Reproduce a multispectral image into the hybrid CMYK profile by inverse
   search -- the image-based form of the estimate in phase 5, under the same
   four observing conditions. `MS_smCowsIcon.tif` is 8-channel multispectral
   data whose only colour description is the `mspc` sub-profile embedded in it,
   so the chain's first entry has an empty `iccFile` with `useV5SubProfile`.
   This step is driven by `config/msCowsIconToCmyk.json` rather than
   `-exportcfg`, because `connect.useSearch` is `-cfg` only; that config and
   `config/msCowsToCmyk.json` are the only tracked files in `config/`.
7. Render CMYKW and KW TIFF overprint previews. The background variants use
   `-ENV:bkgX`, `-ENV:bkgY`, and `-ENV:bkgZ`; the MCS variants add the
   `-ENV:0ni? 1` control before the v5 MCS profile sequence.

The generated TIFFs and JSON configuration exports are intentional local
artifacts. Do not treat their presence as profile fixtures or commit them.

`SpectralImageReproduction.sh` and `SpectralImageReproduction.bat` run the same
inverse-search chain as phase 6 over the full 600x420 `MS_smCows.tif` that phase
2 generates, rather than the 92x64 icon. They are deliberately separate from
`BuildAndTest`: every pixel runs a Nelder-Mead search across four weighted PCCs,
so the full image takes minutes where the icon takes seconds -- too long for the
sanitizer legs that run the hybrid pipeline. Run `BuildAndTest` first; the
scripts check for the inputs it produces.

## Profile Directory Reference

- [`Calc`](Calc) demonstrates modeling with Calculator
  MultiProcessElements. `srgbCalcTest` exercises all specified calculator
  operations.
- [`CLUT`](CLUT) contains 3D CLUT profiles with 8, 9, 11, 14, and 15 output
  channels for interpolation and vector-dispatch checks.
- [`CMYK-3DLUTs`](CMYK-3DLUTs) contains CMYK 3D LUT profile examples and
  input vectors for CMYK transform checks.
- [`ColorSpace`](ColorSpace) contains paired v4 `spac` XML and JSON examples.
  `SDR/` has BT.2020 with BT.1886 and Display P3 with the sRGB transfer; both
  omit CICP under [ICC.1:2022](https://www.color.org/specifications/ICC.1-2022-05.pdf).
  `HDR/` uses CICP and `A2B0`/`B2A0` SDR fallbacks under the
  [approved HDR Profiles amendment](https://media.color.org/ICC.1_amendment_HDR_Profiles.pdf),
  with [CRWL](https://registry.color.org/dicttype-metadata/crwl) and
  [MDCV](https://registry.color.org/dicttype-metadata/mdcv) metadata variants.
  The fallback matrices encode PCSXYZ unity as 0x8000 (ICC.1 Table 11).
  PQ and HLG use approximate SDR power curves of 2.4 and 2.0 respectively.
  Linear uses an identity curve. The 16-bit narrow-range endpoints are
  4096 and 60160. Compare nominal white against D50 in each direction.
  Reciprocal scale errors can cancel in a round trip.

  `SDR/invalid/` omits `A2B0` or `B2A0`. The three `HDR/invalid/` profiles
  exercise the RGB data, XYZ PCS and transfer requirements of clause 8.7.1.2.
  Each `ColorSpace/Images/` pair has a standalone ICC and a 257-by-129 RGB PNG
  (8-bit SDR or 16-bit HDR). Only the embedded copy sets bit 0 of the profile
  flags (ICC.1 Table 21). The profile ID stays the same. `Images/controls/`
  holds the untagged gradients. All encodings share the full sample ramp,
  including excursions outside narrow range. These are embedding controls.
  No HDR tone mapping was applied to the pixels. The `xyz-data-space` negative
  also deliberately mismatches the RGB PNG. See the
  [PNG iCCP requirements](https://www.w3.org/TR/png-3/#11iCCP).

  HAGC variants await iccDEV tag/type support under the
  [HAGC amendment](https://media.color.org/icc1_amendment_headroom_adaptive_gain_curve.pdf).
- [`Display`](Display) demonstrates spectral display modeling with observers
  selected at startup. The four `sRGB_D65_*` profiles place the break-point
  between the linear and power segments of the sRGB decoding curve at 0.0405,
  where IEC 61966-2-1 gives 0.04045. Their XML once gave 0.04045 as the first
  segment's `End` and 0.0405 as the second's `Start`; the binary encoding
  keeps one break-point, the `Start`, so the built profiles have always
  carried 0.0405. The two curves differ by about 4e-8, between the two
  values only. The XML now states 0.0405 so that the profiles do not change
  (#2804); moving to 0.04045 would change all four.
- [`Encoding`](Encoding) contains three-channel encoding-class profiles,
  including name-only and fully specified variants.
- [`Format`](Format) contains hand-authored XML/JSON pairs for format-level
  parser and writer symmetry, including date-time, CICP, UTF-16, and numeric
  array coverage. `metadata-numeric-coverage` pins the issue #3092
  `u16Fixed16ArrayType` XML factory extension and unsigned writer path with
  values above 32767, and also covers 64-bit integers above 32 bits.
- [`HDR`](HDR) contains BT.2100 HLG and PQ scene and display profiles for
  full and narrow ranges, plus scene-to-display links.
- [`hybrid`](hybrid) contains spectral and colorimetric profiles, overprint
  examples, and image application fixtures.
- [`ICS`](ICS) contains multi-part profile chains for Lab, XYZ, spectral
  reflectance, and Rec.2100 HLG encodings.
- [`mcs`](mcs) contains Material Color Space selectors and multi-channel spot
  profiles for overprint preview workflows.
- [`Named`](Named) contains named-color profiles with tints, spectral
  reflectance, fluorescence, and sparse notation.
- [`Overprint`](Overprint) contains a 17-channel overprint profile, input
  vectors, and its application scripts.
- [`PCC`](PCC) contains abstract Profile Connection Condition profiles for
  multiple observers, illuminants, and colorimetric intents.
- [`SpecRef`](SpecRef) contains profiles that convert and manipulate spectral
  reflectance, including six-channel abridged spectral encodings.
- [`V2`](V2) contains legacy ICC v2 LUT and matrix/TRC profiles, including
  gray and RGB examples with Lab or XYZ PCS.

## CI Round-Trip Classification

The Linux CI sweep separates clean reconstruction from expected negative
fixtures during `iccFromXml` XML-to-ICC round-trip testing.

- Clean profiles must reconstruct and save without validation errors.
- Known invalid fixtures are listed in `expected-invalid-fromxml.tsv`.
- New parse failures, sanitizer findings, or unclassified validation
  diagnostics fail CI until fixed or classified.

`qa-profile-manifest.tsv` records the expected validation verdict for every
profile:

| Suite | Expected status | Rule |
| --- | --- | --- |
| `positive` | `valid` | Must validate clean; any new diagnostic is a regression. |
| `compatibility` | `warning` | A known diagnostic is baselined; escalation fails. |
| `negative` | `critical` or `noncompliant` | Each control must produce its expected verdict. |

A sanitizer finding or fatal signal fails every suite, including negative
fixtures. Stable SHA-256 values are recorded only for tracked profiles because
generated profiles can contain time-dependent creation data and profile IDs.
`expected_status` and `expected_exit` remain separate because noncompliant
profiles can still return exit status zero.

Check the manifest with `.github/scripts/iccdev-qa-profile-manifest.sh check`.
To deliberately re-baseline it after an intended verdict change, run:

```sh
.github/scripts/iccdev-qa-profile-manifest.sh generate
```

Review the resulting diff; it is the list of profiles whose validation outcome
changed.

## Exit Status and Safe Use

Check the summary for skipped steps even when a script exits zero. For example,
`RunTests.sh` can skip JSON tests when the converters are unavailable. Setting
`ICCDEV_REQUIRE_JSON_ROUNDTRIP=1` makes that omission a failure in the
shell script. Some specialized scripts return only
the last command's status. See [Interpreting results](../docs/testing.md#interpreting-results).

All paths are relative to the stated working directory. Before using an
application lane, generate the profiles required by that lane or use the CTest
fixture that runs `CreateAllProfiles`. Do not pass unrecognized positional
arguments to the profile-generation scripts, and do not substitute a profile
where an integer encoding, interpolation, or rendering intent is required.
