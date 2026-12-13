# IccSpecSepToTiff

`--help` starts with the ICC library and linked runtime libtiff versions;
`--version` prints those versions without opening an input.

`iccSpecSepToTiff` splits a multi-sample TIFF into numbered single-channel
TIFFs or assembles numbered TIFFs into one image. During assembly it can
validate and embed an ICC profile whose channel model matches the output.

## Split and reassemble the 81-band cow TIFF

From the repository root, with the iccDEV command-line tools on `PATH`, choose
a new directory name for the bands. The checked-in cow TIFF holds 81 unsigned
16-bit samples per pixel, ordered from 380 through 780 nm in 5 nm steps.

```sh
iccSpecSepToTiff --split Testing/hybrid/Data/smCows380_5_780.tif cow-bands
iccTiffDump cow-bands/band_1
iccTiffDump Testing/hybrid/Data/smCows380_5_780.tif cow.icc
iccSpecSepToTiff cow-rebuilt.tif 1 0 cow-bands/band_ 1 81 1 cow.icc
```

`band_1` is the first stored sample (380 nm here). `band_81` is the last.
Each extensionless file is an uncompressed, single-sample MinIsBlack TIFF
containing the original integer values in their original pixel positions.
The source ICC profile describes the whole stack. The bands carry no ICC
profile, so the last two commands extract and re-embed it during assembly.
Pixel values and ICC bytes can match even if compression and TIFF layout differ.

Choose a fresh band directory for each split invocation. The command rejects
an existing directory even when that directory is empty. On POSIX, the
published directory retains its private staging mode (0700), independent of
the process umask. Band files use ordinary file permissions subject to umask,
but the directory still limits access. If sharing is intended, adjust the
published directory and band permissions after the command completes.

The general syntax is
`iccSpecSepToTiff --split [--ifd N|--all-ifds|--ifd-range FIRST:LAST] INPUT NEW_DIRECTORY`.
Place `--split` first. Use `--split --help` for mode-specific help or `--`
before paths beginning with a dash. `--ifd N` selects one zero-based main IFD
from 0 through 4095 (default 0), writing `band_1`, `band_2`, and so on
directly in the new directory. `--all-ifds` selects the entire main IFD chain;
`--ifd-range FIRST:LAST` selects an inclusive main-IFD range. These selectors
are mutually exclusive. Multi-IFD output uses `ifd_0000/band_1` through
`ifd_4095/band_256` as needed, with four-digit IFD names for sort order.
The whole parent is published only after every selected IFD succeeds; a
failure leaves no published output directory. Selected IFDs may be
two-dimensional images (`ImageDepth` absent or 1) or tiled volumes (`ImageDepth` greater
than 1). Stripped volumes are unsupported because TIFF strip indexing has no
slice coordinate. Volume tiles with `TileDepth` greater than 1 are read from
bounded raw tile bytes through libtiff's user-buffer decoder;
supported codecs depend on the linked libtiff. `TileDepth=1` follows the
normal decoded-tile path. The decoder caches one depth group's tile rows when
they fit the configured decode limit. Otherwise, it permits at most eight
slices per depth tile to bound repeated decoding. `ImageDepth` and `TileDepth`
are SGI TIFF extension tags; RGB and `ExtraSamples` are TIFF 6.0 fields.
Split accepts TIFF orientations 1-8 and preserves the tag and stored raster order
without rotating or flipping pixels. It accepts unsigned and signed 8-, 16-,
32-, and 64-bit integers, and IEEE 16-, 32-, and 64-bit floats. MinIsBlack
accepts 1-256 samples per pixel, including samples identified by
`ExtraSamples`. RGB uses the first three samples as R, G, and B; each trailing
sample must have one ordered `ExtraSamples` declaration. The raw tag count
must equal `SamplesPerPixel - 3`; accepted values are 0 (unspecified),
1 (associated alpha), or 2 (unassociated alpha), with at most one alpha.
Malformed or mismatched RGB extra-sample metadata is rejected before the
band directory is published.
Strips, tiles and both planar configurations are supported. Band numbers
indicate stored sample order.
For RGB, `band_1`, `band_2`, and `band_3` contain the original R, G, and B
values; later bands contain the original extra-sample values. Each band is an
unprofiled grayscale TIFF container, not a luminance image or colour-managed
conversion. Split does not multiply alpha or change numeric sample values.
If present, the source RGB ICC profile describes the three colour channels
and is not copied to an individual band. Each band retains the source
`SampleFormat`, `BitsPerSample`, `Orientation`, and `ImageDepth`. A tiled volume
produces one tiled volume TIFF per sample, with the same `ImageDepth` and
`TileDepth=1` even if the source uses deeper tiles.

