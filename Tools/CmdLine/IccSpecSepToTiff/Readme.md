# IccSpecSepToTiff

`--help` starts with the ICC library and linked runtime libtiff versions;
`--version` prints those versions without opening an input.

`iccSpecSepToTiff` combines separate TIFF images for spectral wavelengths into a
single multi-sample TIFF image. It can optionally validate and embed an ICC
profile whose channel model matches the generated TIFF.

## Split a TIFF into bands

Put `--split` first. Use `iccSpecSepToTiff --split --help` to check support.
Choose a new destination each time. An existing file or directory, even an
empty directory, is refused. The directory appears only after every selected
image has been split successfully.

```text
iccSpecSepToTiff --split [--ifd N | --all-ifds | --ifd-range FIRST:LAST] INPUT NEW_DIRECTORY
```

Run the examples from the repository root with the tools on `PATH`.
For your own files, substitute the input TIFF and output paths. Use `--`
before the paths if a name begins with a dash.

### Split and rebuild an 81-band spectral image

```sh
iccSpecSepToTiff --split Testing/hybrid/Data/smCows380_5_780.tif cow-split
iccTiffDump Testing/hybrid/Data/smCows380_5_780.tif cow-source.icc
iccSpecSepToTiff cow-rebuilt.tif 1 0 cow-split/band_ 1 81 1 cow-source.icc
```

The first command writes 81 uncompressed, single-channel TIFFs without
filename extensions. In this image, `cow-split/band_1` holds the 380 nm sample
and `band_81` holds 780 nm. The numbers follow stored sample order. The
wavelengths come from the source profile.

The bands carry no ICC profile. The second command extracts the original
profile and the third embeds it in the rebuilt image. Omit the final profile
argument for unprofiled output. The source may trigger a libtiff warning
about missing `ExtraSamples`. The rebuilt TIFF declares the 80 extra samples
as unspecified. Its sample values and ICC bytes can match the original even
when the TIFF files differ.

### Select pages and rebuild RGBA

TIFF image file directories (IFDs) are numbered from zero. Band numbers
start at one. List the pages, then choose at most one selector per split.
Without a selector the tool reads IFD 0.

```sh
iccTiffDump --list-directories Testing/Spectral/ifd/mixed-three-ifds.tif
iccSpecSepToTiff --split --ifd 0 Testing/Spectral/ifd/mixed-three-ifds.tif rgba
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha rebuilt-rgba.tif 0 0 rgba/band_ 1 4 1
```

Here `rgba/band_1` through `band_4` contain red, green, blue and unassociated
alpha. Use `--photometric rgb` to assemble matching MinIsBlack planes in
that order. An optional RGB profile describes the three colour samples.
Use `iccTiffDump --ifd N input.tif page.icc` to extract a profile from
the same page when present.

Declare each additional plane in order with `--extra-sample` followed by
`unspecified`, `associated-alpha` or `unassociated-alpha`. Only one plane
can be alpha. Choose `associated-alpha` only for already premultiplied
colour values. The tool copies samples without colour or alpha conversion.

```sh
iccSpecSepToTiff --split --ifd-range 1:2 Testing/Spectral/ifd/mixed-three-ifds.tif pages
iccSpecSepToTiff --photometric rgb rebuilt-rgb.tif 0 0 pages/ifd_0002/band_ 1 3 1
iccSpecSepToTiff --split --all-ifds Testing/Spectral/ifd/mixed-three-ifds.tif all-pages
```

The inclusive range creates `pages/ifd_0001/band_1` for the grayscale page
and three bands under `pages/ifd_0002/` for the RGB page. The second command
rebuilds that page as signed 16-bit RGB. The last command splits all three
pages, placing the RGBA bands in `all-pages/ifd_0000/`.

Both selectors follow the main IFD chain (indices 0 through 4095). They skip
SubIFDs and do not interpret ImageJ axes. Telemetry is available for single-IFD
splits only in builds that enable it.

### Supported inputs and assembly changes

- Split accepts MinIsBlack or RGB with 1 to 256 samples per pixel in total.
  RGB requires at least three samples and an `ExtraSamples` entry for each
  additional plane. Strips, tiles and both planar layouts are supported.
