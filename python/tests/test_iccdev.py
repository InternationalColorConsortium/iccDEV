"""
test_iccdev.py - Unit tests for iccdev Python bindings.

Copyright (c) International Color Consortium.
BSD 3-Clause License. See LICENSE.md for details.

These tests verify the Python API layer. Many tests require actual ICC
profile files and a built IccProfLib2 library to work end-to-end.
Tests that require profiles are marked with @pytest.mark.skipif.
"""

import os
from pathlib import Path
import pytest


# Try importing the module - skip all tests if not built
try:
    from iccdev import (
        IccProfile, IccCmm,
        IccError, IccProfileError, IccCmmError,
        IccProfileHeader,
        ColorSpace, ProfileClass, RenderingIntent, Intent,
        Interpolation, LutType, CmmStatus,
        ValidationResult, ValidationStatus,
        sig_to_str, open_profile, read_profile, validate_profile, validate_profile_file,
    )
    HAS_ICCDEV = True
except ImportError:
    HAS_ICCDEV = False

pytestmark = pytest.mark.skipif(
    not HAS_ICCDEV,
    reason="iccdev extension not built"
)

# Path to test profiles (relative to repo root)
REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
TESTING_DIR = os.path.join(REPO_ROOT, "Testing")


def find_test_profile(*paths):
    """Find a test profile file, return path or None."""
    for p in paths:
        full = os.path.join(TESTING_DIR, p)
        if os.path.isfile(full):
            return full
    return None


# ---------------------------------------------------------------------------
# Enum tests (always work, no profiles needed)
# ---------------------------------------------------------------------------

class TestEnums:
    def test_color_space_values(self):
        assert ColorSpace.RGB == 0x52474220
        assert ColorSpace.CMYK == 0x434D594B
        assert ColorSpace.Lab == 0x4C616220
        assert ColorSpace.XYZ == 0x58595A20

    def test_color_space_from_sig(self):
        cs = ColorSpace.from_sig(0x52474220)
        assert cs == ColorSpace.RGB

    def test_rendering_intent_values(self):
        assert RenderingIntent.Perceptual == 0
        assert RenderingIntent.RelativeColorimetric == 1
        assert RenderingIntent.Saturation == 2
        assert RenderingIntent.AbsoluteColorimetric == 3

    def test_intent_alias(self):
        assert Intent is RenderingIntent

    def test_interpolation_values(self):
        assert Interpolation.Linear == 0
        assert Interpolation.Tetrahedral == 1

    def test_cmm_status_values(self):
        assert CmmStatus.Ok == 0
        assert CmmStatus.Bad == -1
        assert CmmStatus.CantOpenProfile == 1

    def test_cmm_status_mirrors_the_end_of_the_c_enum(self):
        # The mirror stopped at 18 and nothing noticed, so #1843's
        # icCmmStatUnsupportedProfileClass read back from Python as a bare
        # code(19) for three weeks. Pinning the last two values keeps a new
        # C status from being appended without its Python name (#2176).
        assert CmmStatus.Unsupported == 18
        assert CmmStatus.UnsupportedProfileClass == 19
        assert CmmStatus.CantAdjustPcs == 20
        assert CmmStatus.IncorrectApply == 8

    def test_lut_type_values(self):
        assert LutType.Color == 0
        assert LutType.NamedColor == 1

    def test_profile_class_values(self):
        assert ProfileClass.Input == 0x73636E72
        assert ProfileClass.Display == 0x6D6E7472
        assert ProfileClass.Output == 0x70727472


# ---------------------------------------------------------------------------
# Utility function tests
# ---------------------------------------------------------------------------

class TestUtilities:
    def test_sig_to_str_rgb(self):
        assert sig_to_str(0x52474220) == "RGB"

    def test_sig_to_str_cmyk(self):
        assert sig_to_str(0x434D594B) == "CMYK"

    def test_sig_to_str_lab(self):
        assert sig_to_str(0x4C616220) == "Lab"

    def test_sig_to_str_zero(self):
        result = sig_to_str(0)
        assert isinstance(result, str)

    def test_cli_helpers_import_without_tool_discovery(self):
        import iccdev.cli as cli

        assert callable(cli.find_tool)
        assert callable(cli.icc_to_xml)


