#!/usr/bin/env python3
"""Generate IccSignatureRegistry.h from registry.color.org CSV exports.

This is the reproducible source-of-truth generator for the signature tables
that IccPawgReport's S3 assessment validates against. It encodes a *dated
snapshot* of the public ICC registries so the validator does not need live
network access (see issue #1459).

Why a snapshot and not a live query: the registries change extremely slowly
and a live check would impose a network dependency on every report run (and on
CI). Phase P2 (a pluggable live check) is noted as a possible future direction
but deliberately not implemented here.

In scope (per #1459): manufacturer signatures, CMM signatures, and the private
tag-signature ranges. Explicitly OUT of scope and not encoded: the patent
registry, CMYK characterization data, the ICC profile registry, the three
component (RGB) color encoding registry, colorimetry data, and the profile
library.

Privacy: the manufacturer/device CSV exports contain registrant contact PII
(names, emails, phone numbers). Only the (signature, company-name) pair is ever
emitted into the generated header; raw CSVs live under _raw/ and are gitignored.

Usage:
    # refresh the raw CSVs from the live registry, then regenerate:
    python3 generate_signature_registry.py --fetch
    # regenerate from the CSVs already in _raw/ (offline, deterministic):
    python3 generate_signature_registry.py

The generated header and the FETCHED_ON date are committed; rerunning with the
same CSVs is deterministic.

The date comes from _raw/FETCHED_ON, which --fetch writes, or from
snapshot/FETCHED_ON when there is none.

A malformed manufacturer or tag row cannot be encoded. The generator then exits
1 without writing the header and lists the lines of the CSV on stderr.
--allow-skipped writes the header without them and lists the lines in a note.
"""

import argparse
import csv
import datetime
import os
import string
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
RAW = os.path.join(HERE, "_raw")
SNAP = os.path.join(HERE, "snapshot")
OUT = os.path.join(HERE, "..", "IccSignatureRegistry.h")

# Live CSV export endpoints (used only with --fetch).
CSV_URLS = {
    "manufacturer": "https://registry.color.org/manufacturer-signatures/manufacturer-signatures.csv",
    "cmm": "https://registry.color.org/cmm-signatures/cmm-signatures.csv",
    "tag": "https://registry.color.org/tag-signatures/tag-signatures.csv",
}

# Tag rows from https://www.color.org/privatetag-documentation/ for FETCHED_ON.
# Exclude the 'spmd' type. Registration alone says nothing about documentation.
DOCUMENTED_PRIVATE_TAGS = {
    0x41325333,  # A2S3
    0x44325333,  # D2S3
    0x49434350,  # ICCP
    0x73706D33,  # spm3
}


def fetch():
    import urllib.request
    exports = {}
    for key, url in CSV_URLS.items():
        # The registry answers the default Python agent with HTTP 403.
        req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        with urllib.request.urlopen(req, timeout=60) as resp:
            exports[key] = resp.read()
    # Only after the last download, so that the files and the date belong together.
    os.makedirs(RAW, exist_ok=True)
    for key, data in exports.items():
        dst = os.path.join(RAW, key + ".csv")
        with open(dst, "wb") as fh:
            fh.write(data)
        print("fetched %-12s %6d bytes -> %s" % (key, len(data), dst))
    with open(os.path.join(RAW, "FETCHED_ON"), "w", encoding="ascii", newline="\n") as fh:
        fh.write(datetime.date.today().isoformat() + "\n")


def read_csv(name):
    """Return the rows below the header as (line, row), and the malformed lines.

    A missing or extra quote moves the contact columns into another one. Such a row
    has another number of columns than the header, or a line break in a field."""
    path = os.path.join(RAW, name + ".csv")
    rows = []
    malformed = []
    with open(path, encoding="utf-8-sig", newline="") as fh:
        reader = csv.reader(fh, strict=True)
        columns = len(next(reader, []))
        for r in reader:
            if not any(c.strip() for c in r):
                continue
            if len(r) != columns or any("\n" in c or "\r" in c for c in r):
                malformed.append(reader.line_num)
            else:
                rows.append((reader.line_num, r))
    return rows, malformed


def hex8(s):
    """Validate an 8-hex-digit signature field; return int or None.

    Tolerates a trailing 'h' radix marker that appears on some registry rows
    (e.g. the CMM export writes '45584143h')."""
    s = s.strip()
    if len(s) == 9 and s[-1] in "hH":
        s = s[:-1]
    # int() also takes a sign, a 0x prefix and underscores.
    if len(s) != 8 or any(c not in string.hexdigits for c in s):
        return None
    return int(s, 16)


def parse_manufacturers():
    """manufacturer.csv: ID column is 'NAME-HHHHHHHH'; emit (sig, company)."""
    rows, skipped = read_csv("manufacturer")
    out = {}
    for line, r in rows:
        rid = r[0].strip()
        company = (r[1].strip() if len(r) > 1 else "") or "(unnamed registrant)"
        _, _, hexs = rid.rpartition("-")
        v = hex8(hexs)
        if v is None:
            skipped.append(line)
            continue
        # First registrant for a signature wins; duplicates are reported.
        out.setdefault(v, company)
    return out, skipped


