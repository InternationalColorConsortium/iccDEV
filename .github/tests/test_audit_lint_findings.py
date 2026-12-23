#!/usr/bin/env python3
###############################################################################
# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# This source file is licensed under the BSD 3-Clause "New" or "Revised"
# License used by ICC software projects.
###############################################################################

"""Tests for audit-lint-findings.py."""

from __future__ import annotations

import hashlib
import json
import subprocess
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "audit-lint-findings.py"


class AuditLintFindingsTests(unittest.TestCase):
    def run_audit(
        self,
        reviewed_lines: tuple[int, ...] = (1,),
        change_source: bool = False,
        finding_lines: tuple[int, ...] = (1,),
        report_only: bool = False,
        scope_entries: list[str] | None = None,
        finding_tool: str = "clang-tidy",
        enabled_tools: list[str] | None = None,
        contexts: tuple[str, ...] = (),
        reviewed_contexts: tuple[str, ...] = (),
    ) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "IccProfLib" / "case.cpp"
            source.parent.mkdir(parents=True)
            source_line = "values[index] = 1;"

            def block(label: str) -> str:
                padding = "\n" * 5
                return f"// {label}{padding}{source_line}{padding}"

            content = (source_line + "\n") * max(finding_lines, default=1)
            if contexts:
                content = "".join(block(label) + "\n" for label in contexts)
            source.write_text(content, encoding="ascii")
            digest = hashlib.sha256(source_line.encode("ascii")).hexdigest()

            if finding_tool == "cppcheck":
                checker = "arrayIndexOutOfBounds"
                severity = "error"
            else:
                checker = "clang-analyzer-security.ArrayBound"
                severity = "warning"
            finding = "".join(
                f"{source}:{line}:{column}: {severity}: out of bounds in café [{checker}]\n"
                for column, line in enumerate(finding_lines, 1)
            )

            cppcheck = root / "cppcheck.txt"
            cppcheck.write_text(
                finding if finding_tool == "cppcheck" else "",
                encoding="utf-8",
            )
            clang_tidy = root / "clang-tidy.txt"
            clang_tidy.write_text(
                finding if finding_tool == "clang-tidy" else "",
                encoding="utf-8",
            )
            baseline = root / "baseline.json"
            reviewed = []
            for index, line in enumerate(reviewed_lines):
                reviewed.append(
                    {
                        "tool": finding_tool,
                        "path": "IccProfLib/case.cpp",
                        "line": line,
                        "checker": checker,
                        "source_sha256": digest,
                        "issue": "#test",
                        "rationale": "test baseline",
                    }
                )
                if reviewed_contexts:
                    context = block(reviewed_contexts[index])
                    reviewed[-1]["context_sha256"] = hashlib.sha256(context.encode("ascii")).hexdigest()
            baseline.write_text(json.dumps({"reviewed_findings": reviewed}), encoding="ascii")
            if change_source:
                source.write_text("values[index] = 2;\n", encoding="ascii")

            command = [
                "python3",
                str(SCRIPT),
                "--cppcheck",
                str(cppcheck),
                "--clang-tidy",
                str(clang_tidy),
                "--baseline",
                str(baseline),
                "--repo-root",
                str(root),
                "--output-dir",
                str(root / "out"),
            ]
            if scope_entries is not None:
                scope = root / "scope.txt"
                scope.write_bytes(b"\0".join(item.encode("ascii") for item in scope_entries))
                command.extend(["--scope-files", str(scope)])
            for tool in enabled_tools or []:
                command.extend(["--enabled-tool", tool])
            if report_only:
                command.append("--report-only")

            result = subprocess.run(
                command,
                check=False,
                capture_output=True,
                text=True,
            )
            if result.returncode in (0, 1):
                self.audit = json.loads((root / "out/static-analysis-audit.json").read_text())
                self.summary = (root / "out/static-analysis-audit.txt").read_text(encoding="utf-8")
            return result

    def test_reviewed_finding_passes(self) -> None:
        result = self.run_audit(finding_lines=(1, 1))
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("1 reviewed, 0 unreviewed, 0 stale", result.stdout)

    def test_unreviewed_finding_fails(self) -> None:
        result = self.run_audit(reviewed_lines=())
        self.assertEqual(result.returncode, 1)
        self.assertIn("1 unreviewed", result.stdout)

    def test_changed_source_invalidates_baseline(self) -> None:
        result = self.run_audit(change_source=True)
        self.assertEqual(result.returncode, 1)
        self.assertIn("1 unreviewed, 1 stale", result.stdout)
        self.assertEqual(self.audit["checker_counts"][0]["delta"], 0)

    def test_identical_statements_move_independently(self) -> None:
        result = self.run_audit(
            reviewed_lines=(8, 19), finding_lines=(6, 17),
            contexts=("A", "B"), reviewed_contexts=("B", "A"),
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.audit["moved_count"], 2)
        self.assertEqual([row["baseline_line"] for row in self.audit["accepted"]], [19, 8])
        self.assertIn("ArrayBound: 2 -> 2 (+0)", self.summary)

    def test_different_or_ambiguous_context_does_not_consume_review(self) -> None:
        for contexts in (("B", "A"), ("A", "A")):
            with self.subTest(contexts=contexts):
                result = self.run_audit(
                    reviewed_lines=(6,), finding_lines=(6,), report_only=True,
                    contexts=contexts, reviewed_contexts=("A",),
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn("0 reviewed, 1 unreviewed, 1 stale", result.stdout)

    def test_report_only_preserves_changes_and_exact_matches(self) -> None:
        result = self.run_audit(reviewed_lines=(2,), finding_lines=(1, 2), report_only=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.audit["actionable"][0]["line"], 1)
        self.assertEqual(self.audit["moved_count"], 0)
        self.assertIn("ArrayBound: 1 -> 2 (+1)", self.summary)
        self.assertIn("café", self.summary)
        self.assertIn("[WARN]", result.stderr)

        result = self.run_audit(finding_lines=(), report_only=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.audit["stale_baseline_count"], 1)
        self.assertIn("ArrayBound: 1 -> 0 (-1)", self.summary)

    def test_report_only_rejects_duplicate_baseline(self) -> None:
        result = self.run_audit(reviewed_lines=(1, 1), report_only=True)
        self.assertEqual(result.returncode, 2)
        self.assertIn("duplicate finding identities", result.stderr)

    def test_out_of_scope_baseline_is_not_stale(self) -> None:
        result = self.run_audit(
            finding_lines=(),
            scope_entries=["IccProfLib/other.cpp"],
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("0 reviewed, 0 unreviewed, 0 stale", result.stdout)
        self.assertEqual(self.audit["checker_counts"], [])

    def test_disabled_clang_tidy_baseline_is_not_stale(self) -> None:
        result = self.run_audit(
            finding_lines=(),
            scope_entries=["IccProfLib/case.cpp"],
            enabled_tools=["cppcheck"],
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("0 reviewed, 0 unreviewed, 0 stale", result.stdout)

    def test_enabled_cppcheck_finding_is_audited(self) -> None:
        result = self.run_audit(
            reviewed_lines=(),
            finding_tool="cppcheck",
            enabled_tools=["cppcheck"],
        )
        self.assertEqual(result.returncode, 1)
        self.assertIn("1 unreviewed", result.stdout)


if __name__ == "__main__":
    unittest.main()