libtiff `tiffsplit` separates images/IFDs in a multi-image TIFF; this `--split`
extracts samples from one selected IFD. For tiled-volume pixel checks, compare
decoded samples across every slice; `tiffcmp` is not a tiled-volume pixel
comparator.

From the repository root, this checked-in RGB fixture exercises channel
extraction with a direct CLI command:

```sh
iccSpecSepToTiff --split Testing/ApplyDataFiles/seed-tiff-none-rgb-8x8.tif rgb-bands
iccTiffDump rgb-bands/band_1
```

For a user-supplied RGBA TIFF with one unassociated alpha sample, split writes
its four stored samples to four bands. Reassemble them as RGB with the same
extra-sample type; the input profile, if wanted, must be extracted separately
from the source IFD and supplied as the final assembly argument.

```sh
iccSpecSepToTiff --split input-rgba.tif rgba-bands
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha rgba-roundtrip.tif 0 0 rgba-bands/band_ 1 4 1
```

Each selected IFD's sample count sets its number of bands. Multi-IFD selectors
follow the main IFD chain, not SubIFDs; the tool does not interpret ImageJ
C/Z/T hyperstack axes or combine samples across main IFDs. A one-sample IFD
produces only `band_1` in its output directory.
The tool publishes the directory after every band closes successfully. An
existing directory or file at the destination causes the command to fail.
Publication requires filesystem support for an atomic rename that refuses to
replace an existing path. The tool uses this operation on Linux, macOS and Windows.
Two-dimensional bands are written in strips of about 8 KiB of rows (at least
one row), so a tall, narrow band does not need a strip table much larger than
its pixels; volume bands use 16 x 16 tiles with one slice per tile. Source
X/Y resolution values are passed
through libtiff's floating-point API and the source resolution unit is
retained. Missing or nonpositive X/Y values become 96 pixels per unit; an
absent unit defaults to inches. The physical resolution may round slightly;
source TIFF RATIONAL numerators and denominators are not preserved exactly.
Large bands automatically use BigTIFF when their estimated size exceeds
classic TIFF offsets.
By default, the input decode buffer and the combined split working buffers have
no policy cap below the 32-bit buffer interface. Set
`ICCDEV_TIFF_MAX_DECODE_MIB=256` to apply a 256 MiB containment budget. Split
counts what it retains: the decoded input row, the shared output row, each band
writer's buffer, and the 64-bit offset and byte-count tables for every strip or
tile of every band and slice. It fails before creating output when that total
exceeds the budget. This is not a total-process memory limit or a file-size
limit. The process also needs enough file descriptors to hold its source and
band writers open.
Telemetry-enabled builds accept `--telemetry=off|human|jsonl` and
`--telemetry-file FILE` when splitting one IFD. Multi-IFD modes accept only
explicit `--telemetry=off`; see the Telemetry section below.

## Corpus QA with fresh destinations

First confirm which binary the shell will run. An older build can reject
`--split` before it inspects any TIFF. For a local corpus, inventory the files
and size before choosing a fresh output parent:

```sh
command -v iccSpecSepToTiff
iccSpecSepToTiff --version
find /mnt/e/tiff -maxdepth 1 -type f -name '*.ti*' | wc -l
du -sh /mnt/e/tiff
```

The following Bash loop passes each input directly to the iccDEV CLI. Create
the parent first; each `${t##*/}` child must be absent before its invocation.
Choose a new parent name for another run. The file guard also handles an empty
glob or a matching directory without invoking the tool on it.

```sh
mkdir /tmp/iccdev-specsep-corpus-bands
for t in /mnt/e/tiff/*.ti*; do [ -f "$t" ] || continue; printf 'input=%s\n' "$t"; iccSpecSepToTiff --split "$t" "/tmp/iccdev-specsep-corpus-bands/${t##*/}"; printf 'exit=%s\n' "$?"; done
```

The loop retains each successful band directory. Use scratch storage with
enough space for the decoded bands and remove those directories after review.
Run this diagnostic loop without `set -e` so one expected rejection does not
stop the remaining inputs before their exit status is printed.

Reusing one `foo/` destination cannot establish which later inputs would
split: compatible inputs encounter the existing-directory rejection after
earlier input checks. For each run, retain the input name, binary version,
exit status, and both output streams when classifying results. Exit 0 with a
`Split main IFD` summary is success. A libtiff warning can also accompany
success, so a `Warning` line alone is not a failure. Exit 1 with a reported
unsupported photometric or sample format, invalid orientation, unsupported bit
depth, or a stripped volume is an expected scope rejection; for example,
photometric values 5 (Separated) and 8 (CIELab) are unsupported. RGB with
malformed `ExtraSamples` metadata is also rejected. `Band output must be a new
directory` is a destination setup error, while `Unknown option: --split`
identifies an older or different executable. A timeout, signal termination,
sanitizer finding, or missing bands after a success summary needs separate
investigation.