def parse_cmms():
    """cmm.csv: columns Vendor, Hex value, ASCII, Date, Description."""
    rows, skipped = read_csv("cmm")
    out = {}
    for line, r in rows:
        v = hex8(r[1]) if len(r) > 1 else None
        if v is None:
            skipped.append(line)
            continue
        vendor = r[0].strip() or "(unnamed)"
        out.setdefault(v, vendor)
    return out, skipped


def parse_tag_ranges():
    """tag.csv: Vendor, Hex value, To hex, ASCII, To ASCII, Date, Tag/Type.

    Include ICC-owned private tags alongside vendor ranges. A blank 'To hex'
    means a single signature (first==last)."""
    rows, skipped = read_csv("tag")
    out = []
    for line, r in rows:
        vendor = r[0].strip()
        first = hex8(r[1]) if len(r) > 1 else None
        # The registry exports the Sun range's lower bound as a single zero.
        if (vendor == "Sun Microsystems" and len(r) > 2 and
                r[1].strip() == "0" and hex8(r[2]) == 0x5A):
            first = 0
        if first is None:
            skipped.append(line)
            continue
        last = hex8(r[2]) if (len(r) > 2 and r[2].strip()) else first
        if last is None or last < first:
            skipped.append(line)
            continue
        if vendor == "ICC" and first not in DOCUMENTED_PRIVATE_TAGS:
            continue  # Keep ICC specification tags out of the private table.
        out.append((first, last, vendor or "(unnamed)"))
    out.sort(key=lambda t: (t[0], t[1]))
    return out, skipped


def c_escape(s):
    """Registry text for a one-line C string."""
    s = "".join(c if c.isprintable() else " " for c in s)
    return s.replace("\\", "\\\\").replace('"', '\\"')


def bsd_license_header():
    with open(os.path.join(REPO_ROOT, "LICENSE.md"), encoding="ascii") as fh:
        license_lines = fh.read().strip().splitlines()

    if not license_lines or license_lines[0] != "Copyright (c) International Color Consortium.":
        raise ValueError("LICENSE.md does not contain the canonical ICC copyright notice")

    lines = [
        "/*",
        " * " + license_lines[0],
        " * SPDX-License-Identifier: BSD-3-Clause",
    ]
    lines.extend(" * " + line if line else " *" for line in license_lines[1:])
    lines.append(" */")
    return lines


def emit(manuf, cmm, ranges, fetched_on, notes):
    lines = bsd_license_header()
    w = lines.append
    w("")
    w("/** @file")
    w("    File:       IccSignatureRegistry.h")
    w("")
    w("    Contains:   Generated snapshot of registry.color.org signature tables")
    w("                used by IccPawgReport's S3 header-signature assessment.")
    w("")
    w("    DO NOT EDIT BY HAND. Regenerate with registry/generate_signature_registry.py.")
    w("    Snapshot of the public ICC registries fetched on %s." % fetched_on)
    w("    See issue #1459 and registry/generate_signature_registry.py for scope and")
    w("    privacy notes (only (signature, company) pairs are encoded; no PII).")
    w("*/")
    w("")
    w("#ifndef ICCPAWG_SIGNATURE_REGISTRY_H")
    w("#define ICCPAWG_SIGNATURE_REGISTRY_H")
    w("")
    w("#include <cstdint>")
    w("")
    w('#define ICCPAWG_REGISTRY_SNAPSHOT_DATE "%s"' % fetched_on)
    w("")
    for n in notes:
        w("/* %s */" % n)
    w("")
    # Manufacturer signatures (exact match) -----------------------------------
    w("/* Manufacturer Signatures registry (registry.color.org/manufacturer-signatures).")
    w("   ICC.1:2022 sections 7.2.12 and 7.2.17 require a registered manufacturer")
    w("   signature and recommend a registered creator signature when used.")
    w("   Both fields must be zero when unused. */")
    w("struct IccManufacturerSig {")
    w("  uint32_t sig;")
    w("  const char *company;")
    w("};")
    w("")
    w("static const IccManufacturerSig kIccManufacturerSignatures[] = {")
    for v in sorted(manuf):
        w('  {0x%08x, "%s"},' % (v, c_escape(manuf[v])))
    w("};")
    w("")
    # CMM signatures ----------------------------------------------------------
    # The cmm dict is still parsed and reported in the run summary / the hand-
    # maintained PERMISSIVENESS_DELTAS.md, but is intentionally NOT emitted as a
    # C++ table: the live S3 CMM check uses IccProfLib GetCmmSigName(), so a
    # second copy here would be a never-referenced static (CodeQL #1474).
    w("/* CMM Signatures registry (registry.color.org/cmm-signatures) is parsed and")
    w("   reported in the run summary / PERMISSIVENESS_DELTAS.md, but is NOT emitted")
    w("   here: the live S3 CMM check uses IccProfLib GetCmmSigName(). */")
    w("")
    # Private tag-signature ranges -------------------------------------------
    w("/* Registered private tag-signature ranges (registry.color.org/tag-signatures,")
    w("   including ICC-owned private tags). Documentation is listed separately")
    w("   at https://www.color.org/privatetag-documentation/. */")
    w("struct IccTagSigRange {")
    w("  uint32_t first;")
    w("  uint32_t last;")
    w("  const char *owner;")
    w("  bool documented = false;")
    w("};")
    w("")
    w("static const IccTagSigRange kIccPrivateTagSigRanges[] = {")
    for first, last, owner in ranges:
        documented = ", true" if first == last and first in DOCUMENTED_PRIVATE_TAGS else ""
        w('  {0x%08x, 0x%08x, "%s"%s},' % (first, last, c_escape(owner), documented))
    w("};")
    w("")
    w("#endif  /* ICCPAWG_SIGNATURE_REGISTRY_H */")
    w("")
    return "\n".join(lines)


