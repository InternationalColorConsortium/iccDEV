# Copyright (c) International Color Consortium.
# BSD 3-Clause License. See LICENSE.md for details.

"""Shared MCP/REST TIFF option and output contracts."""

import base64
from pathlib import Path
import sys

import pytest
from starlette.testclient import TestClient

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from iccdev_mcp import cli_tools, profiles, server
from iccdev_mcp.rest_api import create_app


@pytest.mark.parametrize("kwargs", [
    {"start": True}, {"start": 2**31}, {"increment": 0},
    {"increment": -1}, {"end": 65536}, {"compress": "1"},
    {"planar": 2}, {"tile_width": 16}, {"tile_width": 17, "tile_height": 32},
    {"tile_width": 16.0, "tile_height": 32}, {"bigtiff": "true"}, {"profile": 0},
])
def test_invalid_specsep_options_fail_before_execution(monkeypatch, kwargs):
    def unexpected(*args, **options):
        pytest.fail("Invalid options must not launch a native tool")
    monkeypatch.setattr(cli_tools, "_run_tool", unexpected)
    options = {"start": 1, "end": 3, "increment": 1}
    options.update(kwargs)
    with pytest.raises(ValueError):
        cli_tools.run_spec_sep_to_tiff("missing_", "out.tif", **options)


def test_specsep_native_argv_and_channel_resolution(monkeypatch, tmp_path):
    prefix = str(tmp_path / "channel with spaces_")
    for number in (3, 2, 1):
        Path(prefix + str(number)).write_bytes(b"TIFF")
    profile = tmp_path / "match.icc"
    profile.write_bytes(b"ICC")
    captured = {}
    def run(tool, args):
        captured.update(tool=tool, args=args)
        return {"returncode": 0}
    monkeypatch.setattr(cli_tools, "_run_tool", run)
    cli_tools.run_spec_sep_to_tiff(
        prefix, "out.tif", 3, 1, -1, 1, 1, str(profile), 16, 32, True,
    )
    assert captured == {
        "tool": "iccSpecSepToTiff",
        "args": ["--tiles", "16", "32", "--bigtiff", "out.tif", "1", "1",
                 str(tmp_path.resolve() / "channel with spaces_"),
                 "3", "1", "-1", str(profile.resolve())],
    }
    Path(prefix + "2").unlink()
    with pytest.raises(FileNotFoundError):
        cli_tools.run_spec_sep_to_tiff(prefix, "out.tif", 3, 1, -1)


def test_specsep_checks_every_channel_access_policy(monkeypatch, tmp_path):
    prefix = str(tmp_path / "channel_")
    for number in (1, 2):
        Path(prefix + str(number)).write_bytes(b"TIFF")
    monkeypatch.setattr(profiles, "_is_under_allowed_base",
                        lambda path: path.name != "channel_2")
    with pytest.raises(ValueError, match="Access denied"):
        cli_tools.run_spec_sep_to_tiff(prefix, "out.tif", 1, 2, 1)


@pytest.mark.parametrize("kwargs", [
    {"ifd": -1}, {"ifd": 4096}, {"ifd": True},
    {"ifd": 0, "list_directories": True},
    {"list_directories": "true"}, {"evidence_json": 1},
])
def test_invalid_dump_options(kwargs):
    with pytest.raises(ValueError):
        cli_tools.run_tiff_dump("input.tif", **kwargs)


def test_tiff_dump_rest_and_mcp_options(monkeypatch, tmp_path):
    image = tmp_path / "input.tif"
    image.write_bytes(b"TIFF")
    captured = []
    def run(tool, args):
        captured.append((tool, args))
        return {"returncode": 0, "stdout": "", "stderr": ""}
    monkeypatch.setattr(cli_tools, "_run_tool", run)
    server.tiff_dump(str(image), ifd=1, evidence_json=True)
    client = TestClient(create_app())
    response = client.get("/api/tiff-dump", params={
        "path": str(image), "ifd": "1", "evidence_json": "true",
    })
    assert response.status_code == 200
    assert captured[0] == captured[1]
    assert captured[0][1][:3] == ["--ifd", "1", "--evidence-json"]
    for options in ({"ifd": "-1"}, {"ifd": "4096"},
                    {"ifd": "0", "list_directories": "true"},
                    {"evidence_json": "yes"}):
        assert client.get("/api/tiff-dump", params={
            "path": str(image), **options,
        }).status_code == 400


def test_specsep_rest_and_mcp_output_and_cleanup(monkeypatch, tmp_path):
    prefix = str(tmp_path / "channel_")
    Path(prefix + "1").write_bytes(b"TIFF")
    outputs = []
    def run(tool, args):
        assert tool == "iccSpecSepToTiff"
        output = Path(args[0])
        outputs.append(output)
        output.write_bytes(b"TIFF output")
        return {"returncode": 0, "stdout": "", "stderr": ""}
    monkeypatch.setattr(cli_tools, "_run_tool", run)
    arguments = {"input_prefix": prefix, "start": 1, "end": 1, "increment": 1}
    expected = base64.b64encode(b"TIFF output").decode("ascii")
    assert server.spec_sep_to_tiff(**arguments)["output_base64"] == expected
    client = TestClient(create_app())
    response = client.post("/api/spec-sep", json=arguments)
    assert response.status_code == 200
    assert response.json()["output_base64"] == expected
    assert all(not output.exists() for output in outputs)
    for invalid in ({"increment": 0}, {"start": True}, {"bigtiff": "true"}, {"profile": 0},
                    {"reflectance_profile": "old.icc"}):
        assert client.post("/api/spec-sep", json={
            **arguments, **invalid,
        }).status_code == 400
    def fail(tool, args):
        Path(args[0]).write_bytes(b"partial")
        outputs.append(Path(args[0]))
        return {"returncode": 1, "stdout": "", "stderr": "native failure"}
    monkeypatch.setattr(cli_tools, "_run_tool", fail)
    failed = server.spec_sep_to_tiff(**arguments)
    assert failed["returncode"] == 1 and "output_base64" not in failed
    assert all(not output.exists() for output in outputs)
