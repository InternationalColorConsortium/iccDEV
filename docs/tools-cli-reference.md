# iccDEV CLI Tool Reference

Run any tool without arguments to print its built-in usage. This page provides a
single index for common command shapes and shared option tables.

## Conversion and Inspection

| Tool | Purpose | Example |
|------|---------|---------|
| `iccToXml` | Convert ICC binary to XML | `iccToXml input.icc output.xml` |
| `iccFromXml` | Convert XML to ICC binary; `-no-file-includes` blocks sidecar reads | `iccFromXml input.xml output.icc -v=SampleIccRELAX.rng` |
| `iccToJson` | Convert ICC binary to JSON | `iccToJson input.icc output.json -indent=2` |
| `iccFromJson` | Convert JSON to ICC binary; local sidecar reads require `-allow-file-imports` | `iccFromJson input.json output.icc` |
| `iccDumpProfile` | Dump and validate ICC profile contents | `iccDumpProfile -v profile.icc ALL` |
| `iccDumpProfile` | Emit gated QA evidence flags | `iccDumpProfile --qa-flags --evidence-json --diag -v 100 profile.icc` |
| `iccProfilePlot` | Emit data-first profile graphs and CLUT rasters | `iccProfilePlot profile.icc list` |
| `iccProfileVisualize` | Render LUTs as images and PDF graphs or export visualization data to JSON | `iccProfileVisualize -json profile.icc` |
| `iccProfileVisualizePlot` | Render profile visualizations to PDF and TIFF | `iccProfileVisualizePlot profile.icc` |

## Applying Profiles

| Tool | Purpose | Example |
|------|---------|---------|
| `iccApplyNamedCmm` | Apply named CMM profile chains to text data | `iccApplyNamedCmm -cfg config.json` |
| `iccApplyProfiles` | Apply profile chains to TIFF images | `iccApplyProfiles --cfg config.json` |
| `iccApplySearch` | Apply a profile sequence using inverse search | `iccApplySearch --cfg config.json` |
| `iccApplyToLink` | Build DeviceLink profiles or `.cube` LUTs | `iccApplyToLink output.icc 0 33 1 "Link" 0.0 1.0 1 1 src.icc 1 dst.icc 1` |
| `iccRoundTrip` | Evaluate round-trip behavior | `iccRoundTrip profile.icc` |

### Reading channel values

`iccApplyNamedCmm` and `iccApplySearch` label standard text output with
`Out` before the semicolon and `In` after it. Each profile shows its requested intent,
non-default transform, black point compensation and overprint when requested. A shared interpolation request
appears once. Mixed requests appear beside each profile. A matrix profile
can report a request without using a CLUT.

Use `--table` first to list one channel per line. From `Testing/` after
profile creation, run

```sh
iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
iccApplyNamedCmm --table --cfg JsonCli/case-055.json
```

The first CLUT sample maps RGB (0.25, 0.50, 0.75) to 15 outputs (`FCLR`).
Output 1 is 0.25. Numbered channels follow profile order starting at 1.
Case 055 requests tetrahedral, linear and tetrahedral in that order.
Search lists the initial intent and interpolation separately. The hybrid example reports
380–730 nm in 10 nm steps because its identity transform preserves the
reflectance samples. A channel count alone does not specify wavelengths.

`--table` with `--cfg` requires `dstType` set to `legacy` and an empty or
omitted `dstFile`. For JSON input, `v` carries the current sample and `sv`
records its previous input. Use three values for RGB. An external file
can contain the sample block directly or a tool result with `colorData`.

### iccApplySearch export and replay

The input color space must match the search source. Equal channel counts
alone cannot distinguish XYZ from RGB. For example, this two-profile search
preserves all three 16-bit values (32768) with zero decimal places.

```sh
iccApplySearch JsonCli/cli-16bit.txt 5:0:0 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
```

`iccApplySearch` accepts an optional `--threads N` in any argument order. `N=0` uses hardware
concurrency, `N=1` is scalar, and larger values select workers up to
`CIccThreadedCmm::GetMaxThreads()`; `-debugcalc` requires `N=1`. Legacy
single-dash forms remain accepted.

`iccApplySearch --exportcfg FILE` saves resolved settings. Use
`--exportcfganddata FILE` when the configuration must include the input color
data for standalone `--cfg FILE` replay:

```sh
cd Testing/hybrid
iccApplySearch --exportcfganddata config/cmykGraysEst.json \
  Results/cmykGraysRef.txt 0 1 \
  ICC/Spec380_10_730-D50_2deg.icc 3 \
  ICC/Lab_float-D50_2deg.icc 3 \
  ICC/CMYK_Hybrid_Profile.icc 10003 -INIT 3 \
  ICC/Lab_float-D50_2deg.icc 1 \
  ICC/Lab_float-D93_2deg-MAT.icc 1 \
  ICC/Lab_float-F11_2deg-MAT.icc 1 \
  ICC/Lab_float-IllumA_2deg-MAT.icc 1 \
  > Results/cmykGraysEst.txt
iccApplySearch --cfg config/cmykGraysEst.json > Results/cmykGraysEst-replay.txt
```

When configured with `ICCDEV_ENABLE_TELEMETRY=ON`, `iccApplySearch` also accepts
`--telemetry=off|human|jsonl`,
`--telemetry-file FILE`, and `--evidence-file FILE` in any order with its
configuration or positional form. Its human telemetry uses UTC timestamps and
goes to stderr, so transform data on stdout remains byte-compatible. Lifecycle
lines and JSONL include input/output record counts and requested/effective
threads.

`iccApplyProfiles` also accepts `"useSearch": true` inside the JSON `connect`
block, which builds a `CIccCmmSearch` inverse-search chain instead of a forward
one. It is `--cfg` only and reads the chain from a `searchApply` block -- the
same object `iccApplySearch` uses -- requiring 2 or 3 entries in its
`profileSequence` (3 requires at least one `pccWeights` entry), with an optional
`initial`. An
empty first `iccFile` still means the source TIFF's embedded profile. A
per-stage `pccFile` is ignored by the search CMM except on the last entry --
use `pccWeights` instead -- and the tool warns on stderr where it is inert. A
search apply is orders of magnitude slower per pixel than a forward chain since
every pixel runs a Nelder-Mead search, so `connect.threads` matters more here
than for a forward chain. See
[the tool Readme](../Tools/CmdLine/IccApplyProfiles/Readme.md) for the full
schema.

### iccApplyProfiles headless receipts

`iccApplyProfiles` preserves its existing default stdout progress. In a build
configured with `ICCDEV_ENABLE_TELEMETRY=ON`, use
`--version` for stable tool and library identity, `--verbose` for a concise
stderr receipt, `--debug` for rate-limited batch progress on stderr, and
`--quiet` to suppress normal progress. Human telemetry and debug progress use
UTC timestamps and replace the legacy percentage display so they do not report
the same progress twice. `--telemetry-interval-ms N` controls their minimum
interval and defaults to 1000 ms.
Threaded receipts distinguish `requested_threads` from `effective_threads`;
`--threads 0` resolves to the runtime worker-pool size. The final receipt also
reports `throughput_pixels_per_second`, while progress telemetry records batch
rows, pixels, percentage, elapsed time, measured throughput, estimated remaining
and total time, execution mode, thread counts, and total batch count. Time
estimates remain unavailable until measurable work has completed.

For machine evidence, use a separate sidecar rather than stdout or stderr:

```sh
iccApplyProfiles --telemetry=jsonl --telemetry-file run.jsonl \
  --evidence-file receipt.json --quiet --cfg config.json
```

The JSONL sidecar records lifecycle events with monotonically increasing
sequence numbers and omits raw argv. The final evidence JSON is written only
after TIFF output is finalized and reopened, and includes its output digest.
Both sidecars use owner-only permissions on POSIX. Both paths must be new and must not
alias any transform input or output. A partial sidecar without a terminal event
is interruption evidence, not a crash classification; the outer QA runner owns
signal and sanitizer classification.

