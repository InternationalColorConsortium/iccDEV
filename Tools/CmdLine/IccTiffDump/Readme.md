# IccTiffDump

`iccTiffDump` prints TIFF metadata and embedded ICC profile information.
Use `iccTiffDump --version` to print the ICC library and runtime libtiff
versions without opening an image.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccTiffDump
```

Dump TIFF metadata and embedded ICC profile metadata:

```sh
iccTiffDump image.tif
```

Extract an embedded ICC profile:

```sh
iccTiffDump image.tif embedded.icc
```

Inspection is metadata-only: tiled or stripped storage, unsupported pixel
orientation/sample formats, and an unavailable codec do not require image
decoding or allocation of pixel buffers to inspect/extract ICC metadata.
The tool reports classic TIFF/BigTIFF, storage layout, tile geometry,
orientation, image and tile depth, block count, the TIFF photometric
interpretation returned by libtiff, and codec availability. Codec
availability is not proof of successful pixel decoding.
Orientation is the numeric TIFF value (1 is top-left, 3 is bottom-right).
ImageDepth defaults to 1 when absent. TileDepth is shown for tiled images;
the plain report marks it inapplicable to stripped images, and JSON uses 0
like its existing tile-width and tile-height fields.
The photometric value uses libtiff's `PHOTOMETRIC_*` codes, not `CTiffImg`'s
normalized processing classification. For subsampled YCbCr, the plain
`BytesPerLine` value is a nominal full-resolution row size, not a decoded
block-interleaved storage row.
For an unrecognized photometric code, the plain report prints `Unknown (N)`
with the numeric value returned by libtiff; inventory JSON exposes the same value in
`photometric` and the name `Unknown` in `photometricName`.

For portable direct CLI examples, run `Testing/Spectral/iccTiffDump.txt` from a
scratch `Testing/` directory, using the recipe in `Testing/Spectral/README.md`.
Every line exits 0. It covers classic TIFF and BigTIFF, RGB extra samples,
numeric sample formats, tiled volumes, main IFD selection, directory
inventory, ICC extraction, and exit-zero inspection of malformed inputs. Run it
before `Testing/Spectral/iccSpecSepToTiff.txt`, which reuses the extracted
profiles.

Reports describe **libtiff's interpretation**, not a raw IFD dump or a TIFF
validity verdict. libtiff can supply defaults, ignore invalid or duplicate
tags, and replace malformed byte counts with estimates. For example,
`Wrong "StripByteCounts" field, ignoring and calculating from imagelength`
means the stored counts were not accepted; it does not mean the file was
validated or repaired on disk. Such estimates can also affect tiled input.
Warnings and errors remain on stderr, and the plain report adds their counts
and a metadata caveat. Both JSON forms add `metadataSource: "libtiff"`,
`tiffValidation: "not-performed"`, and `tiffDiagnostics` with `warningCount`
and `errorCount`. These count diagnostic emissions for the invocation, including
directory rereads during inventory, not distinct defects or per-IFD findings.
Zero diagnostics does not establish validity. A successful metadata-only
inspection can still exit 0 with diagnostics; it does not check pixel data.
The selected IFD's stored `ExtraSamples` count and type codes are a reporting
exception: they are read from tag 338 on disk when possible, because libtiff
may repair that tag's working count and values in memory. The stored count is
the number of trailing components; each type code describes one component,
not its pixel value.
Code 0 means unspecified data, 1 associated alpha, and 2 unassociated alpha.
Repeated codes are grouped in the plain report (`0 (Unspecified) x 80` means
80 entries). Unknown codes retain their numeric value. If the stored codes
cannot be read, the report says so.
For an 81-sample MinIsBlack TIFF, 80 unspecified codes describe the trailing
components. A matching 81-channel ICC profile can consume all samples, but
the TIFF tags alone do not define that application-specific mapping.
Presence of tag 338 is also decided from the IFD, so the obsolete Matteing tag
(32995), which libtiff folds into ExtraSamples, is not reported as a stored
tag 338. When tag 338 is absent but libtiff derives extra components, for
example a fourth sample on an RGB image, the plain report prints
`ExtraSamples: not stored; libtiff treats N of M samples as extra components`. When
the raw IFD scan cannot decide, it prints
`tag 338 could not be read from the IFD` and the same count.

Select a zero-based main-chain IFD, or inventory all main-chain directories:

```sh
iccTiffDump --ifd 1 image.tif embedded-ifd1.icc
iccTiffDump --list-directories image.tif
iccTiffDump --evidence-json --list-directories image.tif
```

`--ifd` accepts indexes 0..4095 and defaults to 0. Inventory is limited to 4096
directories and 1,048,576 aggregate SubIFD offsets. It includes each
directory's ICC byte count, sample/storage metadata,
numeric and named photometric interpretation, and SubIFD offsets, and does
not parse/validate profiles or extract files.
Single-directory inspection does not validate the remaining directory chain;
inventory reads every main-chain directory before writing stdout. An
unreadable IFD or missing required field returns an error before any stdout.
The diagnostic names the IFD and, for missing fields, the field.
SubIFD offsets are reported only, not recursively followed or selectable.
Listing cannot be combined with `--ifd` or an extraction destination. Extract
each desired main-chain directory with a separate invocation and destination.
Single-directory inspection reads the stored ExtraSamples count and values
from the selected classic or BigTIFF IFD, not from the first directory.
`--list-directories` reports the sample count and libtiff's effective extra
sample count per directory. Its JSON field is `effectiveExtraSamplesCount`
(`null` when unavailable); it does not list raw ExtraSamples values for each
directory.

The existing `iccdev-qa-evidence/v1` extraction receipt has additive
`directory`, `bigTiff`, `tiled`, `tileWidth`, `tileHeight`, `tileDepth`,
`imageDepth`, and `orientation` fields.
For selected-IFD inspection it also has `extraSamplesTagPresent`,
`effectiveExtraSamplesCount`, `storedExtraSamplesCount`, and
`storedExtraSamplesValues`. `extraSamplesTagPresent` is `true`, `false`, or
`null` when the raw IFD scan could not decide; `null` is not the same as
`false`. `storedExtraSamplesCount` and `storedExtraSamplesValues` are `null`
when unavailable, and a present zero-count tag has an empty values array.
Inventory uses `iccdev-tiff-inventory/v1` with a `directories` array;
its entries also report orientation, image depth, and tile depth.
Metadata reporting does not establish SVS pixel-decoding compatibility or an
ICC inheritance policy across pyramid levels and associated images.

Extraction copies the TIFF ICC profile field byte-for-byte before profile
parsing and validation. This preserves malformed profiles for diagnostics and
does not rewrite tag offsets, padding, or the profile ID. A later parse or
validation failure is still reported with a nonzero exit status, but does not
remove the extracted forensic artifact. Output is written to a sibling
temporary file and atomically renamed only after the complete write succeeds.
Existing regular files may be replaced atomically; device files, directories,
and symbolic links are rejected as extraction destinations.

The `Resolution:` line names the unit libtiff reports -- `pixels per/inch`,
`pixels per/centimeter`, or `(relative, no absolute unit)` for `RESUNIT_NONE`,
where the resolution values fix an aspect ratio and no absolute size exists. The
`Size:` line reports the physical size in inches, converted from centimeters when
needed, and omits it under `RESUNIT_NONE` or an unrecognized unit. An
unrecognized unit is shown numerically on the `Resolution:` line. TIFF defaults
an absent ResolutionUnit to inches; XResolution and YResolution have no default.

The no-argument form is a help/syntax path and exits successfully. `--help`
short-circuits parsing wherever it appears. Other malformed invocations fail:
extra trailing arguments are rejected, missing input
files fail, and export requests fail when the TIFF has no embedded ICC profile.

## Optional telemetry

Telemetry is compiled out by default. Configure `ICCDEV_ENABLE_TELEMETRY=ON`,
or use the composed `linux-clang-tiff-telemetry-qa` or
`vs2022-clangcl-x64-tiff-telemetry-qa` preset, to enable these opt-in diagnostics:

```sh
iccTiffDump --telemetry=human image.tif
iccTiffDump --telemetry=jsonl --telemetry-file run.jsonl image.tif embedded.icc
iccTiffDump --telemetry=jsonl --telemetry-file inventory.jsonl --list-directories image.tif
```

Human events and JSON fields go to stderr; JSONL events go to a separate,
exclusively created file that must not already exist or alias the input or
extraction destination. Telemetry remains off unless requested. Default stdout
and stderr, extraction evidence, and inventory schemas are unchanged; builds
without telemetry reject telemetry options explicitly. `--help` and `-h` also
print help successfully.

Events measure metadata opening, bounded main-chain inventory preflight and
forward traversal, and embedded-profile parsing, tag reading, validation, and
byte-for-byte extraction. Inventory reports each visited IFD's geometry and
aggregates visited IFDs and profile bytes; it never follows SubIFDs. Inspection
reports the selected IFD's dimensions, raw photometric interpretation,
sample/planar and tile layout, classic/BigTIFF container, resolution,
orientation, and profile bytes.
Profile counters count successful embedded-profile phases; extraction bytes
count a completed atomic write, even if later validation fails. The additional
extracted-file parse used by `--evidence-json` has its own duration event.
Decoded pixels and decoded bytes are explicitly zero: no codec is exercised.
Early failures report the last stage and never report successful completion.
A diagnostic-write failure returns status 1 without removing a forensic
extraction artifact or skipping the normal extraction/validation work.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [IccJpegDump](../IccJpegDump/Readme.md)
- [IccPngDump](../IccPngDump/Readme.md)
