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

"""Release wheel intake regression tests."""

from pathlib import Path
import base64
import csv
import hashlib
import io
import os
import re
import runpy
import shlex
import shutil
import stat
import subprocess
import sys
import zipfile

import pytest


SCRIPT = Path(__file__).resolve().parents[1] / "scripts/validate-python-release-wheels.py"
VALIDATOR = runpy.run_path(str(SCRIPT))
VALIDATE = VALIDATOR["validate_wheels"]
LANE_IDENTIFIERS = VALIDATOR["lane_identifiers"]
WORKFLOWS = SCRIPT.parents[1] / "workflows"
ROOT = SCRIPT.parents[2]
LICENSE = (SCRIPT.parents[2] / "LICENSE.md").read_text(encoding="ascii")
VERSION = VALIDATOR["package_version"](ROOT)


def load_workflow(name):
    yaml = pytest.importorskip("yaml")
    return yaml.safe_load((WORKFLOWS / name).read_text(encoding="ascii"))


def shared_wheel_job():
    return load_workflow("_build-python-wheels.yml")["jobs"]["wheels"]


def wheel_lanes():
    jobs = load_workflow("_build-python-wheels.yml")["jobs"]
    return [lane for job in jobs.values() for lane in job["strategy"]["matrix"]["include"]]


WHEEL_SCRIPT = (ROOT / ".github/scripts/build-python-wheels.sh").read_text(encoding="ascii")


def test_live_pypi_installation_guidance():
    python_readme = (ROOT / "python/README.md").read_text(encoding="ascii")
    user_guide = (ROOT / "docs/using-iccdev.md").read_text(encoding="ascii")
    for document in (python_readme, user_guide):
        assert "PyPI publication is pending" not in document
        assert "python -m pip install iccdev" in document
        assert 'python -m pip install "iccdev[numpy]"' in document
        assert "PyPI currently publishes binary wheels, not a source distribution" in document


def make_wheel(directory, platform="manylinux_2_17_x86_64.manylinux2014_x86_64",
               version=VERSION, native=True, metadata_version=None,
               python_tag="cp313", overrides=None):
    path = directory / f"iccdev-{version}-{python_tag}-{python_tag}-{platform}.whl"
    dist_info = f"iccdev-{version}.dist-info/"
    files = {
        dist_info + "METADATA": (
            f"Metadata-Version: 2.4\nName: iccdev\nVersion: {metadata_version or version}\n"
            "License-Expression: BSD-3-Clause\nLicense-File: LICENSE.md\n"
        ),
        dist_info + "WHEEL": "Wheel-Version: 1.0\nRoot-Is-Purelib: false\n" + "".join(
            f"Tag: {python_tag}-{python_tag}-{tag}\n" for tag in platform.split(".")
        ),
        dist_info + "RECORD": "",
        dist_info + "licenses/LICENSE.md": LICENSE,
        "iccdev/__init__.py": "",
        "iccdev/py.typed": "",
        "iccdev/_iccdev.pyi": "",
    }
    if native:
        files[f"iccdev/_iccdev.{python_tag}.so"] = "native fixture"
    files.update(overrides or {})
    if not overrides or dist_info + "RECORD" not in overrides:
        output = io.StringIO(newline="")
        writer = csv.writer(output)
        for name, content in files.items():
            if content is not None and name != dist_info + "RECORD" and not name.endswith("/"):
                data = content.encode("utf-8")
                checksum = base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode("ascii")
                writer.writerow([name, "sha256=" + checksum, len(data)])
        writer.writerow([dist_info + "RECORD", "", ""])
        files[dist_info + "RECORD"] = output.getvalue()
    with zipfile.ZipFile(path, "w") as archive:
        for name, content in files.items():
            if content is not None:
                member = zipfile.ZipInfo()
                # Preserve malformed paths even on Windows, where ZipInfo's
                # constructor otherwise normalizes backslashes automatically.
                member.filename = name
                archive.writestr(member, content)
    return path