class TestValidation:
    def test_status_values(self):
        assert ValidationStatus.OK == 0
        assert ValidationStatus.CRITICAL_ERROR == 3
        assert ValidationStatus.INVALID_ARGUMENT == 4

    def test_unknown_status_falls_back_to_internal_error(self):
        from iccdev._iccdev import _validation_status_from_code

        assert _validation_status_from_code(999) is ValidationStatus.INTERNAL_ERROR

    def test_rejects_empty_input(self):
        result = validate_profile(b"")
        assert isinstance(result, ValidationResult)
        assert result.status is ValidationStatus.INVALID_ARGUMENT
        assert isinstance(result.report, str)
        assert "\0" not in result.report

    def test_rejects_malformed_input(self):
        result = validate_profile(b"\x00\x01\x02\x03")
        assert result.status is ValidationStatus.CRITICAL_ERROR
        assert isinstance(result.report, str)
        assert "\0" not in result.report

    def test_validates_profile_bytes_and_file(self):
        path = find_test_profile("sRGB_v4_ICC_preference.icc")
        if path is None:
            pytest.skip("No tracked sRGB ICC profile found")

        with open(path, "rb") as profile_file:
            bytes_result = validate_profile(profile_file.read())
        file_result = validate_profile_file(path)

        assert bytes_result.status in (ValidationStatus.OK, ValidationStatus.WARNING)
        assert file_result == bytes_result


# ---------------------------------------------------------------------------
# Exception tests
# ---------------------------------------------------------------------------

class TestExceptions:
    def test_icc_error_hierarchy(self):
        assert issubclass(IccProfileError, IccError)
        assert issubclass(IccCmmError, IccError)

    def test_icc_error_message(self):
        err = IccError("test error", 5)
        assert str(err) == "test error"
        assert err.status == 5
        assert err.status_code == 5  # backward compat alias

    def test_profile_not_found(self):
        with pytest.raises(IccProfileError):
            IccProfile("/nonexistent/path/profile.icc")

    def test_profile_path_rejects_null_byte(self):
        with pytest.raises(ValueError, match="null bytes"):
            IccProfile("bad\x00profile.icc")

    def test_cmm_begin_without_profiles(self):
        """Begin without any profiles may raise or succeed with identity."""
        cmm = IccCmm()
        try:
            cmm.begin()
        except IccCmmError:
            pass  # expected on most implementations
        cmm.close()


# ---------------------------------------------------------------------------
# IccProfile tests (require test profiles)
# ---------------------------------------------------------------------------