- Split and explicit RGB assembly preserve stored pixel order, orientation
  and sample type. They support signed and unsigned 8-, 16-, 32- and 64-bit
  integers and 16-, 32- and 64-bit IEEE floats. Explicit RGB also supports
  64-bit LZW output. Volumes require tiled input. RGB volume output uses
  tiled BigTIFF.
- Assembly rejects NamedColor profiles because they list colours without
  describing the samples in a raster image.
- In versions with `--split`, successful commands return 0 and argument or
  conversion errors return 1. The status 255 examples below describe older
  versions.
- The 256 MiB default described below applies to older builds. In versions
  with `--split`, set `ICCDEV_TIFF_MAX_DECODE_MIB` to a value from 1 to 4095
  to limit decode buffers. Without it the 32-bit buffer limit applies.
  Other process allocations are separate.

## Usage

Use `-h` or `--help` for the command syntax and `--version` for the build and
linked libtiff runtime version. Both exit with status 0 and print to standard output. Running without
arguments, or with an incomplete or over-long command, names the problem and
prints the syntax to standard error, then exits with status 255. A conversion is
the normalized `argc=8` without a profile or `argc=9` with one:

Optional `--ifd N`, `--tiles WIDTH HEIGHT`, and `--bigtiff` switches are removed
from any argument position before the positional arguments below are parsed.
Tile dimensions must be positive
multiples of 16. Without these switches, output stays classic stripped TIFF.
`--ifd` takes a zero-based main-chain index from 0 through 4095 and selects
that same directory in every separation input; the default is 0. It may appear
before or after the positional arguments. A duplicate, malformed, or unavailable
index is an error.

```sh
iccSpecSepToTiff --tiles 256 256 --bigtiff out.tif 1 1 .github/ci/test-data/spectral/spec_ 1 10 1
```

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
and match the output sample count:

- The profile's A-side data colour-space sample count must equal the generated
  TIFF `SamplesPerPixel`. Its spectral PCS describes a connection space, not
  the TIFF samples.
- DeviceLink and Abstract profiles cannot be embedded in images and are
  rejected. MultiplexLink and MultiplexVisualization profiles have no A-side
  data colour space, so they cannot match TIFF samples either.

The command fails before creating output when these checks fail. This prevents
TIFF files from carrying mislabeled `ICC Profile` tag data or profiles that
cannot describe the image samples. Diagnostics for every rejection go to
standard error; the accepted-profile line and the conversion summary go to
standard output. Most legacy conversion failures exit with status 255; mixed
help/version requests and unknown long options now fail with status 1. Exit
status normalization remains planned.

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
python3 .github/scripts/spectral-tiff-preview.py \
  Testing/hybrid/Data/smCows380_5_780.tif cow-preview.png \
  --rgb-bands 54,34,14 --start-nm 380 --step-nm 5 --gamma 0.55 \
  --bands-dir cow-bands --metadata-json cow-preview.json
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

## Input and Output Notes

- Stripped and tiled single-channel inputs may be combined. Tiled input/output
  supports 8-bit unsigned, 16-bit unsigned, and 32-bit float samples. Interleaved
  and separated output preserve every spectral sample; edge-tile padding is zero.
  All concurrently open tiled inputs share a 256 MiB tile-band budget by
  default. For a stable input path, the next input is rejected before its tile
  band is allocated if it would exceed the remaining budget. If a path changes
  between metadata and pixel opens, the post-open layout check rejects the
  changed input, but transient allocation may occur first. The output tile band
  has a separate budget with the same default; row and stripped-input buffers are outside these
  tile-band limits. Set `ICCDEV_TIFF_MAX_DECODE_MIB` to an integer from 1 through
  4095 to opt a trusted large conversion into a larger shared-input and
  per-output budget. These are not total-process memory guarantees or limits on
  file size, total pixels, total decoded image bytes, or embedded ICC profile
  size. Leave headroom for row buffers, profile parsing, libtiff, and other
  process allocations when raising the value.
- Each input's main IFD chain is inventoried without decoding pixels, up to
  4096 directories. A malformed chain, an over-limit chain, or an input missing
  the selected `--ifd` fails before output creation. Only the selected main IFD
  supplies pixels, resolution metadata, and format checks. Other main IFDs and
  SubIFDs are not transformed or copied into the one-IFD output. Warnings on
  standard error summarize inputs with ignored main IFDs and SubIFDs linked
  from selected directories; SubIFD offsets are not followed.
