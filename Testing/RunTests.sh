#!/bin/sh
#################################################################################
# Testing/RunTests.sh | iccDEV Project
# Copyright (C) 2024-2026 The International Color Consortium.
#                                        All rights reserved.
#
#  Last Updated: 2026-04-09
#
# Run from Testing/ after CreateAllProfiles.sh.
# A zero process status is required; color values are not compared here.
#################################################################################
set -e

echo "====================== Entering Testing/RunTests.sh =========================="
command -v iccApplyNamedCmm
command -v iccApplySearch
command -v iccApplyProfiles
command -v iccApplyToLink
command -v iccFromCube
command -v iccToJson
command -v iccFromJson
command -v iccToXml
command -v iccFromXml
command -v iccDumpProfile
command -v iccPawgReport
command -v iccTiffDump
command -v iccSpecSepToTiff
command -v iccProfileVisualize
command -v iccProfileVisualizePlot
command -v iccBenchApply

echo "==========================================================================="
echo "Test CalcElement Operations return of zero's indicates that something bad happened"
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalcTest.icc 3 sRGB_v4_ICC_preference.icc 3

echo "==========================================================================="
echo "Test Extended CalcElement Operations return of zero's indicates that something bad happened"
iccApplyNamedCmm Calc/srgbCalcTest.txt 2 0 Calc/srgbCalc++Test.icc 3 sRGB_v4_ICC_preference.icc 3

echo "==========================================================================="
echo "Test NamedColor"
iccApplyNamedCmm --help
iccApplySearch --help
iccApplyNamedCmm Named/NamedColorTest.txt 2 0 Named/NamedColor.icc 3 -pcc PCC/Lab_float-D50_2deg.icc sRGB_v4_ICC_preference.icc 1

echo "==========================================================================="
echo "Test Silver over gray (spcg) and black (spcb)"
iccFromJson Named/NamedColorSilverOverGray.json Named/NamedColorSilverOverGray-json.icc
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray.icc 2000003
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 1000003
# Match the white-background spectrum among six names and read the matched name's Lab values.
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0:6 1 Named/NamedColorSilverOverGray.icc 103 Named/NamedColor.icc 103 Named/NamedColorSilverOverGray-json.icc 91
# Resolve Silver through the Lab PCS in the opposite profile order.
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 93 Named/NamedColorSilverOverGray.icc 93
set -x
iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 0 1 Named/NamedColorSilverOverGray-json.icc 93 Named/NamedColorSilverOverGray.icc 93
set +x
iccDumpProfile -v Named/NamedColorSilverOverGray.icc ALL
iccToXml Named/NamedColorSilverOverGray-json.icc Named/generated-Silver.xml
iccToJson Named/NamedColorSilverOverGray.icc Named/generated-Silver.json
iccPawgReport --json Named/NamedColorSilverOverGray.icc

# Exercise namedColor2 XML serialization using the generated v4 profile.
iccToXml Named/NamedColorV4.icc Named/generated-NamedColorV4.xml

echo "==========================================================================="
echo "Test NamedColor with D93 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D93 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D65 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D65 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D50 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with D50 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with Illuminant A 2degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test NamedColor with Illuminant A 10degree"
iccApplyNamedCmm Named/NamedColorTest.txt 3 0 Named/NamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_10deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test Grayscale GSDF Display link profile with ambient luminance of 20cd/m^2"
iccApplyNamedCmm Display/GrayTest.txt 3 0 -ENV:ambL 20 Display/GrayGSDF.icc 0

echo "==========================================================================="
echo "Test RGB GSDF Display link profile with ambient luminant of 30cd/m^2"
iccApplyNamedCmm Display/RgbTest.txt 3 0 -ENV:ambL 30 Display/RgbGSDF.icc 0