@pytest.mark.parametrize("platform,identifier", [
    ("manylinux_2_17_x86_64.manylinux2014_x86_64", "cp313-manylinux_x86_64"),
    ("musllinux_1_2_aarch64", "cp313-musllinux_aarch64"),
    ("macosx_11_0_arm64", "cp313-macosx_arm64"),
    ("win_amd64", "cp313-win_amd64"),
    ("win_arm64", "cp313-win_arm64"),
])
def test_accepts_repaired_platform_tags(tmp_path, platform, identifier):
    wheel = make_wheel(tmp_path, platform)
    assert VALIDATE(tmp_path, [identifier], VERSION) == [wheel]


@pytest.mark.parametrize("kwargs", [
    {"version": "0.2.0"}, {"native": False}, {"metadata_version": "0.2.0"},
    {"platform": "win_amd64"},
])
def test_rejects_wrong_version_contents_or_target(tmp_path, kwargs):
    make_wheel(tmp_path, **kwargs)
    with pytest.raises(ValueError):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_rejects_missing_and_duplicate_wheels(tmp_path):
    with pytest.raises(ValueError, match="Missing wheel targets"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)
    make_wheel(tmp_path)
    make_wheel(tmp_path, "manylinux_2_28_x86_64")
    with pytest.raises(ValueError, match="duplicate wheel target"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_rejects_empty_identifier_inventory(tmp_path):
    with pytest.raises(ValueError, match="Missing or unsupported"):
        VALIDATE(tmp_path, [], VERSION)


@pytest.mark.parametrize("arch", ["x86_64", "universal2"])
def test_rejects_retired_macos_wheel_targets(tmp_path, arch):
    make_wheel(tmp_path, f"macosx_11_0_{arch}")
    with pytest.raises(ValueError, match="Missing or unsupported"):
        VALIDATE(tmp_path, [f"cp313-macosx_{arch}"], VERSION)


@pytest.mark.parametrize("lane", VALIDATOR["LANE_PLATFORMS"])
def test_accepts_complete_lane_inventory(tmp_path, lane):
    identifiers = LANE_IDENTIFIERS(lane)
    for identifier in identifiers:
        python_tag, platform = identifier.split("-", 1)
        if platform.startswith("manylinux_"):
            platform = platform.replace("manylinux_", "manylinux_2_17_", 1)
        elif platform.startswith("musllinux_"):
            platform = platform.replace("musllinux_", "musllinux_1_2_", 1)
        elif platform.startswith("macosx_"):
            platform = platform.replace("macosx_", "macosx_11_0_", 1)
        make_wheel(tmp_path, platform, python_tag=python_tag)
    assert len(VALIDATE(tmp_path, sorted(identifiers), VERSION, lane=lane)) == len(identifiers)


def test_rejects_truncated_or_foreign_lane_inventory(tmp_path):
    make_wheel(tmp_path, "win_arm64")
    with pytest.raises(ValueError, match="inventory disagrees"):
        VALIDATE(tmp_path, ["cp313-win_arm64"], VERSION, lane="windows-arm64")
    with pytest.raises(ValueError, match="inventory disagrees"):
        VALIDATE(tmp_path, LANE_IDENTIFIERS("windows-amd64"), VERSION, lane="windows-arm64")


def test_rejects_duplicate_inventory_entries(tmp_path):
    make_wheel(tmp_path)
    with pytest.raises(ValueError, match="Duplicate cibuildwheel"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"] * 2, VERSION)


@pytest.mark.parametrize("platform", [
    "manylinux_bad_x86_64", "manylinux_2_17_x86_64.win_arm64",
    "manylinux_2_17_x86_64.any", "manylinux_2_17_x86_64.",
])
def test_rejects_malformed_or_mixed_platform_tags(tmp_path, platform):
    make_wheel(tmp_path, platform)
    with pytest.raises(ValueError, match="Unexpected or duplicate wheel target"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


@pytest.mark.parametrize("path,contents,error", [
    ("METADATA", f"Name: iccdev\nName: another\nVersion: {VERSION}\n", "metadata Name"),
    ("METADATA", f"Name: iccdev\nVersion: {VERSION}\nVersion: 2.0\n", "metadata Version"),
    ("METADATA", f"Name: iccdev\nVersion: {VERSION}\n", "metadata License-Expression"),
    ("METADATA", "malformed metadata", "Malformed wheel metadata"),
    ("WHEEL", None, "Missing wheel metadata"),
    ("RECORD", None, "Missing wheel metadata"),
    ("WHEEL", "Wheel-Version: 1.0\nRoot-Is-Purelib: true\n", "metadata Root-Is-Purelib"),
    ("WHEEL", "Wheel-Version: 1.0\nRoot-Is-Purelib: false\nTag: cp39-cp39-win32\n", "tags disagree"),
    ("licenses/LICENSE.md", "", "canonical LICENSE.md"),
    ("licenses/LICENSE.md", "BSD-3-Clause", "canonical LICENSE.md"),
])
def test_rejects_inconsistent_metadata_and_license(tmp_path, path, contents, error):
    make_wheel(tmp_path, overrides={f"iccdev-{VERSION}.dist-info/" + path: contents})
    with pytest.raises(ValueError, match=error):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_accepts_canonical_license_with_checkout_line_endings(tmp_path):
    make_wheel(tmp_path, overrides={
        f"iccdev-{VERSION}.dist-info/licenses/LICENSE.md": LICENSE.replace("\n", "\r\n"),
    })
    assert len(VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)) == 1


@pytest.mark.parametrize("record", [
    "", "iccdev/__init__.py,,\n", "iccdev/__init__.py,md5=invalid,0\n",
    "iccdev/__init__.py,sha256=invalid,0\n",
    f"iccdev-{VERSION}.dist-info/RECORD,sha256=invalid,1\n",
    "unknown,sha256=invalid,0\n", "too,few\n", '"unterminated',
])
def test_rejects_invalid_record(tmp_path, record):
    make_wheel(tmp_path, overrides={f"iccdev-{VERSION}.dist-info/RECORD": record})
    with pytest.raises(ValueError, match="RECORD"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


@pytest.mark.parametrize("change", ["hash", "size", "missing", "duplicate"])
def test_rejects_inconsistent_record(tmp_path, change):
    wheel = make_wheel(tmp_path)
    with zipfile.ZipFile(wheel) as archive:
        files = {name: archive.read(name) for name in archive.namelist()}
    record = f"iccdev-{VERSION}.dist-info/RECORD"
    rows = list(csv.reader(io.StringIO(files[record].decode("utf-8"))))
    if change == "hash":
        # Repack a changed native extension with a valid ZIP CRC but stale RECORD.
        files["iccdev/_iccdev.cp313.so"] = b"altered native fixture"
    elif change == "size":
        rows[0][2] = "999"
    elif change == "missing":
        rows.pop(0)
    else:
        rows.append(rows[0])
    output = io.StringIO(newline="")
    csv.writer(output).writerows(rows)
    files[record] = output.getvalue().encode("utf-8")
    with zipfile.ZipFile(wheel, "w") as archive:
        for name, content in files.items():
            archive.writestr(name, content)
    with pytest.raises(ValueError, match="RECORD"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_release_inventory_requires_every_lane(tmp_path):
    identifiers = set().union(*(LANE_IDENTIFIERS(lane) for lane in VALIDATOR["LANE_PLATFORMS"]))
    for identifier in identifiers:
        python_tag, platform = identifier.split("-", 1)
        for family, version in (("manylinux", "2_17"), ("musllinux", "1_2"), ("macosx", "11_0")):
            if platform.startswith(family + "_"):
                platform = platform.replace(family + "_", family + "_" + version + "_", 1)
                break
        make_wheel(tmp_path, platform, python_tag=python_tag)
    command = [sys.executable, str(SCRIPT), str(tmp_path), "--release"]
    result = subprocess.run(command, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stderr
    assert "Validated 28 release wheels" in result.stdout
    # The separately validated MCP distribution coexists in published assets.
    (tmp_path / f"iccdev_mcp-{VERSION}-py3-none-any.whl").write_bytes(b"separate MCP intake")
    result = subprocess.run(command, capture_output=True, text=True, timeout=30)
    assert result.returncode == 0, result.stderr
    with pytest.raises(ValueError, match="Unexpected wheel name"):
        VALIDATE(tmp_path, identifiers, VERSION)
    next(tmp_path.glob("*win_arm64.whl")).unlink()
    result = subprocess.run(command, capture_output=True, text=True, timeout=30)
    assert result.returncode == 1
    assert "Missing wheel targets" in result.stderr
    result = subprocess.run(command + ["--lane", "windows-arm64"], capture_output=True, text=True, timeout=30)
    assert result.returncode == 2
    assert "--lane requires --identifiers" in result.stderr


@pytest.mark.parametrize("path", [
    "../outside", "/outside", "iccdev/../outside", "iccdev\\outside",
    "C:/outside", "iccdev/./outside", "iccdev//outside", "iccdev/control\nfile",
])
def test_rejects_unsafe_archive_paths(tmp_path, path):
    make_wheel(tmp_path, overrides={path: "payload"})
    with pytest.raises(ValueError, match="Unsafe wheel archive member"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_rejects_duplicate_archive_members(tmp_path):
    wheel = make_wheel(tmp_path)
    with zipfile.ZipFile(wheel, "a") as archive, pytest.warns(UserWarning, match="Duplicate name"):
        archive.writestr("iccdev/__init__.py", "different contents")
    with pytest.raises(ValueError, match="Duplicate wheel archive member"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_rejects_archive_symlinks(tmp_path):
    wheel = make_wheel(tmp_path)
    with zipfile.ZipFile(wheel, "a") as archive:
        link = zipfile.ZipInfo("iccdev/link")
        link.create_system = 3
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        archive.writestr(link, "../../outside")
    with pytest.raises(ValueError, match="Unsafe wheel archive member"):
        VALIDATE(tmp_path, ["cp313-manylinux_x86_64"], VERSION)


def test_release_workflow_connects_all_wheel_artifacts():
    workflow = load_workflow("ci-latest-release.yml")
    jobs = workflow["jobs"]
    call = jobs["python-wheels"]
    assert call["uses"] == "./.github/workflows/_build-python-wheels.yml"
    assert call["with"]["upload-wheels"] is True
    assert call["needs"] == "cache-policy"
    build = shared_wheel_job()
    release = jobs["release"]
    assert call["with"]["build-macos"] is False
    lanes = build["strategy"]["matrix"]["include"]
    assert len(lanes) == 4
    assert {lane["platform"] for lane in lanes} == {"linux", "windows"}
    mac = jobs["macos"]
    assert [name for name, job in jobs.items()
            if job.get("runs-on", "").startswith("macos-")] == ["macos"]
    mac_steps = {step["name"]: step for step in mac["steps"]}
    assert list(mac_steps).index("Build and test standalone wheels") < list(mac_steps).index("CMake Configure")
    mac_build = mac_steps["Build and test standalone wheels"]
    assert mac_build["env"]["WHEEL_PLATFORM"] == "macos"
    assert mac_build["env"]["CIBW_ARCHS"] == "arm64"
    assert mac_build["env"]["WHEEL_LANE"] == "macos-arm64"
    mac_upload = mac_steps["Upload tested Python wheels"]
    assert mac_upload["with"]["name"] == "iccdev-python-macos-arm64"
    assert mac_upload["with"]["path"] == "wheelhouse/"
    assert mac_upload["with"]["if-no-files-found"] == "error"
    assert build["permissions"] == {"contents": "read"}
    assert "python-wheels" in release["needs"]
    expected = {"iccdev-python-" + lane["id"] for lane in lanes}
    expected.add(mac_upload["with"]["name"])
    downloads = {
        step["with"]["name"] for step in release["steps"]
        if step.get("uses", "").startswith("actions/download-artifact@")
        and step["with"]["name"].startswith("iccdev-python-")
    }
    assert downloads == expected
    steps = {step["name"]: step for step in release["steps"]}
    assert "release-assets/*.whl" in steps["Create latest release"]["run"]
    python_setup = steps["Set up Python for public iccdev verification"]
    assert re.fullmatch(
        r"actions/setup-python@[0-9a-f]{40}", python_setup["uses"]
    )
    assert python_setup["with"]["python-version"] == "3.13"
    assert python_setup["continue-on-error"] is True
    assert "!cancelled()" in python_setup["if"]
    assert "steps.pypi_iccdev.outcome == 'success'" in python_setup["if"]
    assert "steps.pypi_mcp.outcome == 'success'" in python_setup["if"]
    iccdev_verification = steps["Verify public iccdev installation"]
    assert iccdev_verification["continue-on-error"] is True
    assert "!cancelled()" in iccdev_verification["if"]
    assert "steps.pypi_iccdev.outcome == 'success'" in iccdev_verification["if"]
    assert "steps.setup_public_iccdev_python.outcome == 'success'" in iccdev_verification["if"]
    assert "-name '*.whl'" in steps["Generate release checksums"]["run"]
    assert "validate-python-release-wheels.py" in steps["Package release archives"]["run"]
    assert '--lane "$id"' in steps["Package release archives"]["run"]
    assert "validate-python-release-wheels.py release-assets --release" in steps["Package release archives"]["run"]
    assert steps["Attest release archive provenance"]["with"]["subject-checksums"] == "release-assets/SHA256SUMS"
    shared_steps = {step["name"]: step for step in build["steps"]}
    assert mac_steps["Set up wheel build driver"] == shared_steps["Set up wheel build driver"]
    wheel_step = shared_steps["Build and test standalone wheels"]
    assert wheel_step["env"]["WHEEL_LANE"] == "${{ matrix.id }}"
    assert mac_build["run"] == wheel_step["run"]
    assert "bash .github/scripts/build-python-wheels.sh" in wheel_step["run"]
    assert '"pytest>=9.0.3,<10"' in WHEEL_SCRIPT
    assert '--lane "$WHEEL_LANE"' in WHEEL_SCRIPT
    assert '"$WHEEL_PLATFORM" == macos && "$(uname -m)" != arm64' in WHEEL_SCRIPT


def test_primary_uses_identical_wheel_builder_without_uploads():
    jobs = load_workflow("ci-json-python.yml")["jobs"]
    call = jobs["python-wheels"]
    assert call["uses"] == "./.github/workflows/_build-python-wheels.yml"
    assert call["with"]["upload-wheels"] is False
    workflow = load_workflow("_build-python-wheels.yml")
    default = workflow["on"]["workflow_call"]["inputs"]["build-macos"]["default"]
    assert call["with"].get("build-macos", default) is True
    mac = workflow["jobs"]["macos"]
    assert mac["if"] == "inputs.build-macos"
    assert mac["steps"] == workflow["jobs"]["wheels"]["steps"]
    for name in ("linux", "macos", "windows"):
        assert jobs[name]["with"]["run-wheel-smoke"] is False


def test_release_cpack_zip_uses_relative_install_paths_and_runtime_smoke():
    job = load_workflow("ci-latest-release.yml")["jobs"]["cpack-linux"]
    steps = {step["name"]: step for step in job["steps"]}
    configure = steps["Configure CPack build"]["run"]
    assert "-DCMAKE_INSTALL_LIBDIR=lib" in configure
    assert "'-DCMAKE_INSTALL_RPATH=$ORIGIN/../lib;$ORIGIN'" in configure
    smoke = steps["Validate runtime package outputs"]["run"]
    for tool in ("iccDumpProfile", "iccToXml", "iccFromXml"):
        assert f'env -u LD_LIBRARY_PATH -u LD_PRELOAD "${{package_root}}/bin/{tool}"' in smoke
    assert 'test -s "${runtime_smoke}/profile.icc"' in smoke


def test_shared_uploads_are_opt_in_and_exclude_pr_events():
    workflow = load_workflow("_build-python-wheels.yml")
    assert workflow["on"]["workflow_call"]["inputs"]["upload-wheels"]["default"] is False
    uploads = [step for step in shared_wheel_job()["steps"]
               if step.get("uses", "").startswith("actions/upload-artifact@")]
    assert len(uploads) == 1
    assert uploads[0]["if"] == (
        "inputs.upload-wheels && github.event_name != 'pull_request' "
        "&& github.event_name != 'pull_request_target'"
    )
    assert uploads[0]["with"]["if-no-files-found"] == "error"
    assert uploads[0]["with"]["name"] == "iccdev-python-${{ matrix.id }}"


def test_shared_macos_wheel_lanes_use_supported_native_hosts():
    mac = load_workflow("_build-python-wheels.yml")["jobs"]["macos"]
    lanes = {
        lane["id"]: (lane["os"], lane["arch"], lane["timeout_minutes"])
        for lane in mac["strategy"]["matrix"]["include"]
        if lane["platform"] == "macos"
    }
    assert lanes == {
        "macos-arm64": ("macos-latest", "arm64", 105),
    }
    assert mac["timeout-minutes"] == "${{ matrix.timeout_minutes }}"


def test_macos_execution_timeouts_cover_runner_latency():
    release = load_workflow("ci-latest-release.yml")["jobs"]
    assert release["macos"]["runs-on"] == "macos-15"
    assert release["macos"]["timeout-minutes"] == 240

    apple = load_workflow("ci-apple-mobile-core.yml")["jobs"]["build"]
    assert apple["runs-on"] == "macos-latest"
    install = next(step for step in apple["steps"]
                   if step["name"] == "Install Apple extended-core dependency headers")
    assert '"$(uname -m)" != "arm64"' in install["run"]
    assert apple["timeout-minutes"] == 60

    pr_unix = load_workflow("ci-pr-unix.yml")["jobs"]["build"]
    assert pr_unix["timeout-minutes"] == (
        "${{ matrix.os == 'macos-latest' && 45 || 20 }}"
    )

    unix = load_workflow("_build-test-unix.yml")
    timeout = unix[True]["workflow_call"]["inputs"]["timeout-minutes"]
    assert timeout["default"] == 45
    assert unix["jobs"]["build-test"]["timeout-minutes"] == (
        "${{ inputs.timeout-minutes }}"
    )

    primary = load_workflow("_build-matrix.yml")["jobs"]["standard-builds"]
    assert primary["with"]["timeout-minutes"] == (
        "${{ matrix.os == 'macos-latest' && 60 || 45 }}"
    )
    python_macos = load_workflow("ci-json-python.yml")["jobs"]["macos"]
    assert python_macos["with"]["timeout-minutes"] == 60

    matlab = load_workflow("ci-matlab.yml")["jobs"]["unix"]
    assert matlab["timeout-minutes"] == "${{ matrix.timeout_minutes }}"
    matlab_lanes = matlab["strategy"]["matrix"]["include"]
    assert {lane["runner"]: lane["timeout_minutes"] for lane in matlab_lanes} == {
        "ubuntu-latest": 45,
        "macos-15": 60,
    }


def test_shared_matrix_builds_every_declared_wheel_identifier():
    pytest.importorskip("cibuildwheel")
    repo_root = SCRIPT.parents[2]
    environment = {key: value for key, value in os.environ.items()
                   if not key.startswith("CIBW_")}
    declared = set()
    selected = set()
    for platform in ("linux", "macos", "windows"):
        result = subprocess.run(
            [sys.executable, "-m", "cibuildwheel", "python", "--platform", platform,
             "--print-build-identifiers"],
            cwd=repo_root, env=environment, check=True, capture_output=True, text=True,
        )
        declared.update(result.stdout.split())
    for lane in wheel_lanes():
        result = subprocess.run(
            [sys.executable, "-m", "cibuildwheel", "python", "--platform", lane["platform"],
             "--archs", lane["arch"], "--print-build-identifiers"],
            cwd=repo_root, env=environment, check=True, capture_output=True, text=True,
        )
        identifiers = set(result.stdout.split())
        assert identifiers
        assert identifiers == LANE_IDENTIFIERS(lane["id"])
        assert not selected & identifiers, lane["id"]
        selected.update(identifiers)
    assert selected == declared
    assert len(selected) == 28


@pytest.mark.parametrize("lane_id", [
    "windows-arm64", "windows-amd64", "linux-x86_64", "linux-aarch64",
    "macos-arm64",
])
def test_numpy_dependency_matches_available_wheel_targets(lane_id):
    from packaging.requirements import Requirement

    build = shared_wheel_job()
    step = next(step for step in build["steps"] if step["name"] == "Build and test standalone wheels")
    # NumPy publishes binary wheels for every CPython 3.11+ target, so no lane
    # overrides the shared test dependency installer.
    assert "CIBW_BEFORE_TEST" not in step["env"]
    lane = next(lane for lane in wheel_lanes() if lane["id"] == lane_id)
    assert "before_test" not in lane
    installer = next(line for line in WHEEL_SCRIPT.splitlines() if line.startswith("export CIBW_BEFORE_TEST="))
    command, = shlex.split(installer.split("=", 1)[1])
    arguments = shlex.split(command)
    assert "--only-binary=numpy" in arguments
    assert "pytest>=9.0.3,<10" in arguments
    numpy = Requirement(next(arg for arg in arguments if arg.startswith("numpy>=")))
    assert numpy.marker is None


@pytest.mark.parametrize("release_outcome,attestation_outcome,with_assets,with_checkout", [
    ("success", "success", True, True),
    ("failure", "success", True, True),
    ("skipped", "failure", True, True),
    ("skipped", "skipped", False, True),
    ("skipped", "skipped", False, False),
])
def test_release_summary_reports_outcomes_and_sanitizes_assets(
    tmp_path, release_outcome, attestation_outcome, with_assets, with_checkout,
):
    if os.name == "nt":
        bash = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe"
        executable = str(bash) if bash.is_file() else None
    else:
        executable = shutil.which("bash")
    if not executable:
        pytest.skip("Bash is unavailable")
    steps = load_workflow("ci-latest-release.yml")["jobs"]["release"]["steps"]
    summary = next(step for step in steps if step.get("name") == "Summary Report")
    assert summary["env"]["RELEASE_OUTCOME"] == "${{ steps.publish.outcome }}"
    assert summary["env"]["ATTESTATION_OUTCOME"] == "${{ steps.attest.outcome }}"
    assert summary["env"]["PYPI_ICCDEV_VERIFY_OUTCOME"] == \
        "${{ steps.verify_public_iccdev.outcome }}"
    assert summary["env"]["PYPI_MCP_VERIFY_OUTCOME"] == \
        "${{ steps.verify_public_iccdev_mcp.outcome }}"
    assert summary["env"]["NPM_ICCDEV_VERIFY_OUTCOME"] == \
        "${{ steps.verify_public_iccdev_npm.outcome }}"
    if with_checkout:
        scripts = tmp_path / ".github/scripts"
        scripts.mkdir(parents=True)
        shutil.copyfile(SCRIPT.parent / "sanitize-sed.sh", scripts / "sanitize-sed.sh")
    if with_assets:
        assets = tmp_path / "release-assets"
        assets.mkdir()
        name = "untrusted[link](payload).whl"
        if os.name != "nt":
            name = "untrusted[link](payload)<script>\x1b\n### forged.whl"
        (assets / name).write_text("fixture", encoding="ascii")
        (assets / "normal.zip").write_text("fixture", encoding="ascii")
        (assets / "not-a-package.txt").write_text("fixture", encoding="ascii")
        (assets / "directory.whl").mkdir()
    output = tmp_path / "summary.md"
    # macOS ships BSD find; asset counting must not require GNU find.
    prologue = "git() { :; }\nfind() { echo 'find is unavailable in this portability test' >&2; return 1; }\n"
    result = subprocess.run(
        [executable, "--noprofile", "--norc", "-c", prologue + summary["run"]],
        cwd=tmp_path, capture_output=True, text=True, timeout=30,
        env={**os.environ, "BASH_ENV": "/dev/null", "GITHUB_RUN_ID": "1234",
             "GITHUB_RUN_ATTEMPT": "2", "GITHUB_SHA": "abcdef1234567890",
             "GITHUB_STEP_SUMMARY": output.as_posix(), "RELEASE_OUTCOME": release_outcome,
             "ATTESTATION_OUTCOME": attestation_outcome,
             "PYPI_REQUESTED": "iccdev\n### forged selection"},
    )
    assert result.returncode == 0, result.stdout + result.stderr
    content = output.read_text(encoding="ascii")
    assert f"Release publication: {release_outcome}" in content
    assert f"Artifact attestation: {attestation_outcome}" in content
    assert f"Assets staged: {2 if with_assets else 0} package files" in content
    assert "PyPI selection: iccdev ### forged selection" in content
    assert "\n### forged selection" not in content
    assert "[link]" not in content
    assert "<script>" not in content
    assert "\x1b" not in content
    assert "\n### forged" not in content
    assert "Assets published" not in content