### ImageJ TIFF samples in `/mnt/f/spectral`

The 14 local samples contain 1,030 main IFDs in total. Eleven files are
multi-IFD ImageJ stacks; their channels, slices, and frames are stored as
separate images. `ImageDepth: 1` describes an individual IFD, not an ImageJ
stack axis. The default `iccTiffDump` and `--split` commands inspect or
extract IFD 0 only. None of these samples has an embedded ICC profile.

| Sample | Main IFDs | IFD 0 | Default `--split` output |
| --- | ---: | --- | --- |
| `lena-std.tif` | 1 | RGB, 8-bit | 3 bands |
| `hela-cells.tif` | 1 | RGB, 16-bit | 3 bands |
| `flybrain.tif` | 57 | RGB, 8-bit | 3 bands |
| `m51.tif` | 1 | MinIsBlack, 16-bit | 1 band |
| `Rat_Hippocampal_Neuron.tif` | 5 | MinIsBlack, 16-bit | 1 band |
| `bat-cochlea-renderings.tif` | 36 | MinIsBlack, 8-bit | 1 band |
| `bat-cochlea-volume.tif` | 114 | MinIsBlack, 8-bit | 1 band |
| `confocal-series.tif` | 50 | MinIsBlack, 8-bit | 1 band |
| `mitosis.tif` | 510 | MinIsBlack, 16-bit | 1 band |
| `mri-stack.tif` | 27 | MinIsBlack, 8-bit | 1 band |
| `organ-of-corti.tif` | 60 | MinIsBlack, 16-bit | 1 band |
| `t1-head.tif` | 129 | MinIsBlack, 16-bit | 1 band |
| `t1-rendering.tif` | 36 | MinIsBlack, 8-bit | 1 band |
| `FluorescentCells.tif` | 3 | Palette, 8-bit | rejected; no directory |

With the current iccDEV tools on `PATH`, these one-line commands inspect
every file and select the last page of the largest stack:

```sh
for f in /mnt/f/spectral/*.tif; do [ -f "$f" ] || continue; iccTiffDump "$f"; done
iccTiffDump --list-directories /mnt/f/spectral/mitosis.tif
iccTiffDump --ifd 509 /mnt/f/spectral/mitosis.tif
```

Use a new output parent for each sweep. The selected IFD's sample count sets
the band count; the loop does not expand ImageJ C/Z/T axes:

```sh
bands_root=$(mktemp -d /tmp/iccdev-specsep-spectral.XXXXXX)
for t in /mnt/f/spectral/*.tif; do [ -f "$t" ] || continue; printf 'input=%s\n' "$t"; iccSpecSepToTiff --split "$t" "$bands_root/${t##*/}"; printf 'exit=%s\n' "$?"; done
iccSpecSepToTiff --split --ifd 509 /mnt/f/spectral/mitosis.tif "$bands_root/mitosis-ifd509"
```

The sweep succeeds for 13 inputs. `FluorescentCells.tif` rejects palette
photometric data before creating its output directory. Some ImageJ files
cause libtiff warnings for private tags 50838 and 50839; an exit status of
zero with the expected bands remains a successful extraction. The band TIFFs
do not retain the source ImageJ stack description or private metadata.

To extract the entire 510-IFD `mitosis` main chain in one command, or only
its final two IFDs, use separate fresh destinations:

```sh
iccSpecSepToTiff --split --all-ifds /mnt/f/spectral/mitosis.tif "$bands_root/mitosis-all"
iccSpecSepToTiff --split --ifd-range 508:509 /mnt/f/spectral/mitosis.tif "$bands_root/mitosis-last-two"
iccTiffDump "$bands_root/mitosis-all/ifd_0509/band_1"
```

The all-IFD run produced 510 numbered child directories and 510 band files.
The first and last outputs matched their source IFDs in decoded pixels.
The range selects IFD indices, not ImageJ channels; `mitosis` describes two
channels, five slices, and 51 frames in its ImageJ metadata.

These commands rebuild the three RGB IFD-0 images from their stored R, G,
and B bands. No colour conversion occurs:

```sh
iccSpecSepToTiff --photometric rgb "$bands_root/lena-ifd0-rgb.tif" 0 0 "$bands_root/lena-std.tif/band_" 1 3 1
iccSpecSepToTiff --photometric rgb "$bands_root/hela-ifd0-rgb.tif" 0 0 "$bands_root/hela-cells.tif/band_" 1 3 1
iccSpecSepToTiff --photometric rgb "$bands_root/flybrain-ifd0-rgb.tif" 0 0 "$bands_root/flybrain.tif/band_" 1 3 1
```