echo "==========================================================================="
echo "Test Fluorescent Color under D93"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent Color under D65"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D65_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_10deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Fluorescent under Illuminant A"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/FluorescentNamedColor.icc 3 -pcc PCC/Spec400_10_700-IllumA_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
# Same colours and the same chain as the Fluorescent cases above, but the spectral PCS
# is a sparse matrix rather than a dense bi-spectral grid, so this drives
# CIccPcsStepSrcSparseMatrix.  The two profiles encode the same colours, so the output
# should track the Fluorescent output closely, allowing for the sparse profile storing
# its matrices in quantised UInt8/UInt16 encodings.
echo "Test Sparse Matrix Named Color under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColor.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
# The same profile plus an authored 50% tint matrix, which is the midpoint of each
# colour's tint-zero and full-tint matrices (plus one tiny off-diagonal probe entry so
# the two matrices differ in sparsity).  Its output should match the run above at every
# tint; the 0.5 rows are the interesting ones, authored here and interpolated there.
echo "Test Sparse Matrix Named Color with authored 50% tint step under D50"
iccApplyNamedCmm Named/FluorescentNamedColorTest.txt 2 0 Named/SparseMatrixNamedColorTint.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc SpecRef/SixChanCameraRef.icc 1

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera"
iccApplyNamedCmm SpecRef/sixChanTest.txt 2 0 SpecRef/SixChanCameraRef.icc 3 PCC/Spec400_10_700-D50_2deg-Abs.icc 3

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera to Lab"
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D50_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test Six Channel Reflectance Camera reflectance under D93 to Lab"
iccApplyNamedCmm SpecRef/sixChanTest.txt 3 0 SpecRef/SixChanCameraRef.icc 3 -pcc PCC/Spec400_10_700-D93_2deg-Abs.icc PCC/Lab_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test 380_5_780 Reflectance under D50 to XYZ"
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_5_780.txt 1 0 PCC/Spec380_5_780-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3

echo "==========================================================================="
echo "Test 380_10_730 Reflectance under D50 to XYZ"
iccApplyNamedCmm ApplyDataFiles/cc_ref-380_10_730.txt 1 0 PCC/Spec380_10_730-D50_2deg.icc 3 PCC/XYZ_float-D50_2deg.icc 3

echo "==========================================================================="
echo "CalcElement based aRGB profile test"
iccApplyNamedCmm -debugcalc Calc/srgbCalcTest.txt 3 0 Calc/argbCalc.icc 1

echo "==========================================================================="
echo "Exercise JSON conversion (content parity is not asserted here)"
iccToJson sRGB_v4_ICC_preference.icc JsonCli/generated-sRGB-v4.json
iccFromJson JsonCli/generated-sRGB-v4.json JsonCli/generated-sRGB-v4.icc

echo "==========================================================================="
echo "Exercise authored Format JSON and XML profiles"
iccFromJson Format/acs-bookends-coverage.json Format/generated-acs-bookends-json.icc
iccFromJson Format/compressed-text-coverage.json Format/generated-compressed-text-json.icc
iccFromJson Format/dict-localization-coverage.json Format/generated-dict-localization-json.icc
iccFromJson Format/format-feature-coverage.json Format/generated-format-feature-json.icc
iccFromJson Format/metadata-numeric-coverage.json Format/generated-metadata-numeric-json.icc
iccFromJson Format/response-curve-coverage.json Format/generated-response-curve-json.icc
iccFromJson Format/sequence-metadata-coverage.json Format/generated-sequence-metadata-json.icc
iccFromXml Format/acs-bookends-coverage.xml Format/generated-acs-bookends-xml.icc
iccFromXml Format/compressed-text-coverage.xml Format/generated-compressed-text-xml.icc
iccFromXml Format/dict-localization-coverage.xml Format/generated-dict-localization-xml.icc
iccFromXml Format/format-feature-coverage.xml Format/generated-format-feature-xml.icc
iccFromXml Format/metadata-numeric-coverage.xml Format/generated-metadata-numeric-xml.icc
iccFromXml Format/response-curve-coverage.xml Format/generated-response-curve-xml.icc
iccFromXml Format/sequence-metadata-coverage.xml Format/generated-sequence-metadata-xml.icc
iccFromXml Format/u16fixed16-xml-precision-coverage.xml Format/generated-u16fixed16-xml-precision.icc
iccToJson Format/generated-acs-bookends-xml.icc Format/generated-acs-bookends-from-xml.json
iccToJson Format/generated-compressed-text-xml.icc Format/generated-compressed-text-from-xml.json
iccToJson Format/generated-dict-localization-xml.icc Format/generated-dict-localization-from-xml.json
iccToJson Format/generated-format-feature-xml.icc Format/generated-format-feature-from-xml.json
iccToJson Format/generated-metadata-numeric-xml.icc Format/generated-metadata-numeric-from-xml.json
iccToJson Format/generated-response-curve-xml.icc Format/generated-response-curve-from-xml.json
iccToJson Format/generated-sequence-metadata-xml.icc Format/generated-sequence-metadata-from-xml.json
iccToJson Format/generated-u16fixed16-xml-precision.icc Format/generated-u16fixed16-from-xml.json
iccToXml Format/generated-acs-bookends-json.icc Format/generated-acs-bookends-from-json.xml
iccToXml Format/generated-compressed-text-json.icc Format/generated-compressed-text-from-json.xml
iccToXml Format/generated-dict-localization-json.icc Format/generated-dict-localization-from-json.xml
iccToXml Format/generated-format-feature-json.icc Format/generated-format-feature-from-json.xml
iccToXml Format/generated-metadata-numeric-json.icc Format/generated-metadata-numeric-from-json.xml
iccToXml Format/generated-response-curve-json.icc Format/generated-response-curve-from-json.xml
iccToXml Format/generated-sequence-metadata-json.icc Format/generated-sequence-metadata-from-json.xml

