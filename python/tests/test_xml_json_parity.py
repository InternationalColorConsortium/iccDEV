"""Native tool parity tests for XML and JSON profile operations.

Copyright (c) International Color Consortium.
BSD 3-Clause License. See LICENSE.md for details.
"""

from __future__ import annotations

import json

import pytest

from .parity_helpers import TESTING_DIR, first_rgb_profile, require_tool, run_tool


pytestmark = [pytest.mark.parity, pytest.mark.cli]


def test_python_cli_blob_helpers_align_with_native_tools(tmp_path):
    iccdev = pytest.importorskip("iccdev")
    dump = require_tool("IccDumpProfile", "iccDumpProfile")
    roundtrip = require_tool("IccRoundTrip", "iccRoundTrip")
    profile_path = first_rgb_profile()

    xml_text = iccdev.icc_to_xml(profile_path)
    assert "<IccProfile" in xml_text
    xml_blob = iccdev.icc_from_xml(xml_text)
    xml_profile = tmp_path / "from-xml.icc"
    xml_profile.write_bytes(xml_blob)
    with iccdev.IccProfile(xml_profile) as profile:
        assert profile.header.magic == 0x61637370

    json_text = iccdev.icc_to_json(xml_blob)
    json_data = json.loads(json_text)
    json_blob = iccdev.icc_from_json(json_data)
    json_profile = tmp_path / "from-json.icc"
    json_profile.write_bytes(json_blob)
    with iccdev.IccProfile(json_profile) as profile:
        assert profile.header.magic == 0x61637370

    helper_dump = iccdev.dump_profile(json_blob)
    native_dump = run_tool(dump, json_profile, "ALL")
    native_dump.assert_success("iccDumpProfile ALL from Python JSON blob")
    assert "Profile" in helper_dump or "Header" in helper_dump
    assert "Profile" in native_dump.output or "Header" in native_dump.output

    helper_roundtrip = iccdev.round_trip(profile_path)
    native_roundtrip = run_tool(roundtrip, profile_path, timeout=60)
    native_roundtrip.assert_success("iccRoundTrip from Python helper input")
    assert "Round Trip" in helper_roundtrip
    assert "DeltaE" in helper_roundtrip
    assert "Round Trip" in native_roundtrip.output
    assert "DeltaE" in native_roundtrip.output


@pytest.mark.parametrize("source_format", ["xml", "json"])
@pytest.mark.parametrize(
    ("stem", "expected_message"),
    [
        ("lab-pcs", "HDR ColorSpace requires XYZ PCS"),
        ("xyz-data-space", "HDR ColorSpace requires RGB data"),
        (
            "transfer-14-no-hagc",
            "HDR ColorSpace TransferCharacteristics=14 requires 8, 16 or 18 "
            "without supported HAGC",
        ),
    ],
)
def test_python_validation_rejects_invalid_hdr_color_space(
    tmp_path, source_format, stem, expected_message
):
    iccdev = pytest.importorskip("iccdev")
    target = "IccFromXml" if source_format == "xml" else "IccFromJson"
    tool = require_tool(target)
    source = TESTING_DIR / "ColorSpace" / "HDR" / "invalid" / f"{stem}.{source_format}"
    assert source.is_file(), source

    blob_path = tmp_path / f"{stem}-{source_format}.icc"
    flag = "-no-file-includes" if source_format == "xml" else "-no-file-imports"
    conversion = run_tool(tool, source, blob_path, flag)
    assert conversion.returncode == 1, conversion.output
    assert expected_message in conversion.output
    assert blob_path.is_file(), conversion.output

    result = iccdev.validate_profile_file(blob_path)
    assert result.status is iccdev.ValidationStatus.NON_COMPLIANT
    assert expected_message in result.report