For 2D IFDs, `tiffcmp -t` checks decoded pixels without requiring matching
tags; it may still print tag differences. Use `tiffcp` to isolate one page
before comparing a multi-IFD source with a single-IFD output. For example:

```sh
tiffcmp -t /mnt/f/spectral/m51.tif "$bands_root/m51.tif/band_1"
tiffcp /mnt/f/spectral/mitosis.tif,0 "$bands_root/mitosis-ifd0-source.tif"
tiffcmp -t "$bands_root/mitosis-ifd0-source.tif" "$bands_root/mitosis-all/ifd_0000/band_1"
tiffcp /mnt/f/spectral/mitosis.tif,509 "$bands_root/mitosis-ifd509-source.tif"
tiffcmp -t "$bands_root/mitosis-ifd509-source.tif" "$bands_root/mitosis-ifd509/band_1"
tiffcmp -t "$bands_root/mitosis-ifd509-source.tif" "$bands_root/mitosis-all/ifd_0509/band_1"
tiffcp /mnt/f/spectral/flybrain.tif,0 "$bands_root/flybrain-ifd0-source.tif"
tiffcmp -t "$bands_root/flybrain-ifd0-source.tif" "$bands_root/flybrain-ifd0-rgb.tif"
```

These comparisons passed for all ten grayscale IFD-0 bands, the selected
`mitosis` IFD 509 band, and the three RGB IFD-0 reassemblies. They establish
pixel equality for the selected 2D IFDs, not whole-stack equivalence or
metadata equality. `flybrain.tif` has a positive fractional X/Y resolution
with `ResolutionUnit=None`; assembly preserves it subject to TIFF
floating-point and RATIONAL rounding.

### Portable Spectral TIFF corpus

`Testing/Spectral/` contains small, repository-owned TIFF fixtures for RGB
extra samples, signed and floating-point values, orientation, BigTIFF,
separate planes, tiled volumes, multi-IFD publication, and malformed-input
rejection. Its two text files contain direct one-line CLI checks that each
exit 0. Their paths are relative to a scratch `Testing/` directory that holds
symbolic links to `Testing/Spectral`, `Testing/hybrid` and `.github`, so they
cannot be run from the repository root. Follow the scratch recipe in
`Testing/Spectral/README.md`: it runs the dump list first, because that list
extracts the ICC profiles used by assembly lines in the second list, and each
run needs a new scratch directory.

For individual checks from the repository root, these examples select a
two-page range and separate the stored samples of a three-slice tiled RGBA
volume; each destination must not exist:

```sh
export ICCDEV_SPECTRAL_OUT="$(mktemp -d /tmp/iccdev-spectral-one.XXXXXX)"
iccSpecSepToTiff --split --ifd-range 1:2 Testing/Spectral/ifd/mixed-three-ifds.tif "$ICCDEV_SPECTRAL_OUT/mixed-last-two"
iccSpecSepToTiff --split Testing/Spectral/volume/rgba-lzw-predictor2-z2.tif "$ICCDEV_SPECTRAL_OUT/rgba-volume"
iccTiffDump "$ICCDEV_SPECTRAL_OUT/rgba-volume/band_4"
```

The corpus also references the existing 81-band cow and ten spectral planes
without copying them. The local `/mnt/f/spectral` ImageJ files are not
required for its CLI checks.

## Assemble numbered TIFFs

Use `-h` or `--help` for the command syntax and `--version` for the build and
linked libtiff runtime version. Both exit with status 0 and print to standard output. Running without
arguments, or with an incomplete or over-long command, names the problem and
prints the syntax to standard error, then exits with status 1. An assembly is
the normalized `argc=8` without a profile or `argc=9` with one:

Optional `--ifd N`, `--tiles WIDTH HEIGHT`, `--bigtiff`,
`--photometric rgb`, and repeatable
`--extra-sample unspecified|associated-alpha|unassociated-alpha` switches are
removed from any argument position before the positional arguments below are
parsed.
`--photometric` may appear once and accepts only `rgb`; each `--extra-sample`
consumes one of the three listed type names.
Tile dimensions must be positive
multiples of 16. Without these switches, output stays classic stripped TIFF.
`--ifd` takes a zero-based main-chain index from 0 through 4095 and selects
that same directory in every separation input; the default is 0. It may appear
before or after the positional arguments. A duplicate, malformed, or unavailable
index is an error. Use `--` to end option parsing when a positional path
begins with `--`; later tokens are literal positional arguments.