echo "Reimport localized text after XML and JSON conversion (#1199)"
iccFromJson Format/generated-dict-localization-from-xml.json Format/generated-dict-localization-via-json.icc
iccFromXml Format/generated-dict-localization-from-json.xml Format/generated-dict-localization-via-xml.icc
iccDumpProfile -v Format/generated-dict-localization-via-json.icc desc
iccDumpProfile Format/generated-dict-localization-via-xml.icc dct1

echo "Check measurement flare after XML and JSON conversion (#3218)"
iccFromJson Format/generated-metadata-numeric-from-xml.json Format/generated-metadata-numeric-via-json.icc
iccFromXml Format/generated-metadata-numeric-from-json.xml Format/generated-metadata-numeric-via-xml.icc
iccDumpProfile Format/generated-metadata-numeric-via-json.icc meas
iccDumpProfile Format/generated-metadata-numeric-via-xml.icc meas

echo "==========================================================================="
echo "Exercise calculator, spectral, tone-map, and multichannel JSON elements"
iccToJson Calc/srgbCalcTest.icc Format/generated-srgb-calc.json
iccFromJson Format/generated-srgb-calc.json Format/generated-srgb-calc.icc
iccToJson Display/SpectralObserverElements.icc Format/generated-spectral-observers.json
iccFromJson Format/generated-spectral-observers.json Format/generated-spectral-observers.icc
iccToJson HDR/BT2100HlgFullScene.icc Format/generated-hlg-scene.json
iccFromJson Format/generated-hlg-scene.json Format/generated-hlg-scene.icc
iccToJson Overprint/17ChanPart1.icc Format/generated-17chan-overprint.json
iccFromJson Format/generated-17chan-overprint.json Format/generated-17chan-overprint.icc

echo "==========================================================================="
echo "Test MPE CLUT interpolation (#3225) for XML and JSON profiles"
iccFromJson CLUT/nonlinear15.json CLUT/nonlinear15-json.icc
set -x
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15-json.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15-json.icc 0
iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 0 CLUT/nonlinear15-json.icc 0
iccApplyNamedCmm --table CLUT/nonlinear15.txt 3:10:14 1 CLUT/nonlinear15.icc 0
iccFromCube CLUT/pairwise.cube CLUT/generated-pairwise.icc
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm CLUT/nonlinear15.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 0 CLUT/generated-pairwise.icc 0
iccApplyNamedCmm ApplyDataFiles/rgbFloat.txt 3:10:14 1 CLUT/generated-pairwise.icc 0
set +x

