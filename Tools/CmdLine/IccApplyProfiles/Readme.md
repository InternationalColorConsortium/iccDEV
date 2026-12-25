# IccApplyProfiles

`iccApplyProfiles` applies a sequence of ICC/iccMAX profiles to a TIFF image and
writes a destination TIFF image. The destination profile can optionally be
embedded in the output image.

A DeviceLink can transform the pixels. If it is the final profile in the
chain, use `dst_embed_icc = 0` to write the TIFF. An explicit request to embed
the link (`1` or JSON `"dstEmbedIcc": true`) exits before opening the output.
With the JSON option omitted or set to `"sameAsSource"`, the conversion
continues without embedding the link. Both ICC specifications define this
restriction in Section 8.6. [ICC.1:2022](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf) - [ICC.2:2023](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.2-2023.pdf)

For an embedded image profile, TIFF tag 34675 in the image IFD holds the
complete profile as type 7 (`UNDEFINED`), with its size in bytes as the count.
[ICC Technical Note, *Embedding ICC profiles*, TIFF Table 2](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC-Technote-ProfileEmbedding.pdf)

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccApplyProfiles
```

`--version` prints the ICC libraries and linked runtime libtiff version without
opening an image. The same versions appear at the top of the usage banner.

## Packed CPU and GPU conversion

Use the [CPU and GPU build presets](../../../docs/build.md) or set `ICCDEV_LOCAL_PACKED_CPU=ON`
for `--cpu-packed` or `ICCDEV_LOCAL_PACKED_GPU=ON` for `--gpu-packed`.
Windows and native desktop macOS use OpenCL. The Linux/WSL build uses the
NVIDIA CUDA driver and Clang with NVPTX support (default `sm_86`).
With AppleClang and a single `arm64` target, `ICCDEV_ENABLE_APPLE_NEON=ON`
enables eight-output trilinear CLUT interpolation in the CPU library on
macOS, iOS and the iOS simulator. This option defaults to OFF. The iOS
core does not include the desktop packed TIFF tools or OpenCL backend.

From the repository root, with the tools on your PATH, convert the 64 × 64
RGB16 fixture to uncompressed RGB8. This gives the CPU enough pixels to use
all four workers. Apply the same RGB-to-eight-channel DeviceLink on both
backends and compare the output TIFFs with the single-threaded CMM.

```sh
iccFromXml Testing/CLUT/avx2-3d-8-output.xml eight.icc
iccApplyProfiles --quiet --threads 1 Testing/hybrid/Data/art1-small.tiff rgb8.tif 1 0 0 0 0 Testing/sRGB_v4_ICC_preference.icc 1 Testing/sRGB_v4_ICC_preference.icc 1
iccApplyProfiles --quiet --threads 1 rgb8.tif reference.tif 1 0 0 0 0 eight.icc 0
iccApplyProfiles --cpu-packed --threads 4 rgb8.tif cpu.tif 1 0 0 0 0 eight.icc 0
iccApplyProfiles --gpu-packed rgb8.tif gpu.tif 1 0 0 0 0 eight.icc 0
cmp cpu.tif gpu.tif
tiffcmp -t reference.tif cpu.tif
```

For this 64 × 64 fixture the ordinary output uses 16 rows per strip and
the packed outputs use one. Expect `tiffcmp -t` to report the strip layout
difference and no sample differences. On Windows, `fc.exe /b cpu.tif gpu.tif`
compares the packed files. Check stderr for `packed-cpu-all-workers images=1`.
The `threads=4` counter alone reports the configured worker count.

The GPU path accepts top-left, uncompressed, contiguous RGB8 strips without
extra samples and writes uncompressed, contiguous `8CLR` byte strips. Use a
single forward RGB-to-`8CLR` DeviceLink, trilinear interpolation and intent
0 or 1. Its only forward transform must be an `A2B0` multi-process element
tag (`mpet`) containing one 3-to-8 CLUT with equal grid dimensions and
values in [0, 1]. To generate this form with `iccApplyToLink`, select
option 1 (V5) and input range 0 to 1. Option 0 creates a V4 `mAB` tag.
Other ranges can add a curve set that also prevents GPU use.

For a V4 link or another supported CMM chain, `--cpu-packed` can run the
standard transform on the workers selected by `--threads`. The fused CPU
worker also falls back to that transform when the native rounding check
fails. An explicit GPU request fails before opening the destination if
the profile or native arithmetic is incompatible.

The fused CPU worker is compiled only for x86-64 Windows and Linux builds with
SSE2 and without AVX, fast-math, or `ICCDEV_ENABLE_TELEMETRY`. Native MSVC,
macOS, and ARM builds, and telemetry builds, run `--cpu-packed` through the
standard transform on the same workers. Use an ordinary Release build for
`--cpu-packed` throughput.

To reuse a GPU context across images, put 1–256 source/destination pairs
in a JSON file. For example, save this as `pairs.json` in the repository root.
Encode paths in UTF-8. On Windows, the batch entries use Unicode file APIs.
The list filename and profile arguments follow the usual command-line rules.
Paths are relative to the working directory. Give each output a distinct path.

```json
[
  ["docs/Testing/test-data/rgb-4x4-8bit.tif", "gpu-4.tif"],
  ["docs/Testing/test-data/rgb-8x8-8bit.tif", "gpu-8.tif"]
]
```

```sh
iccApplyProfiles --gpu-packed --batch-list pairs.json 1 0 0 0 0 eight.icc 0
```

For this two-image batch, stderr reports `images=2 contexts=1 programs=1 table_uploads=1`.
GPU processing bands adapt to TIFF width. `ICCDEV_GPU_BAND_ROWS` caps
rows per launch from 1 to 4,096. The separate `--dst-strip-rows` option
controls the on-disk layout. `--exportcfg` saves an explicit row count in
`imageFiles.dstStripRows` for replay.

`ICCDEV_GPU_DEVICE` selects a zero-based GPU index. OpenCL counts GPU
devices across platforms in enumeration order. CUDA uses the driver's
visible device indices. By default the first compatible GPU is selected.

Set `ICCDEV_GPU_PHASES=host` for TIFF host timing JSON on stderr, including
ordinary and packed CPU runs. GPU runs also report OpenCL host phases or
CUDA transfer and launch counts. Setting it to `1` additionally requests
OpenCL device timestamps. Leave it unset for throughput measurements.

## TIFF Pixel Encoding

For a standalone spectral TIFF, both `iccApplyProfiles` and `iccSpecSepToTiff`
write a grayscale photometric with one unspecified `ExtraSamples` entry (tag
338, value 0) per band after the first. Six, 36 and 81 bands therefore carry
5, 35 and 80 entries. Tag 338 describes the TIFF layout. The source profile
describes the encoded channels and their order.

For plain `nCLR` output, `iccApplyProfiles` uses MinIsBlack with unspecified
extras. A channel count alone cannot identify printing inks or their order.

For CMYK input with extra samples, a four-channel `nCLR` source selector
is accepted only when you explicitly assign an identity Multiplex
Identification (MID) profile. It must name `Process Cyan`, `Process Magenta`,
`Process Yellow` and `Process Black` in that order.

When a hybrid output profile supplies an RGB parent, the first three samples
form its RGB view. The eight-channel `MultSpectralRGB` example writes RGB
with five unspecified extras. Its spectral transform uses all eight samples.

`iccApplyProfiles` rejects associated alpha (`ExtraSamples` value 1).
Unpremultiply the colour samples before conversion and mark any retained
alpha as unassociated (value 2). It also rejects volume TIFFs (`ImageDepth`
greater than 1) rather than converting only the first slice.

Use the embedded source profile (`-embedded`) or one that describes the same
encoding. For example, the SpectralEncoding ICS six-channel profile takes six
stored values and produces 36 reflectance samples. A Gray profile cannot
replace it, even when the TIFF lists five unspecified extra samples. An older
spectral TIFF missing tag 338 can still be read with its matching profile.
When decoding six channels directly to 36 bands, set destination embedding
to 0 or finish the chain with a profile for the 36-band output.
[SpectralEncoding ICS, §6.2, Table 3](https://github.com/InternationalColorConsortium/ICS-POC/blob/f88f6a7f315e931b15d3c98a5be43098c8798a37/SpectralEncoding/ICS-SpectralEncoding.pdf)

For an **unprofiled** grayscale TIFF with unspecified trailing samples, assign
a profile for the complete band stack, or use `--source-base` with a Gray
profile to process only the first sample. In JSON set `imageFiles.srcBase`
to `true` for that choice. Tag 338 supplies no band names or
wavelengths. When the channel order is undocumented, the caller must know it
to assign a full-band profile.

Stripped and tiled input use the same device-sample encoding. Tiled input
supports 8-bit unsigned, 16-bit unsigned, and 32-bit float samples, interleaved
or in separate planes, with top-left orientation. Partial edge tiles are clipped
to the image dimensions. Subsampled YCbCr strips and tiles are rejected before
pixel processing: convert to full-resolution samples in the device space
expected by the first ICC profile.

Output remains classic stripped TIFF by default. For uncompressed, contiguous
8-bit `8CLR` output, set `imageFiles.dstStripRows` to an integer from 1 to 64.
Multi-row strips are limited to 4 MiB. With `--cpu-packed` or `--gpu-packed`,
`--dst-strip-rows N` overrides the saved row count. Omit `dstStripRows` for
tiled output.

For tiled output, set `dstTileWidth` and `dstTileHeight` in `imageFiles`
to positive multiples of 16. Use `dstBigTiff: true` for BigTIFF.

```json
{
  "srcImageFile": "input.tif",
  "dstImageFile": "output.tif",
  "dstTileWidth": 256,
  "dstTileHeight": 256,
  "dstBigTiff": true
}
```

This is the `imageFiles` block, not a complete profile-chain configuration.
Both tile dimensions default to zero (stripped output); one nonzero dimension
without the other, negative/fractional dimensions, and non-multiples of 16 are
errors. Integral JSON numbers such as `16.0` and `1.6e1` are accepted as 16,
consistent with the JSON Schema. Compression retains the existing NONE/LZW
boolean contract; tiled output does not copy the source codec or pyramid.
Tile-band buffers have no policy cap below the 32-bit buffer interface by
default. Set `ICCDEV_TIFF_MAX_DECODE_MIB` to an integer from 1 through 4095 to
apply a smaller containment budget; for example, use
`ICCDEV_TIFF_MAX_DECODE_MIB=256` for 256 MiB. A band that exceeds the selected
budget fails before the destination is opened, preserving an existing
destination. This is a limit on one decoded strip or tile band, not on TIFF file
size, total pixels, total decoded image bytes, IFD metadata, or the embedded ICC
profile. The setting applies to input decoding and tiled output; allocation or
platform-size failures can still reject a request. It is not a total-process RSS
limit and does not resize the separately bounded row-batch working set or
account for ICC/CMM worker allocations, so leave memory headroom when selecting
it. Padding outside the image is zeroed. Failed conversions discard partial
output.

The first main-chain IFD (index 0) is transformed by default. Use `--ifd N`
before `--cfg` or the positional arguments, or set `imageFiles.srcIfd` to a
zero-based main-chain index from 0 through 4095. `--ifd` overrides the JSON
value. A missing index or an invalid main-chain inventory fails before output
creation. When other main IFDs or selected-IFD SubIFDs exist, the tool warns
on stderr that they will not be copied; telemetry and evidence record the
selected index and the discovered main/SubIFD counts. SubIFDs have their own
offset-based graph and cannot be selected with `--ifd`. ROI, whole-sequence or
pyramid rewriting, orientation normalization and SVS-specific decoding are not
implemented.

`iccApplyProfiles` treats TIFF pixel values as a *device encoding* regardless
of color space or TIFF photometric tag. The rule applies symmetrically on
read and write:

| Pixel format | Decode (read) | Encode (write) |
|--------------|---------------|----------------|
| 8-bit integer | `value = pixel / 255` | `pixel = clamp01(value) * 255` |
| 16-bit integer | `value = pixel / 65535` | `pixel = clamp01(value) * 65535` |
| 32-bit float | `value = pixel` (pass-through) | `pixel = value` (pass-through) |

No bit-bias adjustments are applied - for example, a/b channels of a 16-bit
Lab destination are *not* offset by `0x8000` even when the TIFF
PhotometricInterpretation is `CIELAB` or `ICCLAB`. Consumers of the output
TIFFs should use the *embedded ICC profile* to interpret pixel values,
since that profile (not the photometric tag alone) describes the actual
encoding produced by the final transform.

Any PCS-encoding bridging is the CMM's responsibility: profile xforms whose
PCS endpoint is `Lab` or `XYZ` apply `icLabToPcs` / `icLabFromPcs` (or the
XYZ equivalents) at their own entry/exit, so values entering and leaving
the boundary code here are always in the form the *next* transform stage
or the destination TIFF expects.

Practical consequences:

- A chain ending in a v5 MPE PCC profile that maps standard CIELAB to a
  `[0, 1]` device-Lab encoding (e.g. `L_dev = L*/100`,
  `a_dev = (a*+128)/256`) will produce a 16-bit Lab TIFF where each channel
  is the device-encoded value scaled to `[0, 65535]`. Round-tripping via
  the same profile recovers the original colors.
- A chain ending in a plain Lab PCS output produces values in the CMM's
  internal PCS-Lab encoding (normalized `[0, 1]`). Writing 32-bit float
  passes those through unchanged; writing 16-bit scales them to
  `[0, 65535]`.
- A TIFF whose `PhotometricInterpretation` is `CIELAB` (TIFF spec) without
  an embedded ICC profile cannot be read back to its original colors,
  because the tool does not apply the spec's `+/-128`-biased decoding. Embed
  the ICC profile (set `dstEmbedIcc: true` in the JSON config) so the
  reverse chain can recover the values.

## Inverse-Search Chains (`connect.useSearch`)

Setting `useSearch` to `true` inside the `connect` block builds a
`CIccCmmSearch` instead of the usual forward `CIccCmm`, so an image can be run
through a spectral inverse search rather than a forward profile chain. It is
available in the JSON configuration only; the positional command-line form has
no room for the search-only settings and `--exportcfg` output is unchanged.

```json
{
  "imageFiles": { "srcImageFile": "in.tif", "dstImageFile": "out.tif", "dstEmbedIcc": true },
  "connect":    { "threads": 0, "useSearch": true },
  "searchApply": {
    "profileSequence": [ { "iccFile": "src.icc", "intent": "relative" },
                         { "iccFile": "dst.icc", "intent": "relative" } ],
    "initial":    { "intent": "relative" },
    "pccWeights": [ { "pccFile": "obs2deg.icc",  "weight": 1.0 },
                    { "pccFile": "obs10deg.icc", "weight": 0.5 } ]
  }
}
```

The chain lives in `searchApply`, spelled exactly as `iccApplySearch` spells it
-- `profileSequence`, `initial` and `pccWeights` inside one object -- so the
block moves between the two tools verbatim. There is only ever one place the
chain is written: a top-level `profileSequence` is the forward-mode spelling and
is not consulted under `useSearch`. Naming a `searchApply` block with
`useSearch` off is an error rather than a silent forward run.

`initial` is optional; without it the search starts from the destination
profile itself rather than a seeded starting point.

Rules the tool enforces before building the CMM:

- **2 or 3 profiles.** `CIccCmmSearch` accepts a source, an optional mid, and a
  destination profile. Anything else is rejected by name:
  `useSearch requires 2 or 3 profiles in profileSequence (found N)`.
- **3 profiles require `pccWeights`.** A three-stage search connects
  source->mid and mid->destination through the weighted PCC set, so at least one
  entry is required.

Two further behaviors are worth knowing:

- **Embedded source profile.** An empty first `iccFile` still means "use the ICC
  profile embedded in the source TIFF", exactly as in forward mode.
- **Per-stage `pccFile` is inert.** `CIccCmmSearch::AddXform` discards its `pPcc`
  argument, so a `pccFile` on a chain entry does nothing -- except on the last
  entry, whose `pccFile` is read for the initial-destination chain. The tool
  warns on stderr for the entries where it is ignored. Use `pccWeights` to give
  the search the PCCs it optimises across.

### Threading

`connect.threads` works for a search chain exactly as it does for a forward one.
Each `CIccThreadedCmm` worker gets its own `CIccApplyCmmSearch`, which owns a
private `CIccApplyCmm` for every sub-chain (`m_srcToMidApply`,
`m_dstToMidApply`, `m_pMidToDstApply`), and the per-pixel search carries nothing
between pixels, so strip partitioning is safe and the threaded result is
identical to the scalar one.

Threading matters far more here than for a forward chain, because the per-pixel
cost is orders of magnitude higher -- see below.

Threaded inverse search processes at most 16 rows per call by default. This
lets the tool write completed TIFF rows and report progress before a small image
has finished. Set `ICC_APPLY_PROFILES_BAND_ROWS` to an integer from 1 through 64
to compare batch heights on either Windows or Linux; the memory-based cap still
applies. Forward transforms retain their existing batch size unless this
diagnostic override is set.

### Performance

A search chain is orders of magnitude slower per pixel than a forward chain:
every pixel runs a Nelder-Mead search rather than a fixed sequence of xforms.
Memory grows with both the worker count and the size of `pccWeights`, since each
worker's apply object holds one reverse sub-chain per weighted PCC. Measured on
a 3-profile chain with four weighted PCCs, a search apply costs roughly 0.5 ms
per pixel against about 0.4 us for the equivalent forward chain -- so prefer
`"threads": 0` for anything larger than a test swatch, and expect image-sized
runs to take minutes rather than seconds even then.

For repeatable Release timing on Linux or WSL2, set
`HYBRID_TIMING_CASES=cows-search` when running
`.github/scripts/iccdev-hybrid-applyprofiles-timing.sh`. Use
`HYBRID_TIMING_THREADS=1,4` for a serial/threaded A/B run. The script builds
the search profiles once in a scratch fixture, records elapsed time and a TIFF
SHA-256 for each variant, and fails if their output hashes differ. Its default
`HYBRID_TIMING_THREADS=0,2,4,8` explicitly selects hardware concurrency for
the first variant. Set
`HYBRID_TIMING_BAND_ROWS=2` or another value from 1 through 64 to inspect a
specific row height. For Windows, run the same config with `-threads 1` and
`-threads 4` from `Testing/hybrid`, and compare the output TIFF hashes.

## Resolution

The destination TIFF carries the source's `XResolution`, `YResolution` and
`ResolutionUnit`. The unit tag is always written, so the output states its unit
rather than relying on the reader defaulting an absent tag to inches.

## Headless Operation Receipts

The default command remains data-compatible: image progress is written to
stdout and no additional receipt is created. Configure
`-DICCDEV_ENABLE_TELEMETRY=ON` to build the following reporting options in
any build type, including Release, MinSizeRel, and Debug:

```sh
iccApplyProfiles --verbose --cfg convert.json 2>convert.log
iccApplyProfiles --telemetry=jsonl --telemetry-file run.jsonl \
  --evidence-file receipt.json --quiet --cfg convert.json