```sh
iccSpecSepToTiff --tiles 256 256 --bigtiff out.tif 1 1 .github/ci/test-data/spectral/spec_ 1 10 1
iccSpecSepToTiff --photometric rgb rgb-unprofiled.tif 0 0 .github/ci/test-data/issue-3144-specsep-rgb/rgb_ 1 3 1
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha rgba.tif 0 0 rgba_ 1 4 1
```

The last command expects existing single-channel `rgba_1` through `rgba_4`
files containing R, G, B, and unassociated alpha values in that order.

| `argv` | Name | Meaning |
| --- | --- | --- |
| `argv[0]` | program | Path or name used to invoke `iccSpecSepToTiff` |
| `argv[1]` | output | TIFF file to create |
| `argv[2]` | compress | `0` for none or `1` for LZW |
| `argv[3]` | sep | `0` for interleaved or `1` for separate planes |
| `argv[4]` | infile_prefix | Literal input filename prefix |
| `argv[5]` | start | First channel number |
| `argv[6]` | end | Last channel number, inclusive |
| `argv[7]` | incr | Nonzero channel increment |
| `argv[8]` | profile | Optional ICC profile to validate and embed |

The fourth argument is a literal filename prefix. `iccSpecSepToTiff` appends the
channel number to that prefix, so `spec_` with `start=1` opens `spec_1`, then
`spec_2`, and so on. It is not a `printf` format string.

`compress` and `sep` must be literal boolean values (`0` or `1`). `start`,
`end`, and `incr` must be plain decimal integers with an optional leading minus
sign only; whitespace, `+`, `NaN`, floats, hex, and out-of-range values are
rejected. The channel range must be exact: repeatedly adding `incr` to `start`
must land on `end`.
When the optional profile argument is provided, the profile file must be
readable, non-empty, parse as ICC, pass ICC validation without non-compliance,
and match the output colour-channel count:

- By default, the profile's A-side data colour-space sample count must equal
  the generated TIFF `SamplesPerPixel`. With explicit `--photometric rgb`,
  the profile, if supplied, must have an RGB data space describing the three
  colour samples; trailing `ExtraSamples` are not ICC colour channels. The
  profile's spectral PCS describes a connection space, not TIFF samples.
- DeviceLink and Abstract profiles cannot be embedded in images (ICC.1:2022
  8.6 and 8.8; ICC.2:2023 8.6 and 8.9) and are rejected. MultiplexLink and
  MultiplexVisualization profiles shall not be embedded either (ICC.2:2023
  8.12 and 8.13) and carry a zero data colour space signature (ICC.2:2023
  7.2.8), so they cannot match TIFF samples. Neither specification bars
  NamedColor profiles from images, but they list named colours rather than
  describing raster pixel values, so this tool rejects them as a policy
  choice.

The command fails before creating output when these checks fail. This prevents
TIFF files from carrying mislabeled `ICC Profile` tag data or profiles that
cannot describe the image samples. Diagnostics for every rejection go to
standard error; the accepted-profile line and the conversion summary go to
standard output. Graceful conversion failures, mixed help/version requests,
and unknown long options exit with status 1. Success, standalone help, and
version exit 0.
The assembly summary names the output photometric interpretation and
`ExtraSamples` count. Explicit RGB also names the first eight declared extra
sample types; inspect the output with `iccTiffDump` for the complete tag.

```sh
iccSpecSepToTiff --help
iccSpecSepToTiff --version
```

Example:

```sh
iccSpecSepToTiff out.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1
```

The checked-in CI spectral fixtures are intentionally tiny and may appear very
small in image viewers. For manual display review, use the larger
`.github/ci/test-data/specsep-harvest/gray300/spec_` sequence or create larger
single-channel TIFF inputs.

### Optional PNG preview sidecars

Keep the iccDEV CLI workflow explicit: the `iccSpecSepToTiff` example above
creates `out.tif`, and `iccTiffDump out.tif` inspects its TIFF/ICC metadata.
The preview helper below is only a display aid after the TIFF is complete.

For a high-channel TIFF that an image viewer cannot display, the standalone
Python helper can write an illustrative RGB PNG, a grayscale PNG for every
sample, and a JSON receipt. From the repository root, this example uses the
checked-in 81-sample cow TIFF; the same command accepts an 81-sample
`iccSpecSepToTiff` output:

```sh
python3 .github/scripts/spectral-tiff-preview.py Testing/hybrid/Data/smCows380_5_780.tif cow-preview.png --rgb-bands 54,34,14 --start-nm 380 --step-nm 5 --gamma 0.55 --bands-dir cow-png-bands --metadata-json cow-preview.json
```