echo "==========================================================================="
echo "Exercise standalone XML and JSON profiles missing from the coverage scripts"
iccFromXml CLUT/avx2-3d-8-output.xml CLUT/generated-avx2-3d-8.icc
iccFromXml CLUT/avx2-3d-9-output.xml CLUT/generated-avx2-3d-9.icc
iccFromXml CLUT/avx2-3d-11-output.xml CLUT/generated-avx2-3d-11.icc
iccFromXml CLUT/avx2-3d-14-output.xml CLUT/generated-avx2-3d-14.icc
iccFromXml CLUT/avx2-3d-15-output.xml CLUT/generated-avx2-3d-15.icc
iccFromXml Display/Rec2100HlgFullCC.xml Display/Rec2100HlgFullCC.icc
iccFromXml Display/Rec2100HlgFullNC.xml Display/Rec2100HlgFullNC.icc
iccFromXml PCC/CustomLab_int-D65_2deg.xml PCC/CustomLab_int-D65_2deg.icc
iccFromXml PCC/CustomObserverLab_int-D65_2deg.xml PCC/CustomObserverLab_int-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat1Lab-D50_2deg.xml PCC/CustomObservers/Cat1Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat1Lab-D65_2deg.xml PCC/CustomObservers/Cat1Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat2Lab-D50_2deg.xml PCC/CustomObservers/Cat2Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat2Lab-D65_2deg.xml PCC/CustomObservers/Cat2Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat3Lab-D50_2deg.xml PCC/CustomObservers/Cat3Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat3Lab-D65_2deg.xml PCC/CustomObservers/Cat3Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat4Lab-D50_2deg.xml PCC/CustomObservers/Cat4Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat4Lab-D65_2deg.xml PCC/CustomObservers/Cat4Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat5Lab-D50_2deg.xml PCC/CustomObservers/Cat5Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat5Lab-D65_2deg.xml PCC/CustomObservers/Cat5Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat6Lab-D50_2deg.xml PCC/CustomObservers/Cat6Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat6Lab-D65_2deg.xml PCC/CustomObservers/Cat6Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat7Lab-D50_2deg.xml PCC/CustomObservers/Cat7Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat7Lab-D65_2deg.xml PCC/CustomObservers/Cat7Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat8Lab-D50_2deg.xml PCC/CustomObservers/Cat8Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat8Lab-D65_2deg.xml PCC/CustomObservers/Cat8Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat9Lab-D50_2deg.xml PCC/CustomObservers/Cat9Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat9Lab-D65_2deg.xml PCC/CustomObservers/Cat9Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Cat10Lab-D50_2deg.xml PCC/CustomObservers/Cat10Lab-D50_2deg.icc
iccFromXml PCC/CustomObservers/Cat10Lab-D65_2deg.xml PCC/CustomObservers/Cat10Lab-D65_2deg.icc
iccFromXml PCC/CustomObservers/Lab2015-D50_2deg.xml PCC/CustomObservers/Lab2015-D50_2deg.icc
iccFromXml PCC/CustomObservers/Lab2015-D65_2deg.xml PCC/CustomObservers/Lab2015-D65_2deg.icc
iccFromXml Spectral/bispectral/gray-bs0004.xml Spectral/bispectral/generated-gray-bs0004.icc
iccFromJson sRGB_v4_ICC_preference.json JsonCli/generated-sRGB-authored.icc

echo "==========================================================================="
echo "Apply generated ICC v2 profiles through their legacy transform paths"
iccApplyNamedCmm Display/GrayTest.txt 3 0 V2/v2GrayTRC.icc 1
iccApplyNamedCmm Display/GrayTest.txt 3 0 V2/v2GrayTRCLab.icc 1
iccApplyNamedCmm JsonCli/cli-float.txt 3 0 V2/v2RgbLut8.icc 1
iccApplyNamedCmm JsonCli/cli-float.txt 3 0 V2/v2RgbMatrixTRC.icc 1
iccApplyNamedCmm hybrid/Data/cmykGrays.txt 3 0 V2/v2CmykLut16.icc 1

