# IccDumpProfile

`iccDumpProfile` prints profile structure, tag contents, and validation output
for ICC and iccMAX profiles.

## Usage

Run without arguments to print the current command syntax and supported options:

```sh
iccDumpProfile
```

Validation messages start with `Warning!`, `Error!`, or `NonCompliant!`. The
overall validation status appears near the `Validation Report` section.

From `Testing`, run `iccDumpProfile -v 1 Display/GrayGSDF.icc` after profile
generation. This standalone DeviceLink uses D50 (0.9642, 1, 0.8249) and
clears the embedded flag. ICC.2:2023 section 7.2.18 requires a non-D50
illuminant to derive from the observer and illuminant in
`spectralViewingConditionsTag` (`svcn`, section 9.2.111). A missing tag
on a non-D50 v5 DeviceLink yields `NonCompliant!` even when the tool exits 0.

Bit 0 of the flags records embedding in a file (section 7.2.13, Table 18).
A top-level DeviceLink with that bit set warrants checking the container.
Section 8.6 prohibits embedding DeviceLinks in images. The bit alone cannot
identify the container, so this diagnostic is a warning.

## QA target flag evidence

Builds configured with `-DICCDEV_ENABLE_QA_FLAGS=ON` also accept
`--qa-flags --evidence-json`. This mode is for maintainer QA and CI evidence,
not normal user-facing dump output. It emits one JSON object using schema
`iccdev-qa-evidence/v1`.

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

## See Also

- [CLI tool reference](../../../docs/tools-cli-reference.md)
- [Testing instructions](https://github.com/InternationalColorConsortium/iccDEV/blob/master/Testing/README.md)