The optional helper needs Python `numpy`, `tifffile`, `Pillow`, and `imagecodecs`
for LZW input. The three zero-based RGB indexes are required; this example maps
samples 54/34/14 to the display's R/G/B slots. `--start-nm` and `--step-nm`
must be supplied together and label the receipt from caller knowledge; the
helper does not infer wavelengths from filenames, TIFF tags, or an ICC profile.
It scales unsigned samples linearly over their full dtype range (floats use
`[0,1]`, clipped), then applies the stated display gamma to every preview.
The source TIFF and its ICC profile are not modified or copied into the PNGs.
The RGB projection is false colour, not an ICC colour transform. For a
profile-managed rendering, use [iccApplyProfiles](../IccApplyProfiles/Readme.md)
with a compatible spectral-to-display profile chain.

## Assembly input and output notes

- Stripped and tiled single-channel inputs may be combined. The legacy tiled
  assembly path supports 8-bit unsigned, 16-bit unsigned, and 32-bit float
  samples; explicit RGB also accepts signed integers and the wider canonical
  byte-aligned formats described below. Interleaved
  and separated output preserve every spectral sample; edge-tile padding is zero.
  By default, all concurrently open tiled inputs share a tile-buffer budget with
  no policy cap below the 32-bit buffer interface. Each input is charged the
  bytes its reader retains: one decoded tile band, or, for a volume with
  `TileDepth` greater than 1, the cached tile rows of its depth group. For a
  stable input path, the next input is rejected before its tile buffer is
  allocated if it would exceed the remaining budget. If a path changes between
  metadata and pixel opens, the post-open layout check rejects the changed
  input, but transient allocation may occur first. The output tile band has a
  separate budget with the same default; row and stripped-input buffers are
  outside these tile-buffer limits. Set
  `ICCDEV_TIFF_MAX_DECODE_MIB` to an integer from 1 through 4095 to apply a
  smaller shared-input and per-output containment budget; for example, use
  `ICCDEV_TIFF_MAX_DECODE_MIB=256` for 256 MiB. These are not total-process
  memory guarantees or limits on file size, total pixels, total decoded image
  bytes, or embedded ICC profile size. Leave headroom for row buffers, profile
  parsing, libtiff, and other process allocations when selecting the value.
- Each input's main IFD chain is inventoried without decoding pixels, up to
  4096 directories. A malformed chain, an over-limit chain, or an input missing
  the selected `--ifd` fails before output creation. Only the selected main IFD
  supplies pixels, resolution metadata, and format checks. Other main IFDs and
  SubIFDs are not transformed or copied into the one-IFD output. Warnings on
  standard error summarize inputs with ignored main IFDs and SubIFDs linked
  from selected directories; SubIFD offsets are not followed.
- Tiled output preserves the selected photometric and extra-sample policy, profile
  checks, resolution metadata, and partial-output cleanup. It does not generate
  pyramids or vendor-specific SVS files.

- Input TIFFs must have identical width, height, `ImageDepth`, `Orientation`,
  resolution, resolution unit, sample format, photometric interpretation, and
  `BitsPerSample`. The unit is
  part of the resolution: 300 pixels/inch and 300 pixels/cm are the same two
  numbers describing images of different physical size.
- The output carries the inputs' `ResolutionUnit`, `XResolution`, and
  `YResolution`. An absent or non-positive resolution becomes 96 when the
  input is read. Positive fractional resolutions are retained, subject to
  libtiff floating-point and TIFF RATIONAL rounding.
- `start`, `end`, and `incr` select filename suffixes; they are not wavelength
  values. The TIFF container records neither wavelengths, units, bandwidths,
  nor channel names. A compatible embedded spectral ICC profile can provide
  colour semantics to applications that support ICC.2, but it does not make
  filename suffixes into wavelength metadata.
- Each input TIFF must have exactly one sample per pixel.
- Photometric interpretation must be `MINISBLACK` or `MINISWHITE`; palette,
  RGB, separated/ink-set images (including CMYK), and unknown photometrics are
  rejected. Floating-point
  `MINISWHITE` is rejected because the bytewise inversion it needs is not a
  valid numeric conversion for IEEE floating-point samples.
- `BitsPerSample` must be byte-aligned. Uncompressed output supports any
  byte-aligned sample size accepted by the TIFF helper. Legacy LZW output is
  limited to 8-, 16-, or 32-bit samples; explicit RGB also supports 64-bit
  LZW output.