echo "==========================================================================="
echo "Exercise positive Spectral TIFF inspection and separation paths"
# The four-channel MCS selector uses just the CMYK base of the six-sample TIFF.
iccApplyProfiles -threads 0 mcs/CMYKSS-Numbered-Overprint.tif mcs/generated-cmyk-preview.tif 1 0 1 0 1 mcs/Flexo-CMYKOGP/4ChanSelect-MID.icc 0 mcs/18ChanWithSpots-MVIS.icc 0 sRGB_v4_ICC_preference.icc 1
iccTiffDump --evidence-json --list-directories Spectral/ifd/gray-subifd.tif
iccTiffDump Spectral/numeric/rgba-f16.tif
iccTiffDump Spectral/volume/rgba-lzw-predictor2-z2.tif
iccTiffDump Spectral/metadata/ycbcr-jpeg.tif
iccTiffDump --list-directories Spectral/ifd/bigtiff-multi-four-band.tif
iccTiffDump Spectral/layout/rgba-be.tif
iccTiffDump Spectral/layout/rgba-separate.tif
iccTiffDump Spectral/orientation/rgba-o6.tif
iccTiffDump Spectral/bispectral/gray-bs0004.tif Spectral/generated-gray-bs0004.icc
iccTiffDump Spectral/rgb/rgba-u8-profiled.tif Spectral/generated-rgba.icc
# Split requires new destinations, even when retrying after a partial run.
testing_dir=$PWD
split_dir=$(mktemp -d "$testing_dir/Spectral/split.XXXXXXXX")
trap 'cd "$testing_dir" && rm -rf -- "${split_dir:?}"' EXIT
cd "$split_dir"
iccSpecSepToTiff --split ../rgb/rgba-u8-profiled.tif rgba
iccSpecSepToTiff --split --all-ifds ../ifd/bigtiff-multi-four-band.tif bigtiff
iccSpecSepToTiff --split --ifd-range 1:2 ../ifd/mixed-three-ifds.tif mixed-range
iccSpecSepToTiff --split --ifd 2 ../ifd/mixed-three-ifds.tif mixed-ifd2
iccSpecSepToTiff --split ../volume/rgba-lzw-predictor2-z2.tif volume
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha ../generated-rgba-rebuilt.tif 0 0 rgba/band_ 1 4 1 ../generated-rgba.icc
iccSpecSepToTiff --photometric rgb --extra-sample unassociated-alpha --tiles 16 16 --bigtiff ../generated-volume-rebuilt.tif 1 0 volume/band_ 1 4 1
cd "$testing_dir"
iccSpecSepToTiff --tiles 32 16 --bigtiff Spectral/generated-minwhite-big.tif 1 0 Spectral/gray/minwhite_ 1 1 1
iccSpecSepToTiff --ifd 1 Spectral/generated-subifd.tif 0 0 Spectral/ifd/gray-two-main-subifd_ 1 1 1

echo "==========================================================================="
echo "Test iccProfileVisualize with sRGBv4_preference"
iccProfileVisualize sRGB_v4_ICC_preference.icc

echo "==========================================================================="
echo "Exercise the benchmark and independent profile plot tools"
iccBenchApply -suite -pixels 1024 -repeats 1 -threads 1
iccProfileVisualizePlot sRGB_v4_ICC_preference.icc

