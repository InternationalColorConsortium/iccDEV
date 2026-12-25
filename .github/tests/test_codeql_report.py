#!/usr/bin/env python3
###############################################################################
# Copyright (c) 2026 International Color Consortium.
#                 All rights reserved.
#                 https://color.org
#
# This source file is licensed under the BSD 3-Clause "New" or "Revised"
# License used by ICC software projects.
###############################################################################

"""Tests for codeql-report.sh severity, input inventory and finding details."""

from __future__ import annotations

import json
import subprocess
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "codeql-report.sh"


class CodeqlReportTests(unittest.TestCase):
    def run_sarif(self, *documents: dict) -> subprocess.CompletedProcess[str]:
        with tempfile.TemporaryDirectory() as directory:
            paths = []
            for index, document in enumerate(documents):
                path = Path(directory) / f"result-{index}.sarif"
                path.write_text(json.dumps(document), encoding="ascii")
                paths.append(str(path))
            return subprocess.run(
                [str(SCRIPT), *paths],
                check=False,
                capture_output=True,
                text=True,
            )

    def run_report(self, rule_id: str) -> subprocess.CompletedProcess[str]:
        sarif = {
            "version": "2.1.0",
            "runs": [
                {
                    "tool": {
                        "driver": {
                            "name": "CodeQL",
                            "rules": [
                                {
                                    "id": rule_id,
                                    "properties": {
                                        "problem.severity": "warning",
                                        "security-severity": "7.5",
                                        "tags": ["security", "external/cwe/cwe-125"],
                                    },
                                }
                            ],
                        }
                    },
                    "results": [
                        {
                            "ruleId": rule_id,
                            "level": "warning",
                            "message": {"text": "test finding"},
                            "locations": [
                                {
                                    "physicalLocation": {
                                        "artifactLocation": {"uri": "IccProfLib/test.cpp"},
                                        "region": {"startLine": 42},
                                    }
                                }
                            ],
                        }
                    ],
                }
            ],
        }
        return self.run_sarif(sarif)

    def test_rule_defaults_and_explicit_result_level(self) -> None:
        sarif = {
            "version": "2.1.0",
            "runs": [{
                "tool": {"driver": {"name": "CodeQL", "rules": [
                    {"id": "cpp/error", "defaultConfiguration": {"level": "error"}},
                    {"id": "cpp/note", "defaultConfiguration": {"level": "note"}},
                    {"id": "cpp/default"},
                ]}},
                "results": [
                    {"ruleIndex": 0, "message": {"text": "indexed error"}},
                    {"ruleId": "cpp/note", "message": {"text": "named note"}},
                    {"ruleId": "cpp/error", "ruleIndex": 0, "level": "warning",
                     "message": {"text": "explicit warning"}},
                    {"ruleId": "cpp/default", "message": {"text": "default warning"}},
                ],
            }],
        }
        result = self.run_sarif(sarif)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("4 total findings (1 error, 2 warning, 1 note)", result.stdout)
        self.assertIn("ERROR-LEVEL FINDINGS", result.stdout)
        self.assertIn("indexed error", result.stdout)

    def test_successful_zero_finding_inputs_are_listed(self) -> None:
        sarif = {
            "version": "2.1.0",
            "runs": [{
                "tool": {"driver": {"name": "CodeQL"}},
                "invocations": [{"executionSuccessful": True}],
                "results": [],
            }],
        }
        result = self.run_sarif(sarif, sarif)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("SARIF files analyzed: 2", result.stdout)
        self.assertRegex(result.stdout, r"result-0[.]sarif\s+0\n")
        self.assertRegex(result.stdout, r"result-1[.]sarif\s+0\n")
        self.assertIn("[OK] No findings detected.", result.stdout)

    def test_descriptor_reference_uses_its_tool_component(self) -> None:
        driver_guid = "bbbbbbbb-bbbb-4111-8888-bbbbbbbbbbbb"
        sarif = {
            "version": "2.1.0",
            "runs": [{
                "tool": {
                    "driver": {"name": "CodeQL", "guid": driver_guid, "rules": [
                        {"id": "shared/rule", "defaultConfiguration": {"level": "error"}},
                    ]},
                    "extensions": [{"name": "CodeQL", "rules": [
                        {"id": "shared/rule", "defaultConfiguration": {"level": "note"}},
                    ]}],
                },
                "results": [
                    {"rule": {"index": 0}, "message": {"text": "driver error"}},
                    {"ruleId": "shared/rule", "rule": {"index": 0, "toolComponent": {"guid": driver_guid}},
                     "message": {"text": "driver by GUID"}},
                    {"ruleId": "shared/rule", "rule": {"index": 0, "toolComponent": {"name": "CodeQL"}},
                     "message": {"text": "a shared display name still defaults to the driver"}},
                    {"rule": {"index": 0, "toolComponent": {"index": 0}},
                     "message": {"text": "extension note"}},
                ],
            }],
        }
        result = self.run_sarif(sarif)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("4 total findings (3 error, 0 warning, 1 note)", result.stdout)

    def test_unindexed_extension_keeps_security_details(self) -> None:
        component_guid = "f81d4fae-7dec-11d0-a765-00a0c91e6bf6"
        rule_guid = "aaaaaaaa-aaaa-4111-8888-aaaaaaaabbbb"
        sarif = {
            "version": "2.1.0",
            "runs": [{
                "tool": {
                    "driver": {"name": "CodeQL", "rules": [{"id": "cpp/example"}]},
                    "extensions": [{"name": "Example", "guid": component_guid, "rules": [{
                        "id": "cpp/example", "guid": rule_guid,
                        "defaultConfiguration": {"level": "error"},
                        "properties": {"tags": ["security", "external/cwe/cwe-125"],
                                       "security-severity": "7.5"},
                    }]}],
                },
                "results": [
                    {"ruleId": "cpp/example", "ruleIndex": 0,
                     "rule": {"toolComponent": {"guid": component_guid.upper()}},
                     "message": {"text": "extension by GUID"}},
                    {"ruleId": "cpp/example/detail",
                     "rule": {"guid": rule_guid, "toolComponent": {"guid": component_guid}},
                     "message": {"text": "descriptor by GUID"}},
                    {"ruleId": "cpp/example", "rule": {"index": 0, "toolComponent": {"name": "Example"}},
                     "message": {"text": "name-only compatibility"}},
                ],
            }],
        }
        result = self.run_sarif(sarif)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("3 total findings (3 error, 0 warning, 0 note)", result.stdout)
        self.assertIn("Showing 3 security-tagged or custom findings.", result.stdout)
        self.assertEqual(result.stdout.count("Security severity: 7.5"), 3)
        self.assertIn("Rule: cpp/example/detail", result.stdout)
        self.assertIn("CWE: CWE-125", result.stdout)

    def test_warning_level_custom_finding_has_location_detail(self) -> None:
        result = self.run_report("iccdev/test-rule")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("SECURITY AND ICCDEV FINDINGS", result.stdout)
        self.assertIn("IccProfLib/test.cpp:42", result.stdout)
        self.assertIn("Security severity: 7.5", result.stdout)

    def test_warning_level_standard_security_finding_has_detail(self) -> None:
        result = self.run_report("cpp/test-rule")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("SECURITY AND ICCDEV FINDINGS", result.stdout)
        self.assertIn("IccProfLib/test.cpp:42", result.stdout)

    def test_invalid_sarif_fails(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "result.sarif"
            path.write_text("{}\n", encoding="ascii")
            result = subprocess.run(
                [str(SCRIPT), str(path)],
                check=False,
                capture_output=True,
                text=True,
            )
        self.assertEqual(result.returncode, 1)
        self.assertIn("expected a SARIF 2.1.0 object", result.stderr)


if __name__ == "__main__":
    unittest.main()