class TestIccProfile:
    @pytest.fixture
    def srgb_profile_path(self):
        """Find an sRGB test profile."""
        path = find_test_profile(
            "Display/sRGB_v4_ICC_preference.icc",
            "Display/sRGB2014.icc",
        )
        if path is None:
            # Search for any .icc file
            for root, dirs, files in os.walk(TESTING_DIR):
                for f in files:
                    if f.endswith(".icc"):
                        return os.path.join(root, f)
        if path is None:
            pytest.skip("No test ICC profiles found")
        return path

    def test_open_profile(self, srgb_profile_path):
        profile = IccProfile(srgb_profile_path)
        assert profile.is_valid
        profile.close()
        assert not profile.is_valid

    def test_open_profile_pathlib(self, srgb_profile_path):
        with IccProfile(Path(srgb_profile_path)) as profile:
            assert profile.is_valid

    def test_context_manager(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            assert p.is_valid
        assert not p.is_valid

    def test_bool(self, srgb_profile_path):
        p = IccProfile(srgb_profile_path)
        assert bool(p)
        p.close()
        assert not bool(p)

    def test_header_type(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            header = p.header
            assert isinstance(header, IccProfileHeader)

    def test_header(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            header = p.header
            assert header.size > 0
            assert header.magic == 0x61637370  # 'acsp'

    def test_header_named_tuple(self, srgb_profile_path):
        """IccProfileHeader should be comparable."""
        with IccProfile(srgb_profile_path) as p:
            h1 = p.header
            h2 = p.header
            assert h1 == h2
            assert h1.size == h2.size
            assert h1.version == h2.version

    def test_header_version_string(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            ver = p.header.version_string
            assert isinstance(ver, str)
            parts = ver.split(".")
            assert len(parts) == 3

    def test_header_color_space_name(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            name = p.header.color_space_name
            assert isinstance(name, str)

    def test_color_space_property(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            cs = p.color_space
            assert isinstance(cs, (ColorSpace, int))

    def test_version_string(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            ver = p.version_string
            assert isinstance(ver, str)
            parts = ver.split(".")
            assert len(parts) == 3

    def test_repr(self, srgb_profile_path):
        with IccProfile(srgb_profile_path) as p:
            r = repr(p)
            assert "IccProfile" in r

    def test_read_vs_open(self, srgb_profile_path):
        """Both lazy=True and lazy=False should work."""
        with IccProfile(srgb_profile_path, lazy=True) as p1:
            h1 = p1.header
        with IccProfile(srgb_profile_path, lazy=False) as p2:
            h2 = p2.header
        assert h1.size == h2.size

    def test_open_profile_function(self, srgb_profile_path):
        p = open_profile(srgb_profile_path)
        assert p.is_valid
        p.close()

    def test_read_profile_function(self, srgb_profile_path):
        p = read_profile(srgb_profile_path)
        assert p.is_valid
        p.close()


# ---------------------------------------------------------------------------
# IccCmm tests
# ---------------------------------------------------------------------------

class TestIccCmm:
    def test_bispectral_gray_input(self):
        np = pytest.importorskip("numpy")

        path = Path(TESTING_DIR) / "Spectral/bispectral/gray-bs0004.icc"
        assert validate_profile(path.read_bytes()).status == ValidationStatus.OK
        with IccProfile(path) as profile:
            header = profile.header
        assert header.color_space == ColorSpace.Gray
        assert header.spectral_pcs == 0x62730004  # bs0004
        # The binding exposes the encoded binary16 endpoints (400 and 700 nm).
        expected_range = {"start": 0x5E40, "end": 0x6178, "steps": 2}
        assert header.spectral_range == expected_range
        assert header.bi_spectral_range == expected_range

        # The companion TIFF's four grayscale codes feed a 1-to-4 D2B3 matrix.
        gray = np.array([[0], [64], [128], [255]], dtype=np.float32) / 255
        with IccCmm(dst_space=header.spectral_pcs) as cmm:
            cmm.attach(path, intent=Intent.AbsoluteColorimetric, lut_type=LutType.Spectral)
            cmm.begin()
            assert (cmm.src_channels, cmm.dst_channels) == (1, 4)
            spectra = cmm.apply_ndarray(gray)
        np.testing.assert_allclose(spectra, gray * [1, 0, 0.1, 1], rtol=1e-6)

    @pytest.mark.parametrize("use_handle", [False, True])
    def test_batch_sizes_preserve_python_width(self, use_handle):
        np = pytest.importorskip("numpy")
        profile = find_test_profile("sRGB_v4_ICC_preference.icc")
        assert profile is not None
        with IccCmm() as cmm:
            cmm.attach(profile)
            cmm.attach(profile)
            cmm.begin()
            transform = cmm.get_apply() if use_handle else cmm
            try:
                source = [0.25] * cmm.src_channels
                expected = transform.apply(source)
                assert np.allclose(transform.apply_multi([source, source]),
                                   [expected, expected])
                pixels = np.array([source, source], dtype=np.float32)
                assert np.allclose(transform.apply_ndarray(pixels),
                                   [expected, expected])
                assert transform.apply_multi([]) == []
                empty = np.empty((0, cmm.src_channels), dtype=np.float32)
                assert transform.apply_ndarray(empty).shape == (0, cmm.dst_channels)
                with pytest.raises(ValueError, match="source channels"):
                    transform.apply_ndarray(
                        np.empty((0, cmm.src_channels + 1), dtype=np.float32))

                if np.intp().itemsize < 8:
                    return

                class OversizedSequence:
                    def __len__(self):
                        return 0x100000001

                    def __getitem__(self, index):
                        raise AssertionError("Oversized batch must not be accessed")

                with pytest.raises(OverflowError, match="Too many pixels"):
                    transform.apply_multi(OversizedSequence())
                # Only metadata is large: the guard must reject it before any
                # allocation or access to the backing single-pixel buffer.
                oversized = np.lib.stride_tricks.as_strided(
                    pixels[:1], shape=(0x100000001, cmm.src_channels),
                    strides=pixels.strides)
                with pytest.raises(OverflowError, match="Too many pixels"):
                    transform.apply_ndarray(oversized)
                # Previously narrowing this dimension to int wrapped it back
                # to the expected channel count and accepted the empty batch.
                wide = np.empty((0, 0x100000000 + cmm.src_channels), dtype=np.float32)
                with pytest.raises(ValueError, match="source channels"):
                    transform.apply_ndarray(wide)
            finally:
                if use_handle:
                    transform.close()

    def test_create_cmm(self):
        cmm = IccCmm()
        assert not cmm.is_ready
        cmm.close()

    def test_context_manager(self):
        with IccCmm() as cmm:
            assert not cmm.is_ready

    def test_bool(self):
        cmm = IccCmm()
        assert bool(cmm)
        cmm.close()
        assert not bool(cmm)

    def test_repr_before_begin(self):
        cmm = IccCmm()
        assert "not initialized" in repr(cmm)

    def test_apply_without_begin(self):
        cmm = IccCmm()
        with pytest.raises(IccCmmError, match="not yet initialized"):
            cmm.apply([0.5, 0.3, 0.1])

    def test_channels_without_begin(self):
        cmm = IccCmm()
        with pytest.raises(IccCmmError, match="not yet initialized"):
            _ = cmm.src_channels

    def test_attach_nonexistent_profile(self):
        cmm = IccCmm()
        with pytest.raises(IccCmmError):
            cmm.attach("/nonexistent/profile.icc")