For `iccApplyToLink`, `link_type=0` writes an ICC DeviceLink and `option`
selects profile version (`0` for v4, `1` for v5). `link_type=1` writes a
`.cube` text LUT and `option` is the number of digits after the decimal point
for LUT samples (`0` through `20`). Cube range metadata uses independent,
round-trip-safe significant digits in the standard three-component
`DOMAIN_MIN`/`DOMAIN_MAX` keywords. Table rows use Adobe Cube 1.0 order: red
varies fastest, then green, then blue. Other
`link_type` values are rejected. `lut_size` must be `2` through `255`.
`first_transform=1` uses the source transform from the first profile; `0` uses
its destination transform. `interp` selects interpolation while sampling the
input transforms, not interpolation by later consumers of the output. A stage
is zero or more four-character `-ENV:` controls, a profile/intent pair, and an
optional immediately following `-PCC` control; at least one stage is required.
Environment values must be finite and are supplied as 32-bit CMM environment
values to the following profile. DeviceLink stages must share one base intent
from `0` through `3`; the tool records it in the profile header and rejects a
mixed-intent DeviceLink that the single header field could not describe. Cube
output has no ICC header and permits mixed intents. Malformed positional and
stage arguments are diagnosed on standard error. Failed transforms and
non-finite samples stop generation before the destination is opened.
The historical `+100`
luminance and `+1000` V5-subprofile modifier columns are tool-specific and are
not numerically interchangeable with config-driven Apply tool intent codes.
It accepts the same telemetry/evidence options in
any order; human telemetry uses UTC timestamps and goes to stderr, while
JSONL/evidence record the link output, grid size/node count, elapsed time, and
node throughput.

`iccFromCube` preserves exact non-default Cube domains and legacy
`LUT_3D_INPUT_RANGE` input. Each channel needs a positive finite span after
conversion to 32-bit floats. It rejects `LUT_IN_VIDEO_RANGE` and
`LUT_OUT_VIDEO_RANGE` because their required video-range scaling is not
implemented; earlier versions accepted those directives but never read the
state they set.

## Image and Specialty Tools

| Tool | Purpose | Example |
|------|---------|---------|
| `iccTiffDump` | Inspect TIFF metadata and embedded ICC | `iccTiffDump image.tif` |
| `iccPngDump` | Inspect or extract embedded ICC; inject ICC into a separate PNG | `iccPngDump image.png` |
| `iccJpegDump` | Inspect or extract ICC APP2; replace ICC in a separate JPEG | `iccJpegDump image.jpg` |
| `iccHeifDump` | Inspect HEIF ICC properties and optionally extract raw blobs | See [the tool Readme](../Tools/CmdLine/IccHeifDump/Readme.md) |
| `iccPawgReport` | Emit an ICC PAWG profile assessment checklist report for security, conformance, and quality review | `iccPawgReport Testing/sRGB_v4_ICC_preference.icc` |
| `iccPawgReport` | Emit machine-readable assessment results; Q1 includes structured, unrounded round-trip metrics | `iccPawgReport --json Testing/sRGB_v4_ICC_preference.icc` |
| `iccPawgReport` | Emit gated QA evidence flags | `iccPawgReport --qa-flags --evidence-json Testing/sRGB_v4_ICC_preference.icc` |
| `iccSpecSepToTiff` | Combine spectral separation TIFFs | `iccSpecSepToTiff output.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1` |
| `iccSpecSepToTiff --photometric rgb` | Combine R/G/B bands into an RGB TIFF without requiring a profile | `iccSpecSepToTiff --photometric rgb rgb-unprofiled.tif 0 0 .github/ci/test-data/issue-3144-specsep-rgb/rgb_ 1 3 1` |
| `iccSpecSepToTiff --split` | Split the cow TIFF into 81 raw single-sample TIFFs in a new directory | `iccSpecSepToTiff --split Testing/hybrid/Data/smCows380_5_780.tif cow-bands` |
| `iccSpecSepToTiff --split --all-ifds` | Split every main IFD into nested band directories | `iccSpecSepToTiff --split --all-ifds Testing/Spectral/ifd/mixed-three-ifds.tif mixed-bands` |
| `iccSpecSepToTiff --split --ifd-range` | Split an inclusive range of main IFDs | `iccSpecSepToTiff --split --ifd-range 1:2 Testing/Spectral/ifd/mixed-three-ifds.tif ranged-bands` |
| `iccV5DspObsToV4Dsp` | Convert v5 display/observer profiles to v4 display | `iccV5DspObsToV4Dsp display.icc observer.icc output.icc` |
| `iccFromCube` | Convert `.cube` 3D LUT to ICC.2 DeviceLink | `iccFromCube input.cube output.icc` |
| `iccBenchApply` | Measure profile-chain apply throughput and checksums | `iccBenchApply -suite -csv -threads 1,2,8` |

