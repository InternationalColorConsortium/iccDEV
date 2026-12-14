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
| `80 + intent` | multiplex connection space (MCS) transform. The intent selects the `MToS` or `MToB` variant only. |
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

Both scripts build selected XML profiles from the directories in the Profile
Directory Reference below, including the iccMAX profiles in `HDR` and the
positive v4.4 examples in `ColorSpace`. The `RunTests` scripts check the
invalid ColorSpace examples separately.

Three directories have separate build steps. Convert individual `CLUT` and
`Format` profiles with `iccFromXml`. Run the `BuildAndTest` script in
`hybrid` for the hybrid profiles.

The `clean` argument removes ICC outputs from the profile directories.
It preserves the checked-in Calculator negatives in `CalcTest` and the ICC
and PNG pairs in `ColorSpace/Images`. The shell script rejects other arguments.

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
`iccProfileVisualize`. With the JSON tools and `ColorSpace` present, both
scripts compare authored conversions against the tracked ICC files and check
the verdict and diagnostic for each negative. Missing JSON tools are a skip unless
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
The script compares every nonempty ICC file written by `iccFromJson`, even
when validation reports a problem. If the converter writes no ICC, known
Calculator underflow cases count as expected failures. Other missing outputs
and failed `iccToJson` conversions count as skips. Size differences outside
`CalcTest` fail the script.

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

Each row links to a directory with XML profile sources. For ICC v4.4 HDR
ColorSpace profiles, start in [`ColorSpace/HDR`](ColorSpace/HDR). For iccMAX
scene and display profiles, use [`HDR`](HDR).

| Directory | Profiles and examples |
| --- | --- |
| [`Calc`](Calc) | Calculator elements for camera and projector models. `srgbCalcTest.xml` exercises calculator operations. `srgbCalc++Test.xml` uses `calcImport.xml` and `calcVars.xml` as imports. |
| [`CalcTest`](CalcTest) | `calcCheckInit.xml` and `calcExercizeOps.xml` exercise initialization and operators. The checked-in invalid ICC files test rejection of calculator errors. |
| [`CLUT`](CLUT) | RGB DeviceLink profiles with 3D lookup tables and 8, 9, 11, 14 or 15 output channels for interpolation and vector dispatch checks. |
| [`CMYK-3DLUTs`](CMYK-3DLUTs) | Two CMYK output profiles use calculator elements and multiple 3D lookup tables to produce Lab values. Keep the referenced text tables beside the XML. |
| [`ColorSpace`](ColorSpace) | ICC v4.4 `spac` profiles in XML and JSON, with [SDR](ColorSpace/SDR) and [HDR](ColorSpace/HDR) examples, deliberate validation failures and [paired ICC and PNG files](ColorSpace/Images). |
| [`Display`](Display) | Colorimetric and spectral displays, including Rec. 2020 examples for comparing observers and sRGB profiles at different luminances. |
| [`Encoding`](Encoding) | Three-channel ColorEncodingSpace (`cenc`) profiles with named or explicitly defined encodings. |
| [`Format`](Format) | Authored XML and JSON for testing readers and writers with dates, CICP, Unicode strings and numeric arrays. |
| [`HDR`](HDR) | iccMAX BT.2100 PQ and HLG profiles for full and narrow range, plus scene-to-display DeviceLinks. Run `mkprofiles.sh` or `mkprofiles.bat` here to build just this set. |
| [`hybrid`](hybrid) | Hybrid colorimetric and spectral profiles for TIFF conversion and overprint previews. [`Data`](hybrid/Data) includes observer profiles, spectral measurements and TIFF inputs. |
| [`ICS`](ICS) | Integer and floating-point Lab and XYZ examples, spectral reflectance under D50 and D93, and LUT and algorithmic implementations of Rec. 2100 HLG. |
| [`mcs`](mcs) | Multiplex connection space (MCS) profiles for selecting inks and previewing spot colors. [`Flexo-CMYKOGP`](mcs/Flexo-CMYKOGP) includes identification, link and visualization profiles. |
| [`Named`](Named) | Named colors with tints, spectral reflectance, fluorescence and sparse matrices. |
| [`Overprint`](Overprint) | `17ChanPart1.xml` simulates CMYK plus 13 spot colors. The local `RunTests` scripts apply the profile to `17ChanData.txt`. |
| [`PCC`](PCC) | Profile connection conditions for different illuminants and observers, including [custom observers](PCC/CustomObservers). |
| [`SpecRef`](SpecRef) | Spectral reflectance encoding and decoding, including six-channel camera and input profiles. `RefEstimationImport.xml` supplies shared calculator elements. |
| [`V2`](V2) | Legacy ICC v2.1 profiles for CMYK 16-bit LUTs (`mft2`), RGB 8-bit LUTs (`mft1`), RGB matrix/TRC transforms and gray curves with Lab or XYZ PCS. |

