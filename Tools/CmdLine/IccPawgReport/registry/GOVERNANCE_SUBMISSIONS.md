# Segment A (governance): signatures to reconcile with registry.color.org

S3 checks both header signatures against a dated copy of the
[ICC Manufacturer Signatures registry](https://registry.color.org/manufacturer-signatures/).
Under [ICC.1:2022](https://github.com/xsscx/research/blob/main/docs/iccDEV/specifications/ICC.1-2022-05.pdf),
section 7.2.12 requires a registered manufacturer signature when used.
Section 7.2.17 recommends a registered creator signature when used.
Both fields must be zero when unused.

## 2026-12-26 refresh

The snapshot contains 281 manufacturer signatures and 181 private tag
ranges. It adds manufacturers `ccox` and `ECO3` and vendor tags `ccai`,
`ricm` and `ECO3`. The [ICC public documentation index](https://www.color.org/privatetag-documentation/)
lists four ICC-owned private tags, `A2S3`, `D2S3`, `ICCP` and `spm3`.
The generator also read 31 [CMM signatures](https://registry.color.org/cmm-signatures/),
including `ECMS` for ECO3 Advanced CMM.

The [ICC tag registry](https://registry.color.org/tag-signatures/) exports
the Sun Microsystems range as `0` through `0000005a`. The generator accepts
this exact range. Review `DOCUMENTED_PRIVATE_TAGS` against the index's tag
rows and run `python3 generate_signature_registry.py` from this directory with
the three CSVs in `_raw/`. `--fetch` downloads them and writes the date to
`_raw/FETCHED_ON`; write it there by hand if you copied the CSVs. The generator
copies it to `snapshot/FETCHED_ON`. Keep the raw exports local. Review any
rejected rows before replacing the snapshot.

## Historical evidence from the 2026-06-20 snapshot

The five signatures below were absent from the June manufacturer registry.
The occurrence counts come from the #1459 run of `iccPawgReport` on 95 ICC
and vendor profiles. The dispositions reflect the 2026-12-26 refresh.

| Signature | Hex | Occurrences | Seen in (examples) | Disposition |
|-----------|-----|-------------|--------------------|-------------|
| `XRCM` | `0x5852434D` | 16 | `CGATS21_CRPC2..7`, `GRACoL2013*`, `SWOP2013C3_CRPC5`, `APTEC_PC1x_*` | **Submit** — creator of the entire ICC CRPC/GRACoL/SWOP/APTEC characterization-profile family; clearly an ICC/X-Rite production signature missing from the public list |
| `ICC ` | `0x49434320` | 23 | `sRGB_D65_colorimetric`, `sRGB_D65_MAT` (and iccDEV regression fixtures) | **Clarify/Register** — the ICC's own reference-profile signature. Registry lists `SICC` and `iccd` for the consortium but not `'ICC '`. Either register `'ICC '` or document the canonical consortium signature |
| `none` | `0x6E6F6E65` | 25 | `AdobeRGB1998`, `ISO22028-2_ROMM-RGB`, `sRGB_v4_ICC_preference_displayclass` | **RULED 2026-07-24 (issue #1472) — not registrable.** The ICC ruled that the specification requires `00h` here, so `'none'` is a producer error rather than a placeholder awaiting registration. S3 still WARNs, and its detail must not describe `'none'` as "not yet" registered |
| `LOGO` | `0x4C4F474F` | 2 | `MCPPiPF5000Glossy` | **Investigate/Submit** — likely Logo/GretagMacbeth-era tooling; confirm owner and submit |
| `ccox` | `0x63636F78` | 1 | (corpus) | **Resolved** in the 2026-12-26 snapshot. Registered to Chris Cox. CHROMiX uses `CMiX`. |

Related CMM-field observations (separate from manufacturer/creator, noted for the
maintainers; tracked in `PERMISSIVENESS_DELTAS.md` §B as an IccProfLib change):

- `APPL` (`0x4150504C`, uppercase) used in the **CMM** field of `SNAP2007`,
  `MCPPiPF5000Glossy` — this is the *platform* signature, not Apple's registered
  CMM `appl` (`0x6170706C`); the profiles appear to misuse the field.
- `appl` (`0x6170706C`, lowercase) appears once as a *manufacturer* — it is in the
  **CMM** registry but not the **Manufacturer** registry.

## Requested ICC actions

1. Register `XRCM` (and confirm its owner — X-Rite production?) so the ICC's own
   published CRPC/GRACoL/SWOP/APTEC profiles validate cleanly.
2. Register or canonically document the `'ICC '` consortium signature.
3. ~~Decide policy on the `'none'` placeholder (sanction vs. recommend zero).~~
   **Answered 2026-07-24 (issue #1472): the specification says `00h`, so `'none'`
   is not registrable and producers should emit the zero signature.**
4. Confirm the owner and registration status of `LOGO`.

## What the code does in the meantime

- S3 accepts `ccox` and warns on the remaining unregistered signatures.
- For `'none'` and `'ICC '` the WARN wording is softened to identify them as known
  conventions rather than suspect/unknown data (per the #1459 review decision).
- No signature is silently accepted; nothing here changes validator strictness.
