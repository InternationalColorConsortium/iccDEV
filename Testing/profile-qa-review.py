#!/usr/bin/env python3
# Copyright (c) International Color Consortium.
#
# Redistribution and use in source and binary forms, with or without modification,
# are permitted provided that the following conditions are met:
#
#     1. Redistributions of source code must retain the above copyright notice,
#        this list of conditions and the following disclaimer.
#
#     2. Redistributions in binary form must reproduce the above copyright
#        notice, this list of conditions and the following disclaimer in the
#        documentation and/or other materials provided with the distribution.
#
#     3. Neither the name of International Color Consortium (ICC) nor the names of
#        its contributors may be used to endorse or promote products derived from
#        this software without specific prior written permission.
#
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
# ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
# WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
# DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR
# ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
# (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
# LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
# ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
# (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
# SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

"""Run direct embedded-profile CLI checks with explicit expected verdicts."""

import csv
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile


TESTING = Path(__file__).resolve().parent
HYBRID = TESTING / "hybrid"
XML = TESTING / "Profile" / "Source" / "Xml"
CASES = (
    ("lcd-display", HYBRID / "LCDDisplay.xml", "valid", ""),
    ("cmyk-w-overprint", HYBRID / "CMYK-W_Overprint_Profile.xml", "valid", ""),
    ("multispectral-rgb", HYBRID / "MultSpectralRGB.xml", "noncompliant", "has neither a colorantInfoTag nor a colorantTableTag"),
    ("abstract-child-d2b0", XML / "abstract-child-d2b0.xml", "valid", ""),
    ("abstract-host-d2b0-only", XML / "abstract-host-d2b0-only.xml", "critical", "Critical tag(s) missing"),
    ("clin-swapped", XML / "clin-swapped.xml", "noncompliant", 'Embedded profile channel 1 is colorant "Green"'),
    ("v4-embedded-child", XML / "v4-embedded-child.xml", "critical", "Embedded profile must be ICC.2"),
    ("clin-ordered", XML / "clin-ordered.xml", "valid", ""),
)


def shell_exit(raw):
    # MSVC may expose C++ return -1 as either -1 or unsigned 0xffffffff.
    return 255 if os.name == "nt" and raw in (-1, 0xFFFFFFFF) else raw


def verdict(tool, output, raw):
    if tool == "iccDumpProfile":
        if "Profile has Critical Error(s)" in output:
            return "critical"
        if "Profile violates ICC specification" in output:
            return "noncompliant"
        if "Profile has warning(s)" in output:
            return "warning"
        if "Profile is valid" in output:
            return "valid"
    else:
        if "Error!" in output:
            return "critical"
        if "NonCompliant!" in output:
            return "noncompliant"
        if "Warning!" in output:
            return "warning"
        if raw == 0:
            return "valid"
    return "other"


def main():
    binaries = {name: shutil.which(name) for name in ("iccFromXml", "iccDumpProfile")}
    missing = [name for name, path in binaries.items() if not path]
    if missing:
        print("OTHER: tools not on PATH: " + ", ".join(missing), file=sys.stderr)
        return 2

    report_dir = Path(tempfile.mkdtemp(prefix="iccdev-profile-qa-"))
    report = report_dir / "results.tsv"
    counts = {"PASS": 0, "EXPECTED_REJECTION": 0, "FAIL": 0, "OTHER": 0}
    with report.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream, delimiter="\t")
        writer.writerow(("case", "tool", "expected", "exit", "observed", "result"))
        for name, source, expected, diagnostic in CASES:
            profile = report_dir / (name + ".icc")
            for tool, args in (
                ("iccFromXml", (source, profile)),
                ("iccDumpProfile", ("-v", "1", profile)),
            ):
                command = [binaries[tool], *(str(arg) for arg in args)]
                display = subprocess.list2cmdline(command) if os.name == "nt" else shlex.join(command)
                print("\n$ " + display, flush=True)
                lines = []
                raw = None
                try:
                    with subprocess.Popen(command, cwd=HYBRID, stdout=subprocess.PIPE,
                                          stderr=subprocess.STDOUT, text=True,
                                          errors="replace") as process:
                        for line in process.stdout:
                            print(line, end="", flush=True)
                            lines.append(line)
                        raw = process.wait()
                except OSError as exc:
                    lines.append(str(exc) + "\n")
                    print(lines[-1], end="", flush=True)
                output = "".join(lines)
                (report_dir / f"{name}-{tool}.log").write_text(output, encoding="utf-8")
                observed = verdict(tool, output, raw)
                code = shell_exit(raw)
                if tool == "iccFromXml":
                    expected_exit = 0 if expected == "valid" else 1
                else:
                    expected_exit = 255 if expected == "critical" else 0
                good = (code == expected_exit and observed == expected and
                        (not diagnostic or diagnostic in output) and profile.is_file() and profile.stat().st_size > 0)
                legacy_critical = (tool == "iccDumpProfile" and expected == "critical" and
                                   code == 255 and (raw == 255 or os.name == "nt" and raw in (-1, 0xFFFFFFFF)))
                abnormal = (raw is None or (raw < 0 and os.name != "nt") or
                            (code is not None and (code < 0 or code >= 128) and not legacy_critical))
                if abnormal:
                    result = "OTHER"
                elif not good:
                    result = "FAIL"
                elif expected == "valid":
                    result = "PASS"
                else:
                    result = "EXPECTED_REJECTION"
                counts[result] += 1
                expected_report = f"{expected}: {diagnostic}" if diagnostic else expected
                writer.writerow((name, tool, expected_report, code, observed, result))
                stream.flush()
                print(f"{result}: {name} {tool} exit={code} observed={observed}", flush=True)

    print(f"\nReport: {report}")
    print(" ".join(f"{key}={value}" for key, value in counts.items()))
    return 2 if counts["OTHER"] else 1 if counts["FAIL"] else 0


if __name__ == "__main__":
    sys.exit(main())