`iccTiffDump` inspects classic/BigTIFF metadata without decoding pixel data.
Use `--ifd N` to select a zero-based main-chain directory for inspection or ICC
extraction, and `--list-directories` to inventory directories and SubIFD offsets.
The report and inventory expose libtiff's TIFF photometric interpretation rather
than `CTiffImg`'s normalized processing value. Inventory JSON uses
`--evidence-json --list-directories`; SubIFDs are not followed.
An unrecognized photometric code appears as `Unknown (N)` in the plain report,
while inventory JSON retains `N` in `photometric`.
Values are libtiff's interpretation, including defaults and repairs, except
that selected-IFD `ExtraSamples` count and values are read from the stored tag.
TIFF warnings/errors remain on stderr and are counted in plain and
JSON reports (`tiffDiagnostics`). A `StripByteCounts` recovery warning means
libtiff substituted estimates, not that the file is valid. Exit 0 means the
requested inspection/extraction succeeded, not that TIFF structure or pixels
were validated; JSON explicitly reports `tiffValidation: "not-performed"`.
`iccTiffDump` inventory walks the full main-directory chain; a selected-IFD
inspection does not. SpecSep's `--all-ifds` and `--ifd-range` split modes also
walk the main chain and publish one nested band directory per selected IFD.

`iccApplyProfiles` rejects associated alpha (`ExtraSamples` value 1) and
volume TIFFs (`ImageDepth` greater than 1).
Unpremultiply the colour samples before conversion. Plain `nCLR` output
uses MinIsBlack with unspecified extras because the channel count alone
cannot identify an ink set. For CMYK input with extra samples, a four-channel
`nCLR` selector must be an explicitly assigned identity MID profile naming
`Process Cyan`, `Process Magenta`, `Process Yellow` and `Process Black` in
that order. For hybrid output with an RGB parent, the first three samples
form the RGB view and the remaining samples are unspecified extras.

`iccApplyProfiles` accepts tiled input and enables tiled output with paired
`imageFiles.dstTileWidth`/`dstTileHeight` (positive multiples of 16); set
`dstBigTiff: true` for BigTIFF output. SpecSep assembly accepts tiled grayscale
inputs and offers `--tiles WIDTH HEIGHT` and `--bigtiff` for output.
Two-dimensional output defaults to classic stripped TIFF with NONE/LZW
compression controls.
Both processors default to main IFD 0; `--ifd N` selects a zero-based main
directory, and ApplyProfiles also accepts `imageFiles.srcIfd` in its JSON
configuration. Other main IFDs and SubIFDs are not copied. A warning and
structured provenance make that omission visible when present.
ApplyProfiles and legacy SpecSep assembly tiles support 8/16-bit unsigned and
32-bit float samples. Decoded strip and tile-band buffers have no policy cap
below the 32-bit buffer interface by default. Set
`ICCDEV_TIFF_MAX_DECODE_MIB=256` to apply a 256 MiB per-buffer containment
budget. This setting does not limit TIFF file size, total pixels, IFD metadata,
or embedded ICC profile size, and it is
not a total-process RSS guarantee. Leave headroom for row buffers, profile/CMM
state, worker threads, libtiff, and other allocations when setting it.
SpecSep assembly also applies that value as the combined tile-buffer budget
for its concurrently open inputs, charging each the bytes its reader retains
(one tile band, or the cached tile rows of a depth group for a volume). With
stable input paths, it rejects an input that would exceed the remaining budget
before allocation; a path swap between metadata and pixel opens can cause
transient allocation before its post-open check rejects the input. SpecSep
split applies the same value to the bytes it retains across the input row,
the output row, every band writer, and the strip or tile offset tables, and
fails before creating output when they exceed it. These options
do not imply SVS-specific decoding, ROI, SubIFD processing, or pyramid rewriting.

During assembly, `iccSpecSepToTiff` treats the input argument as a filename prefix and appends
each channel number from `start` through `end`. For a single input named
`spec_3`, pass prefix `spec_` with `start=3` and `end=3`. The prefix is literal,
not a `printf` pattern: `spec_%03d.tif` opens `spec_%03d.tif1`, not `spec_001.tif`.