echo "==========================================================================="
echo "Exercise selected JSON and direct CLI cases"
# Inputs are in JsonCli; generated profiles come from CreateAllProfiles.sh.
# 001: encoding=value
iccApplyNamedCmm -cfg JsonCli/case-001.json
# 003: encoding=unitFloat
iccApplyNamedCmm -cfg JsonCli/case-003.json
# 004: encoding=percent
iccApplyNamedCmm -cfg JsonCli/case-004.json
# 007: encoding=16BitV2
iccApplyNamedCmm -cfg JsonCli/case-007.json
# 025: write color data to a file
iccApplyNamedCmm -cfg JsonCli/case-025.json
# 032: intent=3
iccApplyNamedCmm -cfg JsonCli/case-032.json
# 049: iccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-049.json
# 050: pccEnvVars
iccApplyNamedCmm -cfg JsonCli/case-050.json
# 052: pccFile=sRGB
iccApplyNamedCmm -cfg JsonCli/case-052.json
# 054: 2-profile chain
iccApplyNamedCmm -cfg JsonCli/case-054.json
# 055: mixed intent and interpolation, with one request per profile
set -x
iccApplyNamedCmm -cfg JsonCli/case-055.json
iccApplyNamedCmm --table -cfg JsonCli/case-055.json
set +x
# 059: colorData.encoding=16Bit
iccApplyNamedCmm -cfg JsonCli/case-059.json
# 066: search: adjustPcsLuminance=true
iccApplySearch -cfg JsonCli/case-066.json
# 067: search: useV5SubProfile=true
iccApplySearch -cfg JsonCli/case-067.json
# 068: search: initial.interpolation
iccApplySearch -cfg JsonCli/case-068.json
# 069: search: pccWeights with weight=1.0
iccApplySearch -cfg JsonCli/case-069.json
# 070: search: 8Bit encoding
iccApplySearch -cfg JsonCli/case-070.json
# 071 and 072: TIFF output encoding from JSON
iccApplyProfiles -cfg JsonCli/case-071.json
iccApplyProfiles -cfg JsonCli/case-072.json
# 080: inline float input and output
iccApplyNamedCmm -cfg JsonCli/case-080.json
# 081: empty data array
iccApplyNamedCmm -cfg JsonCli/case-081.json
# 083: all fields set
iccApplyNamedCmm -cfg JsonCli/case-083.json
# 084: all booleans true
iccApplyNamedCmm -cfg JsonCli/case-084.json
set -x
# 087: srcFile=legacy external
iccApplyNamedCmm -cfg JsonCli/case-087.json
# 088: srcFile=json external
iccApplyNamedCmm -cfg JsonCli/case-088.json
# Signed Lab, zero precision and declared widths narrower than the data.
iccApplyNamedCmm ApplyDataFiles/labValue.txt 3:2:1 0 Display/sRGB_D65_MAT.icc 1
# Relative sRGB to Lab differs by one 16-bit code in a* and b* (#3225, #3227).
iccApplyNamedCmm --table JsonCli/cli-16bit.txt 5:0:0 0 sRGB_v4_ICC_preference.icc 1
iccApplyNamedCmm --table JsonCli/cli-16bit.txt 5:0:0 1 sRGB_v4_ICC_preference.icc 1
# A calculator followed by a non-spectral three-channel profile.
iccApplyNamedCmm --table -debugcalc JsonCli/cli-16bit.txt 3 0 Calc/argbCalc.icc 1 PCC/Lab_float-D93_2deg-MAT.icc 3
iccApplySearch JsonCli/cli-16bit.txt 5:0:0 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
iccApplySearch --table --exportcfganddata JsonCli/generated-search.json JsonCli/cli-16bit.txt 5:0:0 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 --INIT 1
iccApplySearch --table --cfg JsonCli/generated-search.json
iccApplyNamedCmm --table ApplyDataFiles/labValue.txt 0 1 Named/NamedColorV4.icc 110
iccApplyNamedCmm --table hybrid/Data/cmykGrays.txt 0 1 Named/NamedColorV4.icc 130
iccApplyNamedCmm --table --exportcfganddata JsonCli/generated-silver.json Named/NamedColorSilverOnly.txt 0 1 Named/NamedColor.icc 1000003
iccApplyNamedCmm --table --cfg JsonCli/generated-silver.json
# Resample Silver over black onto the 401-channel grid (compact heading).
iccApplyNamedCmm Named/NamedColorSilverOnly.txt 3:4:1 1 Named/NamedColor.icc 1000003 PCC/Spec380_1_780-D50_2deg.icc 3
# Device channels reverse the PCS bands, so no ascending wavelength heading applies.
iccApplyNamedCmm --table Named/NamedColorSilverOnly.txt 3 1 Named/NamedColor.icc 1000003 PCC/ReverseBands.icc 3
# 091: cli: 16Bit enc(5)
iccApplyNamedCmm JsonCli/cli-16bit.txt 5 1 Display/sRGB_D65_MAT.icc 1
set +x
# 097: search cli: -debugcalc
iccApplySearch -debugcalc JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
# 105: applyProfiles: 2-profile chain real TIFF
iccApplyProfiles -cfg JsonCli/case-105.json
# 108: profiles cli: basic same-enc
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-basic.tif 0 0 0 0 1 Display/sRGB_D65_MAT.icc 1
# 110: profiles cli: 16-bit enc(2)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-8to16.tif 2 0 0 0 1 Display/sRGB_D65_MAT.icc 1
# 112: profiles cli: LZW(1)+embed(1)
iccApplyProfiles JsonCli/rgb-4x4-8bit.tif JsonCli/generated-lzw-embed.tif 1 1 0 1 1 Display/sRGB_D65_MAT.icc 1
# 114: profiles cli: 16src->float+embed
iccApplyProfiles JsonCli/rgb-4x4-16bit.tif JsonCli/generated-16to-float.tif 3 0 0 1 1 Display/sRGB_D65_MAT.icc 1
set -x
# 119: cli named: float enc(3) prec(10)
iccApplyNamedCmm JsonCli/cli-float.txt 3:10 1 Display/sRGB_D65_MAT.icc 1
# 120: cli named: BPC intent(40)
iccApplyNamedCmm JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40
# 124: search cli: BPC intent(40)
iccApplySearch JsonCli/cli-float.txt 3 1 Display/sRGB_D65_MAT.icc 40 Display/sRGB_D65_MAT.icc 40 -INIT 0
# 125: search cli: linear interp(0)
iccApplySearch JsonCli/cli-float.txt 3 0 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
iccApplySearch --table JsonCli/cli-float.txt 3 0 Display/sRGB_D65_MAT.icc 1 Display/sRGB_D65_MAT.icc 1 -INIT 1
set +x
echo "[OK] Selected JSON CLI cases"