```

`--version` writes only the tool and linked-library versions and must be the
only argument. `--verbose` writes a concise start and completion receipt to
stderr; a run that fails after the receipt is armed ends with a `failed` line
instead. `--debug` adds
rate-limited row and pixel progress to stderr. Human receipt lines use UTC
timestamps. `--telemetry MODE` is equivalent to `--telemetry=MODE`; an
unknown mode, a repeated `--telemetry`, `--telemetry-file`, or
`--evidence-file`, or a path beginning with `--` is rejected. Progress includes percentage, elapsed time, measured pixel rate,
estimated remaining and total time, and requested/effective thread context.
`--telemetry-interval-ms N` sets the minimum interval between progress updates;
the default is 1000 ms. Updates occur after a batch completes, so this interval
does not promise an update during a long transform call. `--debug` and
`--telemetry=human` replace the legacy
stdout percentage so one run has one progress view. `--quiet` suppresses normal
progress and human receipts, while preserving errors and the exit code.
For threaded runs, the start receipt distinguishes `requested_threads` from
`effective_threads`; a request of `0` resolves to the runtime worker-pool
size. `effective_threads` is the resolved ceiling, not a count of CPU cores
reserved for the process: each batch may use fewer active tasks, and the OS
schedules them across available logical processors without CPU pinning. The
completion receipt reports elapsed time and
`throughput_pixels_per_second`. JSONL progress records the same values, together
with the rows, pixels, estimated time, execution mode, thread counts, and total
batches per apply. Estimates remain `null` until both elapsed time and completed
work are nonzero; remaining time is zero on the terminal progress event.

For deeper timing, configure `-DICCDEV_ENABLE_APPLY_BATCH_TIMING=ON` and run
with `--debug` to log each batch start, completion, duration, and status.
The batch option defaults to off in every build type and requires telemetry to
be enabled. `-DICCDEV_ENABLE_TELEMETRY=ON` also instruments the library's CLUT and
threaded-CMM counters in `IccSignatureUtils.h`; set `ICC_PERF_STATS_FILE` to
collect them. CLUT call counts remain exact when
`ICC_PERF_CLUT_TIMING_STRIDE` is set to a power of two from 2 through 1024;
elapsed time then uses sampled estimates. The default stride of 1 times every
CLUT call. Keep instrumented and ordinary Release timings separate.

`--telemetry=jsonl` writes an ASCII JSONL sidecar to the path supplied by
`--telemetry-file`; the sidecar must not already exist and must not alias an
input, output, profile, PCC, or configuration path. It uses owner-only POSIX
permissions and does not copy raw argv. It records
`run_started`, `transform_ready`, rate-limited `progress`, `output_closed`,
and exactly one normal terminal event. A failure after the sidecar is created
but before the transform is ready (for example, an unreadable profile) records
only `run_failed`, so the sidecar is never left empty. A process killed by a signal can leave
a partial sidecar and no terminal event; the outer QA runner remains
authoritative for timeout, signal, and sanitizer classification.
`--evidence-file FILE` writes the final JSON receipt after output flush, close,
and successful reopen; the previous `--evidence-json FILE` spelling remains
accepted. It includes the output SHA-256, requested thread
setting, selected execution mode, row-batch policy, and elapsed time. Like a
telemetry sidecar, evidence must be a new non-aliasing path and uses owner-only
POSIX permissions. Neither option writes machine-readable records to stdout or
merges them into raw stderr, so image-producing pipelines and sanitizer
diagnostics stay separable. If a sidecar fails after the TIFF has finalized,
the command returns a failure while preserving the completed TIFF. Pixel or
output-finalization failures still discard partial output.

## Output Destination Safety

The destination must be a regular non-symlink file when it already exists.
Directories, devices, POSIX symlinks, and Windows reparse points are rejected
before libtiff opens the destination. Naming a symlink as the output is
therefore an error rather than a write through to its target; point the tool at
the target path directly.

Two limits are deliberate rather than oversights:

- A **hard** link is accepted. It is another name for the regular file it links
  to, and nothing in the file's metadata distinguishes it from the original.
- The destination is checked and then opened, so a path swapped between those
  two steps is not covered. The check guards against writing through a symlink
  that is already there, not against a race for the path.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Build documentation](../../../docs/build.md)