- `--photometric rgb` writes an RGB TIFF from MinIsBlack R/G/B input planes
  without requiring an ICC profile. It supports unsigned or signed 8-, 16-,
  32-, or 64-bit integers and IEEE 16-, 32-, or 64-bit floats. It rejects
  MinIsWhite and requires each input to have no `ExtraSamples` tag; no input
  inversion or conversion is performed. The output preserves the common
  `SampleFormat`, `BitsPerSample`, `Orientation`, and `ImageDepth`. For a volume,
  output is automatically tiled (16 x 16 by default) and BigTIFF, with
  `TileDepth=1`.
  Each additional band must have one `--extra-sample` declaration, in band
  order after B. `unspecified` writes
  TIFF value 0, `associated-alpha` writes 1, and `unassociated-alpha` writes 2.
  A declaration is valid only with explicit RGB, and at most one extra band
  may be declared as alpha. The tool copies the numeric values unchanged:
  associated-alpha input must already have premultiplied R/G/B values; the option does not
  premultiply or unpremultiply. If an ICC profile is supplied, its A-side data
  space must be RGB and describe the three colour channels, regardless of the
  number of extra samples. Use `iccTiffDump` to extract the source image's ICC
  profile for reassembly; individual grayscale bands do not carry it.
- Without explicit `--photometric rgb`, a matching RGB profile writes three
  RGB samples and a matching CMYK profile writes four Separated samples with
  the TIFF default CMYK ink set. These numbered input bands must already be
  R/G/B or C/M/Y/K in that order; the tool does not convert spectral
  measurements to device colour. For CMYK, larger output sample values mean
  more ink coverage. Legacy integer MinIsWhite inputs are inverted before
  packing. Other band stacks use explicit `ExtraSamples` metadata for every
  sample beyond the first. Each is `EXTRASAMPLE_UNSPECIFIED` (TIFF value 0),
  identifying it as auxiliary spectral data rather than alpha. Very
  high channel-count spectral TIFFs can be valid but may exceed limits in
  display tools such as ImageMagick. Some editors, including Photoshop, expose
  unspecified extras as channels labelled `Alpha 1`, `Alpha 2`, and so on;
  those labels do not make the samples transparency data.
- Embeddable profiles must match the output's colour channels: three for
  explicit RGB, and `SamplesPerPixel` for the legacy inferred output modes.
- TIFF can carry ICC.2 profiles, but applications that do not implement ICC.2
  may not read or apply them. Check target-application support before relying
  on embedded ICC.2 spectral metadata.
- An existing output destination must be a regular non-symlink file. Directories,
  devices, POSIX symlinks, and Windows name-surrogate reparse points are rejected before
  anything is written; a hard link is accepted, being another name for a regular
  file. The tool writes the TIFF in a unique sibling directory, then replaces
  the requested path only after a successful close. A failed create, profile
  embedding, read, write, or close removes only the staged file and leaves an
  existing destination unchanged. A successful replacement of a hard-link
  destination changes that name only; other links to the old file keep their
  original bytes. An output naming an input or profile by file identity is
  refused before staging, and the requested destination is checked again before
  replacement. Abrupt process termination can leave a hidden
  `.iccdev-specsep-*` staging directory; inspect it only after the conversion
  process has stopped. The requested output is not replaced until commit.
  Staging needs write permission in the output's containing directory. An
  otherwise writable existing TIFF there cannot be replaced when that directory
  is nonwritable; the existing TIFF is left unchanged.
  A successful POSIX replacement copies the destination's owner, group, and
  other read/write/execute bits and clears special mode bits. The new file
  can have different ownership, access control lists, or extended attributes.
- A successful conversion reports the accepted profile, if any, followed by the
  output path, dimensions, bit depth, sample count, planar configuration,
  compression, and embedded-profile state. Nothing is written to standard output
  until the output TIFF is complete, so an empty standard output means nothing
  was produced.
- Paths echoed in diagnostics are escaped: control characters and every byte
  outside printable ASCII are rendered as `\xNN`, matching `iccTiffDump`. A
  non-ASCII path therefore appears escaped rather than verbatim.

## Assembly limits

- `start`, `end`, and `incr` are signed 32-bit integers.
- TIFF `SamplesPerPixel` limits the generated image to 65,535 channels.
- TIFF width and height are unsigned 32-bit values. Row-buffer and output-size
  products are checked for `size_t` overflow before allocation.
- Embedded ICC profile data is limited to 4,294,967,295 bytes by the ICC/TIFF
  profile-length field.
- Legacy LZW output supports 8, 16, or 32 bits per sample; explicit RGB also
  supports 64-bit samples.
- All input TIFFs remain open during conversion. The operating system's
  per-process open-file limit can therefore impose a lower practical channel
  cap than the TIFF field.
- Each input main IFD chain is limited to 4096 directories for inventory and
  selection. SubIFDs are not traversed.
