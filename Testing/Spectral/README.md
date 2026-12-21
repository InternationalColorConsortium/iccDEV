# Spectral TIFF CLI corpus

These 58 small TIFF images exercise `iccTiffDump` and `iccSpecSepToTiff`
directly. The files in `rgb/`, `numeric/`, `orientation/`, and `volume/`
are synthetic numeric images created during iccDEV SpectralSep QA.
`gray/gradient-u8.tif` and `invalid/palette-u8.tif` were generated with
ImageMagick. The `layout/` and `ifd/` files were made from these images with
libtiff or `tifffile`; `gray/minwhite_1` is an extensionless TIFF with
MinIsWhite photometric data, and `invalid/truncated_1` has an incomplete
pixel strip. Malformed controls in `invalid/` were made by
changing specific fields in the local synthetic TIFFs. Their bytes were
generated independently after reviewing the case ideas in
[xsscx/fuzz](https://github.com/xsscx/fuzz).

| Directory | Distinct paths |
| --- | --- |
| `rgb/` | RGB with alpha, ordered extra samples, embedded ICC profile |
| `bispectral/` | Classic grayscale TIFF with a conformant embedded ICC.2 bi-spectral input profile; XML source and standalone profile |
| `numeric/` | Signed and unsigned integers, IEEE half/single/double floats, LZW |
| `orientation/` | Stored sample order under Orientations 3 and 6 |
| `volume/` | ImageDepth 3, TileDepth 1 or 2, Deflate, LZW Predictor 2, separate planes |
| `layout/` | BigTIFF, big-endian, 2D tiling, separate planes, multiple strips |
| `ifd/` | Mixed-layout and BigTIFF main IFD chains, later-page palette rejection, ImageJ private-tag warnings, SubIFDs, numbered multi-IFD assembly band |
| `metadata/` | JPEG YCbCr subsampling and unknown photometric/compression reporting |
| `ics/` | Eight-channel hybrid TIFF with an embedded profile that fails ICC validation |
| `gray/`, `invalid/` | MinIsBlack/MinIsWhite, float MinIsWhite rejection, palette, malformed TIFF/ICC fields, SampleFormat 4/5/6, non-TIFF controls |

`iccTiffDump.txt` and `iccSpecSepToTiff.txt` contain 63 and 80 one-line CLI
invocations. Run them in that order from the `Testing/` directory. The first list
extracts `rgba.icc`, `adobe.icc`, `gray-bs0004.icc`, and `cow.icc` for assembly
lines in the second list; it also extracts `rgba-evidence.icc` and
`noncompliant.icc`, which only it uses. Each run needs a new output directory
because split never overwrites a published destination; one assembly line deliberately
repeats a successful output to check replacement.
Every command in these coverage lists is expected to exit 0, and each list runs
under `bash -e`, so one failing line stops it. Rejection and failure behavior
belongs in dedicated regression workflows, not coverage runs; see the manual
rejection controls below.
`iccTiffDump` is a metadata inspector, not a TIFF validator: some malformed
inputs still have an exit-zero inspection.

The scratch setup below requires a POSIX shell with `mktemp` and symbolic-link
support. On Windows, run it from WSL or another POSIX-compatible environment.

```sh
iccdev_root="$PWD"
export PATH="$iccdev_root/build-native/Tools/IccTiffDump:$iccdev_root/build-native/Tools/IccSpecSepToTiff:$PATH"
export ICCDEV_SPECTRAL_OUT="$(mktemp -d /tmp/iccdev-spectral-cli.XXXXXX)"
mkdir "$ICCDEV_SPECTRAL_OUT/Testing"
ln -s "$iccdev_root/Testing/Spectral" "$ICCDEV_SPECTRAL_OUT/Testing/Spectral"
ln -s "$iccdev_root/Testing/hybrid" "$ICCDEV_SPECTRAL_OUT/Testing/hybrid"
ln -s "$iccdev_root/.github" "$ICCDEV_SPECTRAL_OUT/.github"
cd "$ICCDEV_SPECTRAL_OUT/Testing"
bash -euo pipefail "$iccdev_root/Testing/Spectral/iccTiffDump.txt"
bash -euo pipefail "$iccdev_root/Testing/Spectral/iccSpecSepToTiff.txt"
```

These command lists use existing checked-in ICC fixtures for the 81-band
spectral cow and ten single-channel planes. The
[ICC ICS sample repository](https://github.com/InternationalColorConsortium/ics)
was reviewed for additional image layouts; the existing cow fixture is
referenced here rather than duplicated. The external wavelength and spectral
catalogs were reviewed as fixture candidates without copying their images.
The lists require no CTest collection.
Coverage percentages must be measured with instrumented binaries and
tool-specific profile pools; see `docs/code-coverage.md`.

The checked-in 81-band cow TIFF has no stored `ExtraSamples` tag, so libtiff
infers 80 extra samples. When this fixture is regenerated, declare 80
unspecified (type 0) extra samples for its MinIsBlack photometric data and
retain a matching 81-channel ICC.2 profile. Keep tag-only revisions to this
large fixture out of the repository until a regenerated fixture is needed.

## Manual rejection controls

These fixtures exist to be rejected, so they stay out of the exit-0 coverage
lists and no automated test runs them. Run each command from the scratch
`Testing/` directory above; every destination must be new. The exit codes were
observed with libtiff 4.7.0, and the reasons paraphrase the diagnostics.

| Fixture | Command | Result |
| --- | --- | --- |
| `invalid/not-tiff.bin` | `iccTiffDump Spectral/invalid/not-tiff.bin` | Exit 1: bad TIFF magic number |
| `invalid/bad_first_ifd_offset_zero_le.tif` | `iccTiffDump Spectral/invalid/bad_first_ifd_offset_zero_le.tif` | Exit 1: cannot open input image |
| `invalid/bad_ifd_entry_count_high.tif` | `iccTiffDump Spectral/invalid/bad_ifd_entry_count_high.tif` | Exit 1: directory count sanity check fails |
| `invalid/icc_bad_magic.tif` | `iccTiffDump Spectral/invalid/icc_bad_magic.tif` | Exit 1: embedded profile cannot be opened; split exits 0 because it never reads the profile |
| `invalid/icc_bad_first_tag_offset_oob.tif` | `iccTiffDump Spectral/invalid/icc_bad_first_tag_offset_oob.tif` | Exit 1: embedded profile cannot be read; split exits 0 |
| `invalid/fluorescent-namedcolor.tif` | `iccTiffDump Spectral/invalid/fluorescent-namedcolor.tif` | Exit 1: the embedded profile violates the ICC specification as a grayscale image profile; split exits 0 |
| `invalid/next-ifd-self-loop.tif` | `iccTiffDump --list-directories Spectral/invalid/next-ifd-self-loop.tif` | Exit 1: the directory chain cannot be inventoried; the plain `iccTiffDump` on it exits 0 |
| `invalid/missing-photo-ifd1.tif` | `iccSpecSepToTiff --split --ifd 1 Spectral/invalid/missing-photo-ifd1.tif miss-photo` | Exit 1: required image metadata is unreadable in IFD 1 |
| `invalid/palette-u8.tif` | `iccSpecSepToTiff --split Spectral/invalid/palette-u8.tif palette-split` | Exit 1: only MinIsBlack or RGB samples are accepted |
| `invalid/float-minwhite_1` | `iccSpecSepToTiff float-minwhite.tif 0 0 Spectral/invalid/float-minwhite_ 1 1 1` | Exit 1: floating-point MinIsWhite cannot be inverted |
| `invalid/valid-devicelink.icc` | `iccSpecSepToTiff devicelink.tif 0 0 Spectral/ifd/gray-two-main-subifd_ 1 1 1 Spectral/invalid/valid-devicelink.icc` | Exit 1: a DeviceLink profile cannot be embedded; no output file |
| `invalid/deflate-tile-adler-fail.tif` | `iccSpecSepToTiff --split Spectral/invalid/deflate-tile-adler-fail.tif adler-split` | Exit 1: Deflate decode error at scanline 0; no directory is published |
| `invalid/depth-tile-later-count-oob.tif` | `iccSpecSepToTiff --split Spectral/invalid/depth-tile-later-count-oob.tif depth-split` | Exit 1: invalid encoded depth tile extent; no output directory |

## Fixture provenance

The Adobe RGB single-pixel TIFF comes from the validated
[xsscx/xnuimagetools](https://github.com/xsscx/xnuimagetools) generated-images
artifact at `a70f42b`. The 257-band, YCbCr JPEG, and BigTIFF multi-IFD images
come from the local 2026-12-07 SpecSep review. `metadata/unknown-tags.tif`
starts from `gray/gradient-u8.tif` with TIFF tags 262 and 259 set to 65534
and 65000 using `tiffset`; Dump reports both values without claiming pixel
decodability. `invalid/next-ifd-self-loop.tif` comes from
[xsscx/fuzz](https://github.com/xsscx/fuzz) commit `a22585d`,
`graphics/spectral/malformed/next_ifd_self_loop.tiff`.
`invalid/fluorescent-namedcolor.tif` embeds
[xsscx/research](https://github.com/xsscx/research) commit `3357803`'s
`test-profiles/FluorescentNamedColor.icc` into `gray/gradient-u8.tif` with
`exiftool`; its NamedColor profile is intentionally not a valid grayscale
image profile.
`invalid/float-minwhite_1` comes from the first band of
`numeric/rgba-f32.tif` after split, with PhotometricInterpretation changed to
MinIsWhite by `tiffset -s 262 0`. Its 32-bit float samples are valid TIFF
data, but assembly rejects the legacy MinIsWhite inversion.
`invalid/missing-photo-ifd1.tif` comes from `ifd/mixed-three-ifds.tif` with
PhotometricInterpretation removed from IFD 1 by `tiffset -d 1 -u 262`.
`invalid/extras-repaired-1px.tif` is a one-pixel crop of
`rgb/rgb-u16-two-extras.tif` with the stored ExtraSamples count reduced
from two to one by `tiffset -s 338 1 0`; libtiff repairs it during inspection.
`invalid/widthmax-2spp.tif` comes from `gray/gradient-u8.tif` with width
4294967295 and two samples per pixel set by `tiffset`. Dump inspects its
metadata without decoding or allocating the declared pixel array.

`bispectral/gray-bs0004.xml` generates `gray-bs0004.icc` byte-for-byte with
`iccFromXml`. The ICC.2 version 5 Input profile has `GRAY` data space, a
spectral-only `bs0004` PCS, reflected and incident two-wavelength ranges,
four spectral white-point values, and a 1-to-4 DToB transform. It has no ICS
subclass: the reviewed spectral-reflectance and hybrid ICS documents specify
`rs` PCS data and no bi-spectral range. `gray-bs0004.tif` is a classic 2-by-2
MinIsBlack TIFF with pixels 0, 64, 128, and 255 and the complete profile in
the single image IFD's ICC tag 34675. `iccDumpProfile -v` reports the profile
valid for version 5.00; `iccTiffDump` extracts identical profile bytes, and
split followed by assembly preserves the decoded pixels. The TIFF has only
image layout and ICC tags, with no image description, software, author, XMP,
EXIF, IPTC, Photoshop, or watermark payload. Its ICC `desc` and `cprt` tags
are required profile metadata, not image watermarks. General TIFF readers may
not implement ICC.2 spectral transforms even though they can read the baseline
grayscale pixels. The conformance checks follow
[ICC.2:2023](https://archive.color.org/specification/ICC.2-2023.pdf) sections 7.2.21-23,
8.2-8.3 and the
[ICC TIFF embedding note](https://archive.color.org/files/technotes/ICC-Technote-ProfileEmbedding.pdf).

The positive TIFF was made with command-line `iccFromXml` and
`iccSpecSepToTiff`, using `tifffile` 2026.6.1 and NumPy for the unmarked
four-pixel source band. From the repository root, with those tools on `PATH`,
this recipe writes into a new scratch directory and checks the regenerated
profile and the embedded copy byte for byte, and the decoded pixels against the
checked-in TIFF:

```sh
bs="$(mktemp -d /tmp/iccdev-bs-repro.XXXXXX)"
iccFromXml Testing/Spectral/bispectral/gray-bs0004.xml "$bs/gray-bs0004.icc"
cmp "$bs/gray-bs0004.icc" Testing/Spectral/bispectral/gray-bs0004.icc
python3 -c 'import numpy as np,tifffile,sys; a=np.array([[0,64],[128,255]],dtype=np.uint8); tifffile.imwrite(sys.argv[1]+"/band_1",a,photometric="minisblack",metadata=None,description=None,software=False,datetime=False,rowsperstrip=1,resolution=(1,1),resolutionunit="none")' "$bs"
iccSpecSepToTiff "$bs/gray-bs0004.tif" 0 0 "$bs/band_" 1 1 1 "$bs/gray-bs0004.icc"
iccTiffDump "$bs/gray-bs0004.tif" "$bs/extracted.icc"
cmp "$bs/extracted.icc" Testing/Spectral/bispectral/gray-bs0004.icc
python3 -c 'import numpy as np,tifffile,sys; a=tifffile.imread(sys.argv[1]); b=tifffile.imread(sys.argv[2]); sys.exit(0 if np.array_equal(a,b) else 1)' "$bs/gray-bs0004.tif" Testing/Spectral/bispectral/gray-bs0004.tif
```

The checked-in TIFF's SHA-256 is
`ab57848e181ee5077196cbcc6422c34d8837a4d8207207e74adfac9e134f7122`. It was
written by the earlier assembly writer, which stored one row per strip
(`Rows/Strip: 1`, 734 bytes). The current writer groups rows into strips of
about 8 KiB, so it stores both rows in one strip and the regenerated file has a
different digest. The recipe therefore compares the profile bytes and the
decoded pixels, which do not depend on the strip layout.

`invalid/deflate-tile-adler-fail.tif` is a separate 184-byte negative input.
Its single 4-by-4 grayscale Deflate tile starts from a valid `tiffcp` output;
only the final byte of its zlib Adler checksum changes from `f9` to `00`.
`tiffdump` reads the one IFD with 12 standard image/tile tags, but pixel
decoding reports `Incomplete decoded TIFF tile`. Split has already opened
staged bands when it encounters the bad tile, then exits without publishing
an output directory. A TIFF with a corrupt compressed stream is intentionally
invalid; this file is not a conformance example. It has no metadata or
watermark embeds.

For this negative, `tiffset -u 297` and `tiffset -u 266` remove the source
PageNumber and FillOrder tags; `tiffcp -t -w 16 -l 16 -c zip` writes the
valid tiled control. Changing byte 32 from `f9` to `00` yields the checked-in
file (SHA-256
`91f18cf901b25166c7ca9f1c95b8eaedff5606f3bf51eb7485f00f9b2d585f9e`).

`invalid/depth-tile-later-count-oob.tif` is a depth-tiled CWE-789 negative
input derived from the valid `volume/rgba-raw-z2.tif` control. Its first tile
band is unchanged and decodes normally. Tile index 2, the first tile in the
next Y band, declares a byte count of `0xfffffff0` even though its offset is
only 8512 in the 33120-byte file. A reader must validate that later extent
against the real file size before allocating its raw-tile buffer. Run the
direct split command above with `ICCDEV_TIFF_MAX_DECODE_MIB=1` to apply
a 1 MiB containment budget. The fixed path reports the invalid extent before
allocating a raw-tile buffer.

Regenerate the fixture with only Python's standard library:

```sh
python3 .github/scripts/generate-specsep-later-tile-fixture.py
```

The expected SHA-256 is
`32ed2f3b29f03f27e4fac5b251308eb3523c11a6cd4f58e0ad1737c4e0424bf9`.

`ifd/gray-two-main-subifd_1` is a 564-byte numbered grayscale band with two
main IFDs and one intentional reduced-resolution SubIFD under IFD 0. The
three images decode independently. Assembly with `--ifd 0` selects the first
main image and warns that the other main IFD and SubIFD are ignored;
`--ifd 1` selects the second. The SubIFD thumbnail is the TIFF feature under
test, not a hidden watermark or private metadata payload. The file has no
text, author, software, ICC, EXIF, XMP, or IPTC tags. It was generated with
`tifffile.TiffWriter` from two 2-by-2 numeric arrays and one 1-by-1 reduced
image, with `metadata=None` and `software=False`.

`invalid/valid-devicelink.icc` is a valid version 5.10 DeviceLink profile
generated by `iccFromXml` from `Testing/CLUT/avx2-3d-8-output.xml`. The
assembly CLI rejects it as an image profile before writing output, as required
for a DeviceLink profile. It is a profile-only negative control, not an
embedded TIFF payload.

`ics/hpwr-ms-cows-8ch-crop32.tif` is a 32-by-32-pixel crop of
[InternationalColorConsortium/ics](https://github.com/InternationalColorConsortium/ics)
`hpwr` commit `3f11295`,
`packages/HybridPrinterWithReflectance/Data/MS_smCows.tif`, made with
`tiffcrop -U px -E t -X 32 -Y 32`. Its eight decoded sample planes and
embedded ICC bytes are preserved; the embedded v4/v5 profile fails ICC
validation, so `iccTiffDump` exits 1 on it. Only its split command, which
exits 0, is in the coverage list. The image stores RGB photometric data with
five trailing ExtraSamples values of 0 (unspecified); TIFF 6.0 defines no
spectral-channel mapping for them. The embedded v4 profile has an RGB data
space and carries a v5.10 ICC.2 profile in its `ICC5` tag whose data space is
`8CLR`, but the
[ICC embedding technical note](https://archive.color.org/files/technotes/Embedding_an_ICC.2_profile_in_an_ICC.1_profile.pdf)
requires an embedded ICC.2 profile to have the same profile class and device
space as the profile that carries it.
See the retained [ICS license](ics/LICENSE.md).