Assembly validates an optional profile before creating the TIFF. By default,
its A-side data colour-space sample count must match `SamplesPerPixel`.
Explicit `--photometric rgb` requires three MinIsBlack R/G/B input bands
without `ExtraSamples` tags and permits unprofiled RGB output. Raw split and
explicit RGB reassembly accept unsigned or signed 8-, 16-, 32-, or 64-bit
integers and IEEE 16-, 32-, or 64-bit floats. For additional bands, pass one
repeatable `--extra-sample unspecified|associated-alpha|unassociated-alpha`
per band,
with at most one alpha band; an optional profile must have RGB data space
describing the three colour channels. The alpha options declare stored sample
meaning and never change
the values. In split mode, each `band_1` through `band_N` file holds one
unprofiled sample plane and preserves orientation and stored raster order.
Tiled single-IFD volumes produce one tiled band per sample with the source
`ImageDepth` and `TileDepth=1`; stripped volumes are unsupported. Explicit RGB
reassembly of volume bands automatically writes a tiled BigTIFF. Input volume
tiles with `TileDepth > 1` use bounded raw bytes through libtiff's user-buffer
decoder, subject to linked codec support; depth-one tiles use normal decoding.
Legacy LZW output remains limited to 8-, 16-, or 32-bit samples; explicit RGB
also supports 64-bit LZW output.
Use `iccTiffDump` on the source to extract the original profile. See the
[iccSpecSepToTiff manual](../Tools/CmdLine/IccSpecSepToTiff/Readme.md) for
profile restrictions and channel order.

## Text Data Encoding Values

For `iccApplyNamedCmm` and `iccApplySearch`, use `encoding[:precision[:width]]`.
On stdout, precision sets decimal places (0–99, default 4). Width is a
minimum (0–99, 0 for automatic). Headers, signs and rounded values can
widen the columns. Lab output excludes percent and XYZ output excludes
8-bit. The source space determines how the input values are interpreted.

| Value | Meaning |
|-------|---------|
| `0` | Native value for the color space |
| `1` | Percent |
| `2` | Unit float |
| `3` | Raw float |
| `4` | 8-bit |
| `5` | 16-bit |
| `6` | 16-bit ICCv2 style |

## Common Rendering Intents

| Value | Intent |
|-------|--------|
| `0` | Perceptual |
| `1` | Media-relative colorimetric |
| `2` | Saturation |
| `3` | ICC-absolute colorimetric |

The CLI packs the transform and flags into decimal digits above the base
intent. For `iccApplyNamedCmm`, choose one transform selector and add any
applicable higher flags. Profile support varies.

| Add | Effect |
|----:|--------|
| `+10` | Base intent without D2Bx/B2Dx tags |
| `+20` | Preview |
| `+30` | Gamut (30–32 use the same tag, 33 requests absolute handling) |
| `+40` | Black point compensation for intents `0`, `1`, `2` only (`40`-`42`). Absolute intent does not support BPC. |
| `+50`, `+60`, `+70` | BRDF parameters, direct or MCS parameters |
| `+80` | MCS connection |
| `+90`, `+100` | Colorimetric only or spectral only |
| `+110`, `+120`, `+130` | Named colorimetric (`110`-`113`), spectral (`120`-`123`) or device (`130`-`133`) |
| `+1000` | Use luminance-based PCS adjustment |
| `+10000` | Use V5 sub-profile if present |
| `+100000` | Apply the ICC.2 HDR-to-SDR (`H2Sx`) tag if indicated and present (the default) |
| `+1000000` | NamedColor over-black (`icSigNmclSpectralOverBlackMbr`, `'spcb'`) |
| `+2000000` | NamedColor over-gray (`icSigNmclSpectralOverGrayMbr`, `'spcg'`) |

