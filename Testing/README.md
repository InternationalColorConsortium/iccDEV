# Testing Directory

This directory contains tracked ICC inputs and profile-generation aids. The
paired drivers below resolve their own input directory, so they can be invoked
by path from another working directory. Run them only when needed to prepare
or check inputs. For defect verification, run the affected iccDEV executable directly
on a durable input. The removed CTest helpers used custom API paths and could
mask defects in the command line tools. Record raw tool output and process
status. Do not use script logic or a wrapper summary to decide whether the
command passed.

Add a script, CTest, or test file only as `docs/testing.md` allows. New
RunTests.sh commands are single-line direct CLI calls with literal arguments.

Direct CLI examples require the tools on `PATH`. The primary shell drivers
source `Testing/path.sh` when present; their batch counterparts call
`Testing/path.bat`. The hybrid, MCS and Overprint batch lanes also accept tools
in `Testing/` through `TOOLDIR`.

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
| `91` / `93` | colorimetric only, with relative or absolute colorimetric intent |
| `103` | spectral only, with absolute colorimetric intent |
| `10000 + intent` | select the v5 sub-profile before applying the base intent |
| `1000003` / `2000003` | select the named color's spectrum over black (`spcb`) or gray (`spcg`) with absolute colorimetric intent |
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
argument is supported by either form.

After generation, run the matching application and rejection drivers:

```sh
./RunTests.sh
./RunBadTests.sh
```

```cmd
RunTests.bat
RunBadTests.bat
```

The shell and batch runners use the same authored XML/JSON, Named, CLUT and
Cube inputs and CLI arguments. Both `RunTests` forms also support
`--coverage-formats`, `--coverage-apply`, `--coverage-plots` and
`--coverage-carriers` after a complete run. Positive commands require status
zero; rejection commands check the expected native status (for example,
255 on Unix corresponds to -1 on Windows).

`CreateAllProfiles` uses `iccFromXml` to build
`Named/NamedColorSilverOverGray.icc`. Then `RunTests` uses `iccFromJson`
to build `Named/NamedColorSilverOverGray-json.icc` from the JSON fixture.
It applies `Named/NamedColorSilverOnly.txt` over gray with the XML-derived
profile and over black with the JSON-derived profile. At full tint each
returns 36 reflectance samples from 380 to 730 nm. The first and last
values are 0.5598 and 0.5857 over gray, 0.3330 and 0.3589 over black.

The spectral lookup matches Silver against the six names in
`Named/NamedColor.icc` using the white-background spectrum. The JSON-derived
profile then returns the matched name's media-relative Lab coordinates.
With six decimal places (`0:6`), expect `89.687500 4.953125 -5.738281`.
The separate Lab lookup from the JSON-derived profile to the XML-derived
profile returns `Silver`.

The synthetic gray spectrum is the midpoint of the white and black spectra
at each wavelength for tint zero and ten nonzero tints. The Lab values use
the white-background spectra (`spec`) under D50 and the CIE 1931 2° observer
(ICC.2:2023, 10.2.22 and Annex A.3.6). The original `Named/NamedColor.xml`
still has no `spcg` member for Silver.

### MPE CLUT interpolation (#3225)

Both `CreateAllProfiles` forms build `CLUT/nonlinear15.icc` from XML.
Both `RunTests` forms build its JSON twin and apply both profiles in both modes.
To repeat the check from `Testing/` after profile creation, run

```sh
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
```

The six rows cover all strict RGB orderings. Only the (1, 1, 1) corner
contributes to channel one of this 2 × 2 × 2 DeviceLink CLUT. Expect the
RGB product in mode 0 and the smallest coordinate in mode 1. For the first
row (0.25, 0.50, 0.75) these are `0.0937500000` and `0.2500000000`.
Read `Out 1` before the semicolon or put `--table` after the tool name
and read `Output 1`. Check the value even when both commands exit 0.

