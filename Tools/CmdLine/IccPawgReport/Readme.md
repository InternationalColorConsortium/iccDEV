# iccPawgReport

`iccPawgReport` provides an ICC Profile Assessment Working Group (PAWG) checklist report for an ICC profile. The report is aligned with the ICC ["Goals for profile assessment"](https://www.color.org/profiles/assessment/index.xalter) checklist. Tool intent is to help reduce security risks and check conformance with the ICC specification, and provide a common profile-quality reporting framework.

## Usage

From PowerShell at the repository root with the documented `repo\msvc` build:

```powershell
$Profile = Join-Path $PWD 'Testing\sRGB_v4_ICC_preference.icc'
& '.\msvc\bin\Release\iccPawgReport.exe' $Profile
& '.\msvc\bin\Release\iccPawgReport.exe' --json $Profile
& '.\msvc\bin\Release\iccPawgReport.exe' --qa-flags --evidence-json $Profile
```

From a Unix shell with the tool on `PATH`:

```bash
iccPawgReport Testing/sRGB_v4_ICC_preference.icc
iccPawgReport --json Testing/sRGB_v4_ICC_preference.icc
iccPawgReport --qa-flags --evidence-json Testing/sRGB_v4_ICC_preference.icc
```

Options:

- `--json` outputs JSON instead of the text report
- `--qa-flags --evidence-json` emits schema-versioned load and validation
  evidence when built with `ICCDEV_ENABLE_QA_FLAGS=ON`

A profile that IccProfLib refuses to parse is still assessed: the raw-byte checks run from the
file contents directly, C1 reports a critical library rejection as `FAIL`, and the remaining
checks that need a parsed profile are reported as `NOT RUN`. The process exits nonzero when
that critical rejection or another checklist failure is present. Embedded ICC5 profiles are
also required to occupy exactly the byte count declared by their ICC.2 profile-size field.
(A `--read` option previously claimed to load such a profile via `ReadIccProfile()`. It could
never do so and was retired in #1977.)

The report prints 32 checklist items:

- `S1` through `S14`: security checks
- `C1` through `C14`: conformance checks
- `Q1` through `Q4`: quality checks

**Indicators:** `PASS`, `WARN`, `FAIL`, `GAP`, `N/A`, and `NOT RUN`.

| Status | Meaning |
|--------|---------|
| `PASS` | The local check completed and no issue was detected. |
| `WARN` | The profile should be reviewed, but the condition is not treated as a hard failure. |
| `FAIL` | The check found a security, structure, or quality failure. |
| `GAP` | The checklist item is relevant, but the local tool could not fully evaluate it. |
| `N/A` | The checklist item does not apply to this profile or profile class. |
| `NOT RUN` | The profile could not be loaded enough to run that check. |

## Checklist coverage

Security checks cover the PAWG goals for channel counts, 128-byte header encoding, registered or zero header signatures, D50 illuminant, PCS rules, tag-table bounds and layout, EOF placement, iccMAX calculator-element cost, private-tag presence, private-tag malware scans, private-tag NOP-sled detection, and DEFLATE-compressed tag (`zut8`/`zxml`/compressed `data`) measurement. S10 reports the ICC.2 total calculator operation count, including sub-calculators. Its 65,536-operation warning threshold is a local assessment heuristic, not an ICC.2 conformance maximum or a replacement for profile-declared `calculatorLimits`.
- Note that malware-signature scans are not implemented

Conformance checks cover tag value encoding, `cprt`/`desc` text encoding, allowed tag types, required tags for profile class, unexpected additional tags, private-tag registration and documentation status, undocumented private-tag identification, profile-class and data-colour-space consistency, header conformance, profile-version/tag consistency, media white point encoding, reserved header bytes, and four-byte tag boundaries.

Quality checks report first and second round-trip CIEDE2000 differences, curve invertibility, transform smoothness metrics, and characterization-data CIEDE2000 differences when the profile contains enough supported data.

The JSON Q1 item includes structured, unrounded sample count, model, first-pass
and second-pass average and maximum CIEDE2000 metrics, and the final verdict.
MATLAB QA compares these fields through `iccdev.qa.audit_pawg_q1`; build and
run `iccPawgReport` directly to inspect its structured JSON output.

## Apple display descriptions

Apple's `dscm` (`altDescriptionMulti`) is a [registered private tag](https://registry.color.org/tag-signatures/).
From `Testing`, run `iccPawgReport Issues/3219/dscm-input.icc`. S11 warns
that `dscm`, `vcgt` and `mmod` are private. C6 accepts all three registrations.
C7 and C8 warn because the [ICC public documentation index](https://www.color.org/privatetag-documentation/)
has no entry for these tags in the 2026-12-26 snapshot.
C5 accepts them. C1 still reports the four locale warnings with their
one-based record numbers and the separate negative red Z value.

Apple's alternate curves (`aarg`, `aagg`, `aabg`) also count as private.
The report checks registration independently of the labels shown by
`iccDumpProfile`. C5 recognizes `ciis` and `vued` as standard optional tags
([ICC.1:2022 §§9.2.21 and 9.2.50](https://www.color.org/specifications/ICC.1-2022-05.pdf)).
For `HAGC`, C3 checks the `hagc` type and C5 checks that the profile is
RGB Input, Display or ColorSpace under the
[HAGC amendment §§1.1–1.2](https://media.color.org/icc1_amendment_headroom_adaptive_gain_curve.pdf#page=2).
These checks do not evaluate gain curves.

## Tag padding by profile version

[ICC.1:2001-04](https://archive.color.org/files/ICC_Minor_Revision_for_Web.pdf)
sections 6.2.2 and 6.2.3 require four-byte tag starts and
exclude padding from the recorded tag size. For v2, S9 accepts EOF at the
last data byte or within its optional final padding. C14 checks aligned
tag starts, and S6 permits undefined padding values.

[ICC.1:2022](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf)
section 7.1.2 requires zero padding through the final four-byte
boundary for v4 profiles. S6 checks those values, and S9 and C14 check
the padded end. These checks retain their v4 requirements when a v2
profile is accepted without final padding.

From the repository root with the built tools on `PATH`, this v2 profile
reports S6, S7, S9 and C14 OK and exits 0.

```sh
iccPawgReport Build/Cmake/Testing/Issues/3254/gray-v2-padding.icc
```

The issue-3254 writer CTests convert a valid v4 gray XML profile with
`iccFromXml` and inspect the resulting bytes independently. The guard checks
aligned offsets, zero inter-tag and final padding, and a one-entry
`curveType` size of 14 bytes. ICC.1:2022 section 10.6, Table 35 defines those
14 data bytes, and section 7.3.5 excludes the two following padding bytes
from the tag-table size.

## Named colour profiles

For v2 and v4 profiles, C9 and C10 treat `nmcl` as the profile class.
The data colour space describes the device coordinates in `ncl2` when
present. For example, `Named/NamedColorV4.icc` uses `CMYK` and four device
coordinates. See [ICC.1:2004-10, Table 15](https://archive.color.org/files/ICC1v42_2006-05.pdf#page=31)
and [section 10.14](https://archive.color.org/files/ICC1v42_2006-05.pdf#page=68).

For v5, C9 and C10 use the data colour spaces in
[ICC.2:2023, Table 15](https://archive.color.org/specification/ICC.2-2023.pdf#page=39).
Device coordinates are optional under
[section 8.10](https://archive.color.org/specification/ICC.2-2023.pdf#page=52).
`Named/NamedColorSilverOverGray.icc` has a zero data colour space and Lab PCS.
Its separate C5 tag assessment is independent of these header checks.

## C4 required tags and chromatic adaptation

C4 checks the tags required for the profile class. The PCS illuminant in
header bytes 68–79 cannot establish which white the measurements used.
S4 and C10 assess the header separately.

* [ICC.1:2001-04 §6.4.11](https://archive.color.org/files/ICC_Minor_Revision_for_Web.pdf#page=40)
  defines `chad` as an optional v2.4 tag.
* [ICC.1:2022 §8.2](https://archive.color.org/specifications/ICC.1-2022-05.pdf#page=40)
  requires `chad` for non-DeviceLink profiles when the adopted white of the
  measurement data differs in chromaticity from the PCS adopted white.
* [ICC.2:2023 §8.2](https://archive.color.org/specification/ICC.2-2023.pdf#page=49)
  does not list `chad` as a common requirement.

For ICC.2 Input, Display, Output and ColorSpace profiles with a colorimetric
PCS, C4 accepts any forward intent in `A2B0`–`A2B3` or `D2B0`–`D2B3`.
Display, Output and ColorSpace also require a reverse transform in `B2A0`–`B2A3` or
`B2D0`–`B2D3` ([§§8.3–8.5 and 8.8](https://archive.color.org/specification/ICC.2-2023.pdf#page=49)).
For example, `Testing/ApplyDataFiles/test-profiles/sRGB_D65_MAT.icc`
uses `A2B1` and `B2A1`. C5 accepts the profile connection condition tags
defined in [§6.3.2](https://archive.color.org/specification/ICC.2-2023.pdf#page=30).

For compatibility with IccProfLib, C4 also accepts an RGB Input or Display
profile with XYZ PCS and all six matrix/TRC tags (`rXYZ`, `gXYZ`, `bXYZ`,
`rTRC`, `gTRC`, `bTRC`). Gray Input, Display and Output profiles can use
`kTRC` with XYZ or Lab PCS. These alternatives can supply both directions.
They do not replace the transform tags in ColorSpace profiles.

When only the spectral PCS is present, `A2B` and `B2A` cannot supply a
transform because they use the colorimetric PCS field
([ICC.2:2023 §7.2.9, Table 16](https://archive.color.org/specification/ICC.2-2023.pdf#page=41)).
C4 then requires at least one of `D2B0`–`D2B3` for the forward direction.
Display, Output and ColorSpace profiles also need at least one of
`B2D0`–`B2D3` for the reverse direction.
For example, `Testing/Spectral/bispectral/gray-bs0004.icc` is an Input
profile with `D2B3`. S5 and C10 recognize its zero colorimetric PCS and
`bs0004` spectral PCS. Section 8.2 requires `swpt` and permits omitting `wtpt`.

For v5 Display and ColorSpace profiles, C4 checks `wtpt` for a colorimetric
PCS and `swpt` for a spectral PCS. C5 accepts the profile connection condition
tags in the Lab D50 examples under `Testing/PCC`. C1 and C3 independently
report malformed or incorrectly typed transforms.
The v4 `A2B0` and `B2A0` requirements still apply to the HDR ColorSpace
profiles in [ICC.1 §8.7.1.2](https://media.color.org/ICC.1_amendment_HDR_Profiles.pdf#page=7).

## Assessing DeviceLinks

Section 8.2 of [ICC.1:2022](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf#page=39)
and [ICC.2:2023](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.2-2023.pdf#page=49)
exempts DeviceLinks from a required media white point. C12 reports `N/A`
when `wtpt` is absent and checks its encoding when present. C4 cites the
class section for the applicable specification. Both editions use section
8.6 for DeviceLinks.

From `Testing` after `CreateAllProfiles.sh` and `RunTests.sh`, compare
`iccPawgReport --json Cube/generated-xclr-in.icc` (v4, with `pseq` and
`clrt`) and `iccPawgReport Display/GrayGSDF.icc` (v5).

| Item | ICC.2:2023 rule | GrayGSDF |
| --- | --- | --- |
| C4 | Section 8.6 requires `desc`, `cprt` and either `A2B0` or `D2B0`. | OK without `pseq` |
| C12 | Section 8.2 exempts DeviceLinks from a required media white point. | N/A when `wtpt` is absent |
| C13 | Table 12 assigns bytes 120–123 to the subclass and reserves 124–127. | OK with subclass `GSDF` and zero reserved bytes |

S4 reports whether the illuminant is D50. For other ICC.2 illuminants,
C10 reports `GAP` when spectral viewing conditions are readable but header
XYZ consistency with their observer and illuminant has not been verified
(section 7.2.18). Existing `FAIL` or `WARN` findings take precedence, and
the detail retains this limitation. A readable tag alone does not establish
that the header conforms.

## Notes
- ICC PAWG checklist is a guide and not an exhaustive list
- Report does not indicate that a profile is suitable for use
- iccMAX profiles can have different conformance requirements
  - iccMAX-specific calculator operation count and cost estimate where applicable
- Private-tag registration defined in source as ICC registry ranges