def normalize_license_notice():
    with open(OUT, encoding="utf-8") as fh:
        generated = fh.read()

    notice = "\n".join(bsd_license_header()) + "\n\n"
    if generated.startswith(notice):
        return False
    if not generated.startswith("/** @file"):
        raise ValueError("generated registry header has an unexpected prologue")

    with open(OUT, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(notice + generated)
    return True


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--fetch", action="store_true",
                    help="re-download CSVs from registry.color.org before generating")
    ap.add_argument(
        "--normalize-license-notice",
        action="store_true",
        help="add the canonical LICENSE.md notice to the committed generated header",
    )
    ap.add_argument(
        "--allow-skipped",
        action="store_true",
        help="write the header even when malformed rows were skipped; their "
             "lines in the CSV are listed in a note in the header",
    )
    args = ap.parse_args()

    if args.normalize_license_notice:
        if args.fetch:
            ap.error("--fetch cannot be combined with --normalize-license-notice")
        changed = normalize_license_notice()
        print("normalized %s" % os.path.normpath(OUT) if changed else
              "license notice already canonical: %s" % os.path.normpath(OUT))
        return 0

    if args.fetch:
        fetch()

    fetched_on = "unknown"
    fpath = os.path.join(SNAP, "FETCHED_ON")
    raw_date = os.path.join(RAW, "FETCHED_ON")
    date_path = raw_date if os.path.exists(raw_date) else fpath
    if os.path.exists(date_path):
        with open(date_path, encoding="utf-8") as fh:
            text = fh.read().strip()
        try:
            fetched_on = datetime.date.fromisoformat(text).isoformat()
        except ValueError:
            print("error: %s must hold a date such as 2026-12-26; %s was not written."
                  % (date_path, os.path.normpath(OUT)), file=sys.stderr)
            return 1

    try:
        manuf, m_skip = parse_manufacturers()
        cmm, c_skip = parse_cmms()
        ranges, t_skip = parse_tag_ranges()
    except csv.Error as e:
        print("error: a registry CSV cannot be read (%s); %s was not written."
              % (e, os.path.normpath(OUT)), file=sys.stderr)
        return 1

    # An export without any valid row is not a registry, such as an error page.
    if not (manuf and cmm and ranges):
        print("error: a registry CSV has no valid row; %s was not written." % os.path.normpath(OUT),
              file=sys.stderr)
        return 1

    # Line numbers only: a malformed row can hold contact data in any column.
    notes = ["malformed %s rows skipped, by line: %s" % (name, ", ".join(map(str, skip)))
             for name, skip in (("manufacturer", m_skip), ("cmm", c_skip), ("tag", t_skip)) if skip]

    print("manufacturers: %d  cmm: %d  private-tag-ranges: %d"
          % (len(manuf), len(cmm), len(ranges)))

    # A skipped row is a registration missing from the header, and the
    # validator then reports that signature as unregistered.  The generator
    # used to print the skip, record it in a header note and exit 0, so a
    # regeneration could silently drop an entry the committed header had
    # (#3065 item 17: the Sun private-tag range, whose start the registry
    # CSV writes as "0").  Refuse instead, and leave the committed header
    # untouched, unless --allow-skipped says the loss is accepted.
    # The header has no CMM table, so a malformed CMM row loses nothing from it.
    if c_skip:
        print("skipped (malformed), lines of cmm.csv: %s" % c_skip, file=sys.stderr)
    if m_skip or t_skip:
        print("skipped (malformed), lines of manufacturer.csv: %s, tag.csv: %s"
              % (m_skip, t_skip), file=sys.stderr)
        if not args.allow_skipped:
            print("error: %d registry row(s) are malformed and would be "
                  "missing from the header; %s was not written. Correct the rows in "
                  "the registry, or pass --allow-skipped to write the header without them."
                  % (len(m_skip) + len(t_skip), os.path.normpath(OUT)),
                  file=sys.stderr)
            return 1

    header = emit(manuf, cmm, ranges, fetched_on, notes)
    with open(os.path.normpath(OUT), "w", encoding="utf-8") as fh:
        fh.write(header)
    # After the header, so that a refused download keeps the old date.
    if os.path.exists(raw_date):
        with open(fpath, "w", encoding="ascii", newline="\n") as fh:
            fh.write(fetched_on + "\n")

    print("wrote %s" % os.path.normpath(OUT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