[`ApplyDataFiles`](ApplyDataFiles) supplies input vectors and a
[test profile](ApplyDataFiles/test-profiles) for application checks.
[`AppleMobile`](AppleMobile) contains the mobile smoke test sources.

### ColorSpace controls

The [SDR profiles](ColorSpace/SDR) use BT.2020 with BT.1886 and Display P3
with the sRGB transfer curve. Both omit CICP. The [HDR profiles](ColorSpace/HDR)
use CICP and `A2B0`/`B2A0` SDR fallbacks under the
[HDR Profiles amendment](https://media.color.org/ICC.1_amendment_HDR_Profiles.pdf)
to [ICC.1:2022](https://www.color.org/specifications/ICC.1-2022-05.pdf).
Metadata variants set [CRWL](https://registry.color.org/dicttype-metadata/crwl)
to 100 or [MDCV](https://registry.color.org/dicttype-metadata/mdcv) maximum
luminance to 4000 cd/m². HAGC variants await iccDEV tag and type support under
the [HAGC amendment](https://media.color.org/icc1_amendment_headroom_adaptive_gain_curve.pdf).

The fallback matrices encode PCSXYZ unity as `0x8000` (ICC.1 Table 11).
PQ and HLG use approximate SDR power curves of 2.4 and 2.0 respectively.
Linear uses an identity curve. The 16-bit narrow-range endpoints are
4096 and 60160. Compare nominal white against D50 in each direction.
Reciprocal scale errors can cancel in a round trip.

The [SDR negatives](ColorSpace/SDR/invalid) omit `A2B0` or `B2A0`.
The [HDR negatives](ColorSpace/HDR/invalid) exercise the RGB data, XYZ PCS
and transfer requirements of clause 8.7.1.2.

Each [valid](ColorSpace/Images/valid) or [invalid](ColorSpace/Images/invalid)
pair has a standalone ICC and a 257-by-129 RGB PNG (8-bit SDR or 16-bit HDR).
Only the embedded copy sets bit 0 of the profile flags (ICC.1 Table 21).
The profile ID stays the same. The [untagged gradients](ColorSpace/Images/controls)
use the same full sample ramp, including excursions outside narrow range.
No HDR tone mapping was applied to the pixels. The `xyz-data-space` negative
also deliberately mismatches the RGB PNG. See the
[PNG iCCP requirements](https://www.w3.org/TR/png-3/#11iCCP).

### Display and format notes

The four `Display/sRGB_D65_*` profiles use 0.0405 for the breakpoint
between the linear and power segments of the sRGB decoding curve.
IEC 61966-2-1 gives 0.04045. The XML previously gave 0.04045 as the
first segment's `End` and 0.0405 as the second's `Start`. The binary
encoding keeps only the `Start`, so the built profiles have always used
0.0405. The two curves differ by about 4e-8 between these values.
The XML now states 0.0405 to preserve the existing profiles (#2804).

The `Format/metadata-numeric-coverage` pair exercises the
`u16Fixed16ArrayType` XML factory extension and unsigned writer with values
above 32767 (#3092). It also covers integers that exceed the 32-bit unsigned range.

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
shell script. It uses `set -e` for unhandled failures and collects failures in
the ColorSpace checks. `RunTests.bat` also collects failures. Some specialized
scripts return only the last command's status.
See [Interpreting results](../docs/testing.md#interpreting-results).

All paths are relative to the stated working directory. Before using an
application lane, generate the profiles required by that lane or use the CTest
fixture that runs `CreateAllProfiles`. Do not pass unrecognized positional
arguments to the profile-generation scripts, and do not substitute a profile
where an integer encoding, interpolation, or rendering intent is required.
