"""Native tool parity tests for XML and JSON profile operations.

Copyright (c) International Color Consortium.
BSD 3-Clause License. See LICENSE.md for details.
"""

from __future__ import annotations

import json

import pytest

from .parity_helpers import first_rgb_profile, require_tool, run_tool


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
