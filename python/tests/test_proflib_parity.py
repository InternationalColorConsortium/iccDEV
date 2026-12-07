"""Native-backed parity tests for IccProfLib behavior.

Copyright (c) International Color Consortium.
BSD 3-Clause License. See LICENSE.md for details.
"""

from __future__ import annotations

import threading

import pytest

from .parity_helpers import (
    TESTING_DIR,
    all_profiles,
    first_rgb_profile,
    require_tool,
    run_tool,
)


pytestmark = [pytest.mark.parity, pytest.mark.proflib]


@pytest.fixture
def iccdev_module():
    return pytest.importorskip("iccdev")


def test_generated_profile_headers_are_readable(iccdev_module):
    for profile_path in all_profiles():
        with iccdev_module.IccProfile(profile_path) as profile:
            header = profile.header
            assert header.size > 0, profile_path
            assert header.magic == 0x61637370, profile_path
            assert profile.version_string.count(".") == 2


def test_embedded_reflectance_profile_header(iccdev_module, tmp_path):
    image = TESTING_DIR / "hybrid/Data/smCows380_5_780.tif"
    extracted = tmp_path / "reflectance.icc"
    run_tool(require_tool("IccTiffDump"), image, extracted).assert_success("extract cow ICC")
    with iccdev_module.IccProfile(extracted) as profile:
        header = profile.header
    assert header.size == extracted.stat().st_size == 2352
    assert header.spectral_pcs == 0x72730051  # rs0051, 81 reflectance samples
    # The raw binary16 endpoints encode 380 and 780 nm.
    assert header.spectral_range == {"start": 0x5DF0, "end": 0x6218, "steps": 81}
    assert header.bi_spectral_range == {"start": 0, "end": 0, "steps": 0}


def test_cmm_apply_single_multi_numpy_and_apply_handle(iccdev_module):
    profile_path = first_rgb_profile()
    cmm = iccdev_module.IccCmm()
    try:
        cmm.attach(profile_path)
        cmm.attach(profile_path)
        cmm.begin()

        source = [0.5] * cmm.src_channels
        single = cmm.apply(source)
        assert len(single) == cmm.dst_channels
        assert all(0.0 <= value <= 1.0 for value in single)

        multi = cmm.apply_multi([source, source])
        assert len(multi) == 2
        assert all(len(pixel) == cmm.dst_channels for pixel in multi)

        apply = cmm.get_apply()
        try:
            from_handle = apply.apply(source)
            assert len(from_handle) == cmm.dst_channels
        finally:
            apply.close()

        np = pytest.importorskip("numpy")
        pixels = np.array([source, source], dtype=np.float32)
        output = cmm.apply_ndarray(pixels)
        assert output.shape == (2, cmm.dst_channels)
        assert output.dtype == np.float32
    finally:
        cmm.close()


def test_apply_handles_work_from_multiple_threads(iccdev_module):
    profile_path = first_rgb_profile()
    cmm = iccdev_module.IccCmm()
    handles = []
    results = []
    errors = []
    lock = threading.Lock()
    try:
        cmm.attach(profile_path)
        cmm.attach(profile_path)
        cmm.begin()
        source = [0.25] * cmm.src_channels
        handles = [cmm.get_apply() for _ in range(4)]

        def worker(handle):
            try:
                result = handle.apply(source)
                with lock:
                    results.append(result)
            except Exception as exc:  # pragma: no cover - propagated below
                with lock:
                    errors.append(exc)

        threads = [threading.Thread(target=worker, args=(handle,)) for handle in handles]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()

        assert not errors
        assert len(results) == len(handles)
        assert all(len(result) == cmm.dst_channels for result in results)
    finally:
        for handle in handles:
            handle.close()
        cmm.close()