The profile has no interpolation preference (hint 0). The CLI mode numbers
are separate from the hint values in [ICC.2:2023](https://archive.color.org/specification/ICC.2-2023.pdf)
§4.2.5. See §8.6 for DeviceLink profiles and §11.2.3 for the CLUT layout.

`CLUT/pairwise.cube` checks the RG, GB and BR pairs in that order. Mode 0
returns each pair's product and mode 1 its minimum. The three minima
distinguish all six tetrahedra, including swaps of the two larger coordinates
that leave the minimum of all three unchanged. `ApplyDataFiles/rgbFloat.txt`
adds all eight corners, six edge midpoints and three interior gray ties.

```sh
iccFromCube CLUT/pairwise.cube CLUT/generated-pairwise.icc
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
```

For a manual Cube-to-ICC-to-XML/JSON-to-ICC check, continue from the generated
pairwise profile above. These commands work from `Testing/` on either platform:

```sh
iccToXml CLUT/generated-pairwise.icc CLUT/generated-interop-pairwise.xml
iccFromXml CLUT/generated-interop-pairwise.xml CLUT/generated-interop-pairwise-xml.icc
iccToJson CLUT/generated-pairwise.icc CLUT/generated-interop-pairwise.json
iccFromJson CLUT/generated-interop-pairwise.json CLUT/generated-interop-pairwise-json.icc
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/generated-interop-pairwise-xml.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/generated-interop-pairwise-xml.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/generated-interop-pairwise-json.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/generated-interop-pairwise-json.icc 0
```

Compare each returned ICC with `CLUT/generated-pairwise.icc` using `cmp` or
`fc /b`, as below. Both files should be byte-identical. The four application
commands return 24 rows and 72 channel values matching the original profile
exactly, including the product/minimum distinction between interpolation modes.
[ICC.2:2023](https://archive.color.org/specification/ICC.2-2023.pdf) §8.6
describes DeviceLinks; §11.2.3 describes the CLUT layout.

### Cube and DeviceLink checks (#3096, #3231)

Run these commands in `Testing/` after either `CreateAllProfiles` form.
`link_type=1` writes Cube **text**, with `option=6` selecting six decimal
places. `link_type=0` writes a binary ICC DeviceLink: `option=0` selects v4.3
and `option=1` selects v5. The tool does not write a binary `.cube` variant.

```sh
iccApplyToLink Cube/generated-argbCalc.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc/argbCalc.icc 2
iccFromCube Cube/generated-argbCalc.cube Cube/generated-argbCalc.icc
iccDumpProfile -v Cube/generated-argbCalc.icc
iccApplyToLink Cube/generated-interop-v4-link.icc 0 17 0 interop 0 1 1 1 sRGB_v4_ICC_preference.icc 1 sRGB_v4_ICC_preference.icc 1
iccApplyToLink Cube/generated-interop-v5-link.icc 0 17 1 interop 0 1 1 1 sRGB_v4_ICC_preference.icc 1 sRGB_v4_ICC_preference.icc 1
```

Expect 4,913 finite triplets in the Cube output. The second is
`0.537404 0.000000 0.054743`.
The aRGB inverse matrix can produce negative linear components. Its
`B2A1` calculator limits them to the encoding range before fractional gamma
([Adobe RGB (1998)](https://www.adobe.com/digitalimag/pdfs/AdobeRGB1998.pdf),
§§4.3.1.3 and 4.3.4). [ICC.2:2023](https://www.color.org/specification/ICC.2-2023.pdf)
§11.2.1.1 assigns arithmetic error handling to the calculator author.
`RunTests.sh` repeats the export after an ICC to JSON to ICC round trip.
`RunBadTests.sh` uses the unbounded inverse in `CalcTest/calcCheckInit.icc`
to check that export fails at node 2, channel 2.

At precision zero, `Cube/generated-range.cube` must retain 0.125 and 0.25
on all three axes. The V4 links from `CLUT/xclr-input.xml` and
`CLUT/nonlinear15.xml` exercise the input and output colorant tables
required by [ICC.1:2022](https://media.color.org/icc1-2022.pdf) §8.6.
`RunTests.sh` uses `CLUT/xclr-xyz.json` at both ends of a V4 link.
The coverage check compares both `clrt` and `clot` against the expected
16-bit D50 Lab values for black, gray, red and white. Profile validation
alone cannot distinguish XYZ words copied unchanged into a Lab table.

Keep the original #3225 fixture's 5.10 header for byte comparison.
ICC.2:2023 §7.2.6 specifies 5.00 for profiles conforming to that edition.

### Calculator validation and execution

Run from `Testing/CalcTest/` after generating profiles:

```sh
./checkInvalidProfiles.sh
./runtests.sh
```

```cmd
checkInvalidProfiles.bat
runtests.bat
```

The first command invokes `iccDumpProfile -v` on all 77 tracked invalid
calculator profiles. It prints each tool result and requires the critical-error
exit status: 255 on Unix and -1 on Windows. `runtests` repeats that check,
then converts the two valid calculator XML fixtures and runs both through
`iccApplyNamedCmm -debugcalc`. These commands show their output directly and
stop if a required tool fails. Run them manually when investigating calculator
behavior; their verbose output is excluded from automated CI lanes.

## XML, JSON and Cube interoperability

For a complete serialization round trip, run from `Testing/` with the tools
on `PATH`. These commands use the same paths on Unix and Windows:

```sh
iccFromXml Format/format-feature-coverage.xml Format/generated-interop-xml.icc
iccToXml Format/generated-interop-xml.icc Format/generated-interop-returned.xml
iccFromXml Format/generated-interop-returned.xml Format/generated-interop-xml-returned.icc
iccFromJson Format/format-feature-coverage.json Format/generated-interop-json.icc
iccToJson Format/generated-interop-json.icc Format/generated-interop-returned.json
iccFromJson Format/generated-interop-returned.json Format/generated-interop-json-returned.icc
```

Compare the complete ICC bytes on Unix:

```sh
cmp Format/generated-interop-xml.icc Format/generated-interop-xml-returned.icc
cmp Format/generated-interop-json.icc Format/generated-interop-json-returned.icc
```

Or in Windows Command Prompt:

```cmd
fc /b Format\generated-interop-xml.icc Format\generated-interop-xml-returned.icc
fc /b Format\generated-interop-json.icc Format\generated-interop-json-returned.icc
```

For these fixtures, expect byte-identical ICC files and comparison status zero.
Then inspect and assess the returned display profile:

```sh
iccDumpProfile -v Format/generated-interop-xml-returned.icc
iccPawgReport Format/generated-interop-xml-returned.icc
iccRoundTrip Format/generated-interop-xml-returned.icc
```

Repeat the assessments for the JSON-returned profile and other returned blobs.
Byte equality, PAWG conformance checks and transform accuracy are separate
checks; read each tool's output as well as its status. `iccRoundTrip` assesses
color transforms through device-to-PCS and PCS-to-device directions, so both
must be available. It does not compare serialized files. For a forward-only
DeviceLink, inspect with `iccDumpProfile` and `iccPawgReport`, then apply known
vectors as in the pairwise example instead of using `iccRoundTrip`.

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
iccDumpProfile Build/metadata-via-json.icc meas
iccToXml Build/metadata-json.icc Build/metadata-returned.xml
iccFromXml Build/metadata-returned.xml Build/metadata-via-xml.icc
iccDumpProfile Build/metadata-via-xml.icc meas
```

Both dumps should show `Flare 0.99945068359375% (0x0000028F)` (#3218).
The `meas` tag stores flare in bytes 28–31 as an unsigned 16.16 fraction
(ICC.1:2022 Table 52 and ICC.2:2023 Table 59). XML `Flare` and JSON
`flare` use that fraction, so 1.0 means 100% and encodes as `0x00010000`.
Older documents can contain `Flare 0`, `Flare 100`, `Max Flare` or a raw
word such as `Unknown Flare '655'`. The readers interpret `Flare 100` as
100%. A binary word of `0x00000001` always means 1/65536.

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
| `Display/RunProtoTests.sh`, `Display/RunProtoTests.bat` | `Testing/Display` | Applies Rec. 2020 colorimetric and spectral display profiles to the RGB data. The four `-pcc` calls select D65 age-dependent observers (20, 40, 60, and 80 years). |
| `HDR/mkprofiles.sh`, `HDR/mkprofiles.bat` | `Testing/HDR` | Builds HLG and PQ BT.2100 scene and display profiles plus their scene-to-display links. |
| `Overprint/RunTests.sh`, `Overprint/RunTests.bat` | `Testing/Overprint` | Applies the 17-channel overprint profile to its 17-channel data. |
| `mcs/updateprev.sh`, `mcs/updateprev.bat` | `Testing/mcs` | Builds the six-channel selector and 18-channel spot MCS profiles, then renders `CMYKSS-Numbered-Overprint.tif` to `prev.tif`. |
| `mcs/updateprevWithBkgd.sh`, `mcs/updateprevWithBkgd.bat` | `Testing/mcs` | Same MCS preview with D50-relative background XYZ values (`0.4014`, `0.2391`, `0.0272`) injected before the 18-channel profile. |

The MCS TIFF has a CMYK base and two unspecified extra samples. The explicit
six-channel selector consumes all six samples. Both previews must succeed in
CI; the coverage job saves their logs.

`BadTests/` holds deliberate rejection fixtures. Run them through
`RunBadTests.sh` or `RunBadTests.bat`; broad positive `iccToXml` and
`iccDumpProfile` sweeps exclude that directory. `iccFromXml` may write a
profile while returning a validation
failure, so check its exit code as well as its output.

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
   Both `config/msCowsIconToCmyk.json` and `config/msCowsToCmyk.json`
   use `connect.useSearch`, which requires `-cfg`.
7. Render CMYKW and KW TIFF overprint previews. The background variants use
   `-ENV:bkgX`, `-ENV:bkgY`, and `-ENV:bkgZ`; the MCS variants add the
   `-ENV:0ni? 1` control before the v5 MCS profile sequence.

For historical batch timings, strip layouts and host-specific comparisons,
see the [packed CPU and GPU results](gpu-local/CLI-results.md).

The `RunTests.sh --coverage-apply` group uses three more configurations in
`hybrid/config/`. `rgbPageTo8Clr.json` converts the second TIFF page to
eight channels with three rows per strip. `grayBaseToGsdf.json` processes
only its grayscale base. `art1ToCmyk.json` writes a tiled, planar CMYK
BigTIFF that the next command converts back to sRGB using its embedded profile.

The generated TIFFs and JSON configuration exports are intentional local
artifacts. Do not treat their presence as profile fixtures or commit them.

`SpectralImageReproduction.sh` and `SpectralImageReproduction.bat` run the same
inverse-search chain as phase 6 over the full 600x420 `MS_smCows.tif` that phase
2 generates, rather than the 92x64 icon. They are deliberately separate from
`BuildAndTest`: every pixel runs a Nelder-Mead search across four weighted PCCs,
so the full image takes minutes where the icon takes seconds -- too long for the
sanitizer legs that run the hybrid pipeline. Run `BuildAndTest` first; the
scripts check for the inputs it produces.
Both full-image drivers explicitly pass `-threads 0` for automatic worker
selection, matching `connect.threads` in `config/msCowsToCmyk.json`.
For comparisons between builds, evaluate the stored CMYK values through the
same forward profiles and four PCCs, then compare their weighted Lab residuals.
The inverse search's simplex stopping tolerance does not bound colour error.

## Profile Directory Reference

- [`BadTests`](BadTests) contains deliberately malformed ICC, XML, and JSON files.
- [`Calc`](Calc) demonstrates how to model cameras, projectors, and color spaces using the Calculator MultiProcessElement.
- [`CalcTest`](CalcTest) contains two XML examples of calculator operations and a set of invalid calculator profiles.
- [`CLUT`](CLUT) contains profiles with 3D lookup tables (8, 9, 11, 14, and 15 output channels) and multichannel colorant tables.
- [`CMYK-3DLUTs`](CMYK-3DLUTs) demonstrates how to combine several 3D lookup tables in a CMYK profile using the calculator.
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
  4096 and 60160. The forward type 1 curve derives the black cutoff from
  its stored coefficients. Rounding a separate type 4 breakpoint to
  0.0625 gave a negative power base at the breakpoint. See the
  [MATLAB calculations](../docs/matlab-bindings.md#narrow-range-colorspace-fallbacks).
  Compare nominal white against D50 in each direction.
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

  For the alternate transfer exception, the validator checks the `HAGC`
  tag, its `hagc` type, reserved fields and metadata length against the
  [HAGC amendment, Tables 1–2](https://media.color.org/icc1_amendment_headroom_adaptive_gain_curve.pdf#page=2).
  The length excludes alignment padding. The validator warns that it
  cannot verify the SMPTE gain curve itself.
- [`Display`](Display) contains colorimetric and spectral display profiles. The four `sRGB_D65_*` examples retain the original 0.0405 curve breakpoint to preserve the generated profiles (#2804).
- [`Encoding`](Encoding) contains three-channel encoding-class profiles, including name-only and fully specified variants.
- [`Format`](Format) shows how to represent ICC tags in XML and JSON, including localized text, numeric arrays, and response curves.
- [`HDR`](HDR) contains BT.2100 HLG and PQ scene and display profiles for full and narrow ranges, plus scene-to-display links.
- [`hybrid`](hybrid) demonstrates how to embed an iccMAX profile in an ICC v4 profile and includes overprint examples.
- [`ICS`](ICS) contains profile chains for Lab, XYZ, spectral reflectance, and Rec.2100 HLG encodings.
- [`mcs`](mcs) contains Material Connection Space profiles for channel selection, linking, and overprint previews with CMYK and spot colors.
- [`Named`](Named) contains named-color profiles with tints, spectral reflectance, fluorescence, and sparse notation.
- [`Overprint`](Overprint) contains a 17-channel profile that simulates overprinting CMYK and 13 spot colors.
- [`PCC`](PCC) contains profiles that define Profile Connection Conditions for different observers and illuminants.
- [`SpecRef`](SpecRef) contains profiles that convert and manipulate spectral reflectance, including six-channel abridged spectral encodings.
- [`Spectral`](Spectral) contains spectral TIFF images and a grayscale bispectral input profile in `bispectral/`.
- [`V2`](V2) contains ICC v2 gray, RGB, and CMYK profiles with a Lab or XYZ PCS.