echo "==========================================================================="
echo "Exercise ICC to cube, DeviceLink, and cube to ICC conversions"
set -x
iccApplyToLink --help
iccApplyToLink Cube/generated-sRGB-v4.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccFromCube Cube/generated-sRGB-v4.cube Cube/generated-sRGB-v4.cube.icc
iccApplyToLink Cube/generated-sRGB-v4-link.icc 0 17 0 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccApplyToLink Cube/generated-sRGB-v5-link.icc 0 17 1 ci-code-coverage 0.0 1.0 0 1 sRGB_v4_ICC_preference.icc 2
iccFromCube Cube/domain.cube Cube/generated-domain.icc
iccFromCube Cube/input-range.cube Cube/generated-input-range.icc
# Samples below the float32 range round to signed zero or a subnormal.
iccFromCube Cube/underflow-samples.cube Cube/generated-underflow-samples.icc
# #3096: both bounds would round to zero at the requested sample precision.
iccApplyToLink Cube/generated-range.cube 1 2 0 range 0.125 0.25 0 1 sRGB_v4_ICC_preference.icc 1
iccFromCube Cube/generated-range.cube Cube/generated-range.icc
iccDumpProfile -v 100 Cube/generated-range.icc A2B0
iccApplyToLink Cube/generated-xclr-in.icc 0 2 0 input 0 1 1 1 CLUT/xclr-input.icc 0
iccApplyToLink Cube/generated-xclr-out.icc 0 2 0 output 0 1 1 1 CLUT/nonlinear15.icc 0
iccDumpProfile -v Cube/generated-xclr-in.icc
iccDumpProfile -v Cube/generated-xclr-out.icc
# Both V4 DeviceLink tables must contain Lab, even when both endpoints use XYZ.
iccFromJson CLUT/xclr-xyz.json CLUT/xclr-xyz.icc
iccApplyToLink Cube/generated-xclr-xyz.icc 0 2 0 xyz 0 1 1 1 CLUT/xclr-xyz.icc 0 CLUT/xclr-xyz.icc 0
iccDumpProfile -v Cube/generated-xclr-xyz.icc ALL
# ICC.2:2023 8.6 recommends colorant information for these V5 endpoints.
iccApplyToLink Cube/generated-xclr-in-v5.icc 0 2 1 input 0 1 1 1 CLUT/xclr-input.icc 0
iccApplyToLink Cube/generated-xclr-out-v5.icc 0 2 1 output 0 1 1 1 CLUT/nonlinear15.icc 0
iccDumpProfile -v Cube/generated-xclr-in-v5.icc
iccDumpProfile -v Cube/generated-xclr-out-v5.icc
# #3225: compare every red-fastest grid node with the pairwise formula.
iccApplyToLink Cube/generated-linear.cube 1 5 6 pairwise 0 1 1 0 CLUT/generated-pairwise.icc 0
iccApplyToLink Cube/generated-tetra.cube 1 5 6 pairwise 0 1 1 1 CLUT/generated-pairwise.icc 0
# #3231: sample the inverse calculator through XML and a JSON round trip.
iccToJson Calc/argbCalc.icc Calc/generated-argbCalc.json
iccFromJson Calc/generated-argbCalc.json Calc/argbCalc-json.icc
iccApplyToLink Cube/generated-argbCalc.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc/argbCalc.icc 2
iccApplyToLink Cube/generated-argbCalc-json.cube 1 17 6 ci-code-coverage 0.0 1.0 0 1 Calc/argbCalc-json.icc 2
iccFromCube Cube/generated-argbCalc.cube Cube/generated-argbCalc.icc
iccDumpProfile -v Cube/generated-argbCalc.icc
set +x
echo "[OK] Cube and DeviceLink conversions"

echo "====================== Exiting Testing/RunTests.sh =========================="