- Tiled output preserves the existing unspecified-extra-sample policy, profile
  checks, resolution metadata, and partial-output cleanup. It does not generate
  pyramids or vendor-specific SVS files.

- Input TIFFs must have identical dimensions, resolution, resolution unit,
  sample format, photometric interpretation, and `BitsPerSample`. The unit is
  part of the resolution: 300 pixels/inch and 300 pixels/cm are the same two
  numbers describing images of different physical size.
- The output carries the inputs' `ResolutionUnit`, and their `XResolution` and
  `YResolution` with them. Two long-standing substitutions can still make the
  output resolution values differ from the input's, both in the unit the input
  declared: an absent or non-positive resolution becomes 96 when the input is
  read, and a resolution below 1 that survives that becomes 72.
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
  byte-aligned sample size accepted by the TIFF helper. LZW compression is
  limited to 8-, 16-, or 32-bit samples.
- A matching RGB profile writes three RGB samples. A matching CMYK profile
  writes four separated samples with the TIFF default CMYK ink set. In these
  cases, the numbered input bands must already be R, G, B or C, M, Y, K in
  that order; the tool does not convert spectral measurements to device colour.
  For CMYK, larger output sample values mean more ink coverage. Integer
  MinIsWhite inputs are inverted before packing. Other
  band stacks use explicit `ExtraSamples` metadata for every sample beyond the
  first. Each is `EXTRASAMPLE_UNSPECIFIED` (TIFF value 0), identifying it as
  auxiliary spectral data rather than associated or unassociated alpha. Very
  high channel-count spectral TIFFs can be valid but may exceed limits in
  display tools such as ImageMagick. Some editors, including Photoshop, expose
  unspecified extras as channels labelled `Alpha 1`, `Alpha 2`, and so on;
  those labels do not make the samples transparency data.
- Embeddable profiles must match the output's data colour-space sample count.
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

## Limits

- `start`, `end`, and `incr` are signed 32-bit integers.
- TIFF `SamplesPerPixel` limits the generated image to 65,535 channels.
- TIFF width and height are unsigned 32-bit values. Row-buffer and output-size
  products are checked for `size_t` overflow before allocation.
- Embedded ICC profile data is limited to 4,294,967,295 bytes by the ICC/TIFF
  profile-length field.
- LZW output supports 8, 16, or 32 bits per sample.
- All input TIFFs remain open during conversion. The operating system's
  per-process open-file limit can therefore impose a lower practical channel
  cap than the TIFF field.
- Each input main IFD chain is limited to 4096 directories for inventory and
  selection. SubIFDs are not traversed.
- Concurrent tiled inputs share a 256 MiB decoded tile-band budget by default.
  A channel set that exceeds it fails before output creation unless a trusted
  run explicitly raises `ICCDEV_TIFF_MAX_DECODE_MIB`.

There is no additional tool-specific cap on image dimensions, total pixels, or
prefix length. Allocation failures and arithmetic overflow fail the conversion
instead of producing a partial output.

## Diagnostic telemetry

Telemetry is optional and off by default. It is compiled out unless CMake is
configured with `ICCDEV_ENABLE_TELEMETRY=ON`; the QA presets are
`linux-clang-tiff-telemetry-qa` and
`vs2022-clangcl-x64-tiff-telemetry-qa`. Telemetry options are advertised by
`--help` only in telemetry-enabled builds.

Use `--telemetry=human` for phase and geometry events on standard error, or
`--telemetry=jsonl --telemetry-file receipt.jsonl` for a new, exclusive-create
JSONL receipt. The receipt path must not alias any input, profile, or output.
Telemetry never changes the normal conversion summary on standard output.

```sh
iccSpecSepToTiff output.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1 --telemetry=human
iccSpecSepToTiff output.tif 0 0 .github/ci/test-data/spectral/spec_ 1 10 1 \
  --telemetry=jsonl --telemetry-file receipt.jsonl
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

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [IccTiffDump](../IccTiffDump/Readme.md)