Use a non-negative decimal code and at most one overprint (#2190).
For example, `1000003` keeps automatic transform selection and requests
absolute intent over black. JSON records this as `namedColorOverprint`
with value `black`. Explicit named transforms retain their `OnBlack` or
`OnGray` suffix.

The HDR-to-SDR range conversion is on by default. ICC.2:2023 7.2.13 and 8.14
inject the rendering-intent-appropriate `H2Sx` transform immediately after an
extended-range (HDR) source's colorimetric transform when the next profile is
not extended-range, and Annex K.2.9 allows a CMM processing control only to
disable it. `+100000` therefore changes nothing; `"useHToS": false` for a stage
in a `-cfg` file is the only way to turn the conversion off, and it is not
available positionally (#2981).

`iccApplyToLink` and `iccBenchApply` do not reach that shared parser. Each
carries its own decode of a smaller set of columns, and the weights differ by a
decade: in `iccApplyToLink` the tens digit is the transform-lookup type, `+100`
is luminance matching and `+1000` selects the V5 sub-profile.
Those are the canonical spellings. Existing command corpora also rely on the
legacy flag semantics: any non-zero hundreds digit enables luminance matching,
and any positive quotient above that column enables V5-subprofile selection.
For example, `100`, `200`, and `900` select the same luminance flag, while
`1000`, `10000`, and `100000` select the same V5-subprofile flag before the
last three digits are decoded.

The non-negative rule above holds in all three decodes, but it reached the two
tools separately (#2268) -- before that a negative code whose units digit was
zero, such as `-10`, was accepted by them and produced the same output as its
positive twin.

Until #2271 the sign rule was the only column the two tools shared:
`iccBenchApply` discarded the hundreds column rather than reading it as a
luminance request, and passed a tens digit of `4` straight through as
`icXformLutBPC` instead of mapping it to a black-point-compensation hint -- so
`iccBenchApply <profile> 40` failed with `Invalid Look-Up Table type` where
`iccApplyToLink <profile> 40` succeeded. Both columns now match. See
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Tools/CmdLine/IccBenchApply/Readme.md">Tools/CmdLine/IccBenchApply/Readme.md</a>.

One divergence is real and by design, and it is the trap worth knowing about:
`iccApplyToLink` and `iccBenchApply` strip `% 100` and spend the hundreds column
on a luminance request, while `CIccCfgProfileSequence::fromArgs()` -- the decode
behind `iccApplyNamedCmm`, `iccApplyProfiles` and `iccApplySearch` -- strips
`% 1000`, so there the hundreds column is part of the transform type. Measured
with `iccApplyNamedCmm -exportcfg`, `100`/`110`/`120`/`130` resolve to
`spectral`/`namedColorimetric`/`namedSpectral`/`namedDevice` and `140` is
refused. So `100` means a spectral transform to one family of tools and luminance
matching to the other; the four `icXformLutType` values above `9` are reachable
only from the first (#2270).

The over-black / over-gray flags only affect chains that include a v5
NamedColor profile. JSON callers prefer the `transform` field values,
which combine an output-side stem (`named` / `namedColorimetric` /
`namedSpectral` / `namedDevice`) with an overprint suffix
(`OnBlack` / `OnGray`, only meaningful on the spectral path) - see
<a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/docs/icc-connect-config.schema.json">docs/icc-connect-config.schema.json</a>
and <a href="https://github.com/InternationalColorConsortium/iccDEV/blob/master/Tools/CmdLine/IccApplyNamedCmm/Readme.md">Tools/CmdLine/IccApplyNamedCmm/Readme.md</a>.

Tool-specific details remain in each `Tools/CmdLine/*/Readme.md` file.

## Maintainer QA evidence flags

`iccDumpProfile` and `iccPawgReport` expose `--qa-flags --evidence-json` only
when the build enables `-DICCDEV_ENABLE_QA_FLAGS=ON`. `iccApplyNamedCmm` and
`iccTiffDump` expose `--evidence-json` for their transform and embedded-profile
write/extract evidence. The shared output schema is `iccdev-qa-evidence/v1` and
is intended for CI and manual QA evidence, not normal user output.

```sh
iccDumpProfile --qa-flags --evidence-json --diag -v 100 profile.icc
iccPawgReport --qa-flags --evidence-json Testing/sRGB_v4_ICC_preference.icc
iccApplyNamedCmm --evidence-json -cfg apply-config-with-dstFile.json
iccTiffDump --evidence-json image.tif extracted.icc
```

The CLI evidence flags include:

| Flag | Required evidence |
|------|-------------------|
| `ICCDEV_FLAG_LOAD` | Load mode, profile size, and profile ID. |
| `ICCDEV_FLAG_VALIDATE` | Validation status plus tag signature, offset, and size. |
| `ICCDEV_FLAG_TAG_PAYLOAD` | Private `qaFL` marker plus generated nonce or controlled `0x41414141` bytes. |
| `ICCDEV_FLAG_TRANSFORM` | Input digest, profile ID, and output digest. |
| `ICCDEV_FLAG_WRITE` | Output digest plus embedded/extracted ICC profile ID. |