- Concurrent tiled inputs share a decoded tile-buffer budget with no policy cap
  below the 32-bit buffer interface by default. Set
  `ICCDEV_TIFF_MAX_DECODE_MIB=256` to apply a 256 MiB containment budget; a
  channel set that exceeds the selected budget fails before output creation.

There is no additional tool-specific cap on image dimensions, total pixels, or
prefix length. Allocation failures and arithmetic overflow fail the conversion
instead of producing a partial output.

## Telemetry

Telemetry is optional and off by default. It is compiled out unless CMake is
configured with `ICCDEV_ENABLE_TELEMETRY=ON`; the QA presets are
`linux-clang-tiff-telemetry-qa` and
`vs2022-clangcl-x64-tiff-telemetry-qa`. Telemetry options are advertised by
`--help` only in telemetry-enabled builds. An OFF build rejects those options
with a diagnostic that names `ICCDEV_ENABLE_TELEMETRY=ON`.

### Split telemetry

Split telemetry covers one selected IFD. `--all-ifds` and `--ifd-range`
reject human/JSONL telemetry and `--telemetry-file`; explicit
`--telemetry=off` is accepted.

Human telemetry writes lifecycle and row-progress events to standard error;
the normal split summary remains on standard output. JSONL writes a new,
exclusive-create receipt. `--telemetry=jsonl` requires `--telemetry-file FILE`,
which cannot alias the input or output directory. These examples use distinct,
new output directories, and the JSONL file must also be new:

```sh
iccSpecSepToTiff --split --telemetry=human Testing/hybrid/Data/smCows380_5_780.tif cow-bands-human
iccSpecSepToTiff --split --telemetry=jsonl --telemetry-file cow-split.jsonl Testing/hybrid/Data/smCows380_5_780.tif cow-bands-jsonl
```

The split event sequence starts with `run_started` and `geometry_ready`, then
emits `progress` after the first completed row and at up to ten later row
milestones. Progress fields are `mode` (`split`), `phase` (`write_bands`),
`completed_rows`, `total_rows`, `completed_band_rows`, `total_band_rows`, and
`percent_rows`. A reported 100% means pixel rows have been written; the
terminal `run_completed` follows band finalization and directory publication.
Handled split conversion failures after telemetry starts emit `run_failed`
with `stage`, `reason`, and completed/total row counts. If writable, a
fallback event after an exception or telemetry-write failure carries `status`,
`stage`, and `reason` (`early_exit`), without row counts. Option parsing or
receipt creation can fail before `run_started` and cannot emit `run_failed`.
The selected IFD, dimensions, sample depth, band count, raw
`input_photometric`, and `input_sample_kind` (`rgb_channels` or `raw_samples`)
appear in `geometry_ready`; the latter two also appear in `run_completed`. A final
receipt write failure can return nonzero after the band directory is published.

### Assembly telemetry

Use `--telemetry=human` for phase and geometry events on standard error, or
`--telemetry=jsonl --telemetry-file receipt.jsonl` for a new, exclusive-create
JSONL receipt. The receipt path must not alias any input, profile, or output.
With a successful telemetry receipt, the normal conversion summary remains
on standard output. A final receipt write failure can return nonzero after
the TIFF is committed and before that summary is printed.

```sh
iccSpecSepToTiff output.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1 --telemetry=human
iccSpecSepToTiff output.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1 --telemetry=jsonl --telemetry-file receipt.jsonl
```

`logical_bytes_read` counts decoded row bytes from successful channel reads;
`logical_bytes_written` counts packed output row bytes accepted by successful
TIFF writes. They describe logical sample payload, not physical disk traffic,
compressed size, TIFF metadata, or filesystem allocation. `channel_rows_read`
counts successful source-row reads across all channels; `rows_written` counts
completed output rows. Phase times aggregate open/profile, read, pack, write,
and finalization work; there are no per-pixel timers. Throughput is null when
the measured read/pack/write interval is zero.
`input_ifd` and `input_ifd_provenance` identify the selected main-chain index
and whether it came from the default or an explicit option. The inventory
fields report the common `input_main_ifd_count` when all inputs agree (otherwise
`null`), its minimum and maximum, the sum `main_ifds_discovered`, the number of
inputs with additional main IFDs, and selected-directory SubIFD references.
`directories_visited` retains its v1 meaning of one selected processing IFD
per input; it does not count the separate metadata-only inventory traversal.
`geometry_ready` adds `photometric_request` (`rgb` or `auto`) and
`declared_extra_sample_count`. `run_completed` adds numeric
`output_photometric` and `extra_sample_count`.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [IccTiffDump](../IccTiffDump/Readme.md)
