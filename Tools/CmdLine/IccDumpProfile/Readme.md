# IccDumpProfile

`iccDumpProfile` prints profile structure, tag contents, and validation output
for ICC and iccMAX profiles.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccDumpProfile
```

`-h` or `--help` anywhere prints the same text and exits 0. `-v`, with its
optional integer, may also stand anywhere, and `ALL` may come before the
profile: `iccDumpProfile ALL profile.icc -v 50`.
With `ALL`, tags that share their data are each written in full. Once that has
repeated 1 MB of text, a repeat only says which tag it is the same as.

Validation messages start with `Warning!`, `Error!`, or `NonCompliant!`. The
overall validation status appears near the `Validation Report` section.
With `-v`, a valid profile or warnings alone return 0. A noncompliant
profile returns 1. Critical errors, including a parse failure, return
`-1` (shell status 255 on Linux). Without `-v`, a successful dump returns
0 and a parse failure returns 1. If the output cannot be written, for
example because the disk is full, all of them return `-3` (253 on Linux).

From `Testing`, run `iccDumpProfile -v 1 Display/GrayGSDF.icc` after profile
generation. This standalone DeviceLink uses D50 (0.9642, 1, 0.8249) and
clears the embedded flag. ICC.2:2023 section 7.2.18 requires a non-D50
illuminant to derive from the observer and illuminant in
`spectralViewingConditionsTag` (`svcn`, section 9.2.111). A missing tag
on a non-D50 v5 DeviceLink yields `NonCompliant!` and exit 1.

Bit 0 of the flags records embedding in a file (section 7.2.13, Table 18).
A top-level DeviceLink with that bit set warrants checking the container.
Section 8.6 prohibits embedding DeviceLinks in images. The bit alone cannot
identify the container, so this diagnostic is a warning.

## Legacy named colours

For [#3281](https://github.com/InternationalColorConsortium/iccDEV/issues/3281),
`iccDumpProfile -v 1 profile.icc` reports inconsistent counts when it can
read the header of a rejected `ncl2` tag. The profile still fails validation.

[ICC.1:2001-04 §6.5.11, Table 57](https://archive.color.org/files/ICC_Minor_Revision_for_Web.pdf#page=62)
places the colour count at byte 12 and the device coordinate count at byte 16.
After the 84-byte header each entry needs 32 bytes for the name, six for
PCS coordinates and two per device coordinate. Zero device coordinates
are allowed.

The IccProfLib reader accepts at most 65,536 colours and 256 device
coordinates per colour. These implementation limits apply even when the
declared tag has room for all entries. When a count exceeds a reader limit
or the declared tag capacity, the diagnostic also reports any difference
between the nonzero device coordinate count and the profile's channel count.
A channel mismatch alone does not cause a read failure.

* The legacy SWOP sample declares four colours and 952 device coordinates
  in a CMYK profile, exceeding the reader's 256-coordinate limit.
  Swapping those counts alone does not establish valid
  names or PCS values.
* The three Hexachrome samples declare four device coordinates in a
  six-channel space. Their payloads average 44 bytes per declared colour.
  At the declared 46-byte stride the two 41,972-byte tags fit only 910
  of 952 entries. The 178,020-byte tag fits 3,868 of 4,044 entries.

The diagnostic uses the declared fields. It does not guess a vendor
encoding or rewrite the profile.

## QA target flag evidence

Builds configured with `-DICCDEV_ENABLE_QA_FLAGS=ON` also accept
`--qa-flags --evidence-json`. This mode is for maintainer QA and CI evidence,
not normal user-facing dump output. It emits one JSON object using schema
`iccdev-qa-evidence/v1`. With `-v`, JSON mode returns 1 for both
`non_compliant` and `critical_error`. Read `validationStatus` for the
verdict and `loaded` for whether the profile could be read. A profile
can load successfully and still have a critical validation error.

```sh
iccDumpProfile --qa-flags --evidence-json --diag -v 100 profile.icc
```

The evidence can include these QA flags:

| Flag | Meaning |
|------|---------|
| `ICCDEV_FLAG_LOAD` | The profile loaded successfully, with load mode, profile size, and profile ID. |
| `ICCDEV_FLAG_VALIDATE` | Validation was requested, with validation status and tag signature/offset/size evidence. |
| `ICCDEV_FLAG_TAG_PAYLOAD` | A private `qaFL` QA tag carried the expected marker and generated nonce when present. |
| `ICCDEV_FLAG_CONTROLLED_PATTERN` | The `qaFL` payload included controlled `0x41` bytes. |

## Vendor signatures and opaque data

For [#3217](https://github.com/InternationalColorConsortium/iccDEV/issues/3217),
use `iccPngDump IMG_0597.png IMG_0597.icc` and then
`iccDumpProfile -v 1 IMG_0597.icc aapy`. The tag contains the bytes
`01 00 00 00` at offset 8, followed by `03 00`. The first four bytes
encode 16777216 in big-endian order. Reversing them gives 1, the binary
flag. The tool displays the payload in hex and preserves the original
word. [ICC.1:2022 §10.7, Table 36](https://www.color.org/specifications/ICC.1-2022-05.pdf)
allows only 0 and 1, so the original tag still fails validation.

The [ICC registry](https://registry.color.org/tag-signatures/) identifies
Apple (`mmod`, `ndin`, `ncpi`, `vcgt`), Adobe (`AS00`) and GretagMacbeth
(`gmps`). Labels for `aapy`, `hdgm` and `vcgp` describe observed private
signatures. A label does not imply registration or a decoder.
In particular, `hdgm` with type `gmap` differs from the ICC
[`HAGC` tag with type `hagc`](https://media.color.org/icc1_amendment_headroom_adaptive_gain_curve.pdf#page=2).
Both payloads remain opaque. XML and JSON use the original signatures and
private containers for these gain maps.

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Testing instructions](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md)
