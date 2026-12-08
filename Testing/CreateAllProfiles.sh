#!/bin/sh
set -e
#################################################################################
# Testing/CreateAllProfiles.sh | iccDEV Project
# Copyright (C) 2024-2026 The International Color Consortium. 
#                                        All rights reserved.
# 
#
#  Last Updated: 2026-02-11 16:41:15 UTC by David Hoyt
#                Remove PATH
#
#
#
#
#
# Intent: iccDEV CICD
#
#
#
#
#################################################################################

# Auto-source path.sh if present (sets PATH and LD_LIBRARY_PATH/DYLD_LIBRARY_PATH)
script_dir="$(CDPATH= cd "$(dirname "$0")" && pwd)"
if [ -f "$script_dir/path.sh" ]; then
	. "$script_dir/path.sh"
fi
cd "$script_dir"

echo "====================== Entering Testing/CreateAllProfiles.sh =========================="

if [ "$#" -gt 1 ]
then
	echo "Usage: CreateAllProfiles.sh [clean]" >&2
	exit 1
elif [ "$1" = "clean" ]
then
	echo CLEANING!
elif [ "$#" -ge 1 ]
then
	echo "Usage: CreateAllProfiles.sh [clean]" >&2
	exit 1
elif ! command -v iccFromXml
then
	echo "Profile generation requires iccFromXml on PATH" >&2
	exit 1
fi

# Explicit clean lists preserve unrelated ICCs, including nested profiles.
echo "====================== Calc =========================="

cd Calc
if [ "$1" = "clean" ]
then
	rm -f \
		CameraModel.icc \
		ElevenChanKubelkaMunk.icc \
		RGBWProjector.icc \
		argbCalc.icc \
		srgbCalcTest.icc \
		srgbCalc++Test.icc \
		argbCalc-json.icc \
		generated-argbCalc.json
else
	set -x
	iccFromXml CameraModel.xml CameraModel.icc
	iccFromXml ElevenChanKubelkaMunk.xml ElevenChanKubelkaMunk.icc
	iccFromXml RGBWProjector.xml RGBWProjector.icc
	iccFromXml argbCalc.xml argbCalc.icc
	iccFromXml srgbCalcTest.xml srgbCalcTest.icc
	iccFromXml srgbCalc++Test.xml srgbCalc++Test.icc
	# calcImport.xml is not a standalone XML file
	# calcVars.xml is not a standalone XML file
	set +x
fi

echo "====================== CalcTest =========================="

cd ../CalcTest
if [ "$1" = "clean" ]
then
	rm -f calcCheckInit.icc calcExercizeOps.icc
fi
if [ "$1" != "clean" ]
then
	set -x
	# Keep the committed non-XML fixtures and replace only generated outputs.
	iccFromXml calcCheckInit.xml   calcCheckInit.icc
	iccFromXml calcExercizeOps.xml calcExercizeOps.icc
	set +x
fi

echo "====================== CLUT =========================="

cd ../CLUT
if [ "$1" = "clean" ]
then
	rm -f nonlinear15.icc nonlinear15-json.icc generated-pairwise.icc xclr-input.icc xclr-xyz.icc
else
	set -x
	iccFromXml nonlinear15.xml nonlinear15.icc
	iccFromXml xclr-input.xml xclr-input.icc
	set +x
fi

echo "====================== CMYK-3DLUTs =========================="

cd ../CMYK-3DLUTs
if [ "$1" = "clean" ]
then
	rm -f \
		CMYK-3DLUTs.icc \
		CMYK-3DLUTs2.icc
else
	set -x
	iccFromXml CMYK-3DLUTs.xml  CMYK-3DLUTs.icc
	iccFromXml CMYK-3DLUTs2.xml CMYK-3DLUTs2.icc
	set +x
fi

if [ "$1" = "clean" ]
then
	rm -f ../Cube/generated-sRGB-v4.cube ../Cube/generated-sRGB-v4.cube.icc \
		../Cube/generated-sRGB-v4-link.icc ../Cube/generated-sRGB-v5-link.icc \
		../Cube/generated-domain.icc ../Cube/generated-input-range.icc \
		../Cube/generated-underflow-samples.icc \
		../Cube/generated-range.cube ../Cube/generated-range.icc \
		../Cube/generated-xclr-in.icc ../Cube/generated-xclr-out.icc ../Cube/generated-xclr-xyz.icc \
		../Cube/generated-xclr-in-v5.icc ../Cube/generated-xclr-out-v5.icc \
		../Cube/generated-linear.cube ../Cube/generated-tetra.cube \
		../Cube/generated-argbCalc.cube ../Cube/generated-argbCalc-json.cube \
		../Cube/generated-argbCalc.icc
fi

echo "====================== Display =========================="

cd ../Display
if [ "$1" = "clean" ]
then
	rm -f \
		GrayGSDF.icc \
		LCDDisplay.icc \
		LaserProjector.icc \
		Rec2020rgbColorimetric.icc \
		Rec2020rgbSpectral.icc \
		Rec2100HlgFull.icc \
		Rec2100HlgNarrow.icc \
		RgbGSDF.icc \
		SpectralObserverElements.icc \
		SpectralRangeTags.icc \
		sRGB_D65_MAT-300cdm2.icc \
		sRGB_D65_MAT-500cdm2.icc \
		sRGB_D65_MAT.icc \
		sRGB_D65_colorimetric.icc \
		Rec2100HlgFullCC.icc \
		Rec2100HlgFullNC.icc
else
	set -x
	iccFromXml GrayGSDF.xml GrayGSDF.icc
	iccFromXml LCDDisplay.xml LCDDisplay.icc
	iccFromXml LaserProjector.xml LaserProjector.icc
	iccFromXml Rec2020rgbColorimetric.xml Rec2020rgbColorimetric.icc
	iccFromXml Rec2020rgbSpectral.xml Rec2020rgbSpectral.icc
	iccFromXml Rec2100HlgFull.xml Rec2100HlgFull.icc
	iccFromXml Rec2100HlgNarrow.xml Rec2100HlgNarrow.icc
	iccFromXml RgbGSDF.xml RgbGSDF.icc
	iccFromXml SpectralObserverElements.xml SpectralObserverElements.icc
	iccFromXml SpectralRangeTags.xml SpectralRangeTags.icc
	iccFromXml sRGB_D65_MAT-300cdm2.xml sRGB_D65_MAT-300cdm2.icc
	iccFromXml sRGB_D65_MAT-500cdm2.xml sRGB_D65_MAT-500cdm2.icc
	iccFromXml sRGB_D65_MAT.xml       sRGB_D65_MAT.icc
	iccFromXml sRGB_D65_colorimetric.xml sRGB_D65_colorimetric.icc
	set +x
fi

echo "====================== Encoding =========================="

cd ../Encoding
if [ "$1" = "clean" ]
then
	rm -f \
		ISO22028-Encoded-sRGB.icc \
		ISO22028-Encoded-bg-sRGB.icc \
		sRgbEncoding.icc \
		sRgbEncodingOverrides.icc
else
	set -x
	iccFromXml ISO22028-Encoded-sRGB.xml ISO22028-Encoded-sRGB.icc
	iccFromXml ISO22028-Encoded-bg-sRGB.xml ISO22028-Encoded-bg-sRGB.icc
	iccFromXml sRgbEncoding.xml sRgbEncoding.icc
	iccFromXml sRgbEncodingOverrides.xml sRgbEncodingOverrides.icc
	set +x
fi

echo "====================== ICS =========================="

cd ../ICS
if [ "$1" = "clean" ]
then
	rm -f \
		Lab_float-D65_2deg-Part1.icc \
		Lab_float-IllumA_2deg-Part2.icc \
		Lab_int-D65_2deg-Part1.icc \
		Lab_int-IllumA_2deg-Part2.icc \
		Rec2100HlgFull-Part1.icc \
		Rec2100HlgFull-Part2.icc \
		Rec2100HlgFull-Part3.icc \
		Spec400_10_700-D50_2deg-Part1.icc \
		Spec400_10_700-D93_2deg-Part2.icc \
		XYZ_float-D65_2deg-Part1.icc \
		XYZ_float-IllumA_2deg-Part2.icc \
		XYZ_int-D65_2deg-Part1.icc \
		XYZ_int-IllumA_2deg-Part2.icc
else
	set -x
	iccFromXml Lab_float-D65_2deg-Part1.xml    Lab_float-D65_2deg-Part1.icc
	iccFromXml Lab_float-IllumA_2deg-Part2.xml Lab_float-IllumA_2deg-Part2.icc
	iccFromXml Lab_int-D65_2deg-Part1.xml      Lab_int-D65_2deg-Part1.icc
	iccFromXml Lab_int-IllumA_2deg-Part2.xml   Lab_int-IllumA_2deg-Part2.icc
	iccFromXml Rec2100HlgFull-Part1.xml Rec2100HlgFull-Part1.icc
	iccFromXml Rec2100HlgFull-Part2.xml Rec2100HlgFull-Part2.icc
	iccFromXml Rec2100HlgFull-Part3.xml Rec2100HlgFull-Part3.icc
	iccFromXml Spec400_10_700-D50_2deg-Part1.xml Spec400_10_700-D50_2deg-Part1.icc
	iccFromXml Spec400_10_700-D93_2deg-Part2.xml Spec400_10_700-D93_2deg-Part2.icc
	iccFromXml XYZ_float-D65_2deg-Part1.xml    XYZ_float-D65_2deg-Part1.icc
	iccFromXml XYZ_float-IllumA_2deg-Part2.xml XYZ_float-IllumA_2deg-Part2.icc
	iccFromXml XYZ_int-D65_2deg-Part1.xml      XYZ_int-D65_2deg-Part1.icc
	iccFromXml XYZ_int-IllumA_2deg-Part2.xml   XYZ_int-IllumA_2deg-Part2.icc
	set +x
fi

echo "====================== Named =========================="

cd ../Named
if [ "$1" = "clean" ]
then
	rm -f \
		FluorescentNamedColor.icc \
		NamedColor.icc \
		NamedColorSilverOverGray.icc \
		SparseMatrixNamedColor.icc \
		SparseMatrixNamedColorTint.icc \
		NamedColorV4.icc \
		NamedColorSilverOverGray-json.icc
else
	set -x
	iccFromXml FluorescentNamedColor.xml FluorescentNamedColor.icc
	iccFromXml NamedColor.xml NamedColor.icc
	iccFromXml NamedColorSilverOverGray.xml NamedColorSilverOverGray.icc
	iccFromXml SparseMatrixNamedColor.xml SparseMatrixNamedColor.icc
	iccFromXml SparseMatrixNamedColorTint.xml SparseMatrixNamedColorTint.icc
	iccFromXml NamedColorV4.xml NamedColorV4.icc
	set +x
fi

echo "====================== Overprint =========================="

cd ../Overprint
if [ "$1" = "clean" ]
then
	rm -f \
		17ChanPart1.icc
else
	set -x
	iccFromXml 17ChanPart1.xml 17ChanPart1.icc
	set +x
fi

echo "====================== mcs =========================="

cd ../mcs
if [ "$1" = "clean" ]
then
	rm -f \
		17ChanWithSpots-MVIS.icc \
		18ChanWithSpots-MVIS.icc \
		6ChanSelect-MID.icc
else
	set -x
	iccFromXml 17ChanWithSpots-MVIS.xml 17ChanWithSpots-MVIS.icc
	iccFromXml 18ChanWithSpots-MVIS.xml 18ChanWithSpots-MVIS.icc
	iccFromXml 6ChanSelect-MID.xml 6ChanSelect-MID.icc
	set +x
fi

echo "====================== Flexo-CMYKOGP =========================="

cd Flexo-CMYKOGP
if [ "$1" = "clean" ]
then
	rm -f \
		4ChanSelect-MID.icc \
		4ChanLink-MLNK.icc \
		7ChanSelect-MID.icc \
		CGYK-SelectMID.icc \
		CMPK-SelectMID.icc \
		CMYK-SelectMID.icc \
		CMYKOGP-MVIS-Smooth.icc \
		OMYK-SelectMID.icc
else
	set -x
	iccFromXml 4ChanSelect-MID.xml 4ChanSelect-MID.icc
	iccFromXml 4ChanLink-MLNK.xml 4ChanLink-MLNK.icc
	iccFromXml 7ChanSelect-MID.xml 7ChanSelect-MID.icc
	iccFromXml CGYK-SelectMID.xml  CGYK-SelectMID.icc
	iccFromXml CMPK-SelectMID.xml  CMPK-SelectMID.icc
	iccFromXml CMYK-SelectMID.xml  CMYK-SelectMID.icc
	iccFromXml CMYKOGP-MVIS-Smooth.xml CMYKOGP-MVIS-Smooth.icc
	iccFromXml OMYK-SelectMID.xml  OMYK-SelectMID.icc
	set +x
fi
cd ..

echo "====================== PCC =========================="

cd ../PCC
if [ "$1" = "clean" ]
then
	rm -f \
		Lab_float-D50_2deg.icc \
		Lab_float-D93_2deg-MAT.icc \
		Lab_int-D50_2deg.icc \
		Lab_int-D65_2deg-MAT.icc \
		Lab_int-IllumA_2deg-MAT.icc \
		ReverseBands.icc \
		Spec380_10_730-D50_2deg.icc \
		Spec380_10_730-D65_2deg-MAT.icc \
		Spec380_1_780-D50_2deg.icc \
		Spec380_5_780-D50_2deg.icc \
		Spec400_10_700-B_2deg-Abs.icc \
		Spec400_10_700-B_2deg-CAM.icc \
		Spec400_10_700-B_2deg-CAT02.icc \
		Spec400_10_700-B_2deg-MAT.icc \
		Spec400_10_700-D50_10deg-Abs.icc \
		Spec400_10_700-D50_10deg-MAT.icc \
		Spec400_10_700-D50_20yo2deg-MAT.icc \
		Spec400_10_700-D50_2deg-Abs.icc \
		Spec400_10_700-D50_2deg.icc \
		Spec400_10_700-D50_40yo2deg-MAT.icc \
		Spec400_10_700-D50_60yo2deg-MAT.icc \
		Spec400_10_700-D50_80yo2deg-MAT.icc \
		Spec400_10_700-D65_10deg-Abs.icc \
		Spec400_10_700-D65_10deg-MAT.icc \
		Spec400_10_700-D65_20yo2deg-MAT.icc \
		Spec400_10_700-D65_2deg-Abs.icc \
		Spec400_10_700-D65_2deg-MAT.icc \
		Spec400_10_700-D65_40yo2deg-MAT.icc \
		Spec400_10_700-D65_60yo2deg-MAT.icc \
		Spec400_10_700-D65_80yo2deg-MAT.icc \
		Spec400_10_700-D93_10deg-Abs.icc \
		Spec400_10_700-D93_10deg-MAT.icc \
		Spec400_10_700-D93_2deg-Abs.icc \
		Spec400_10_700-D93_2deg-MAT.icc \
		Spec400_10_700-DB_2deg-Abs.icc \
		Spec400_10_700-DB_2deg-CAT02.icc \
		Spec400_10_700-DB_2deg-MAT.icc \
		Spec400_10_700-DG_2deg-Abs.icc \
		Spec400_10_700-DG_2deg-CAT02.icc \
		Spec400_10_700-DG_2deg-MAT.icc \
		Spec400_10_700-DR_2deg-Abs.icc \
		Spec400_10_700-DR_2deg-CAT02.icc \
		Spec400_10_700-DR_2deg-MAT.icc \
		Spec400_10_700-F11_2deg-CAT.icc \
		Spec400_10_700-F11_2deg-MAT.icc \
		Spec400_10_700-G_2deg-Abs.icc \
		Spec400_10_700-G_2deg-CAT02.icc \
		Spec400_10_700-G_2deg-MAT.icc \
		Spec400_10_700-IllumA_10deg-Abs.icc \
		Spec400_10_700-IllumA_10deg-MAT.icc \
		Spec400_10_700-IllumA_2deg-Abs.icc \
		Spec400_10_700-IllumA_2deg-CAT.icc \
		Spec400_10_700-IllumA_2deg-MAT.icc \
		Spec400_10_700-N_2deg-Abs.icc \
		Spec400_10_700-N_2deg-CAT02.icc \
		Spec400_10_700-N_2deg-MAT.icc \
		Spec400_10_700-R1_2deg-Abs.icc \
		Spec400_10_700-R1_2deg-CAT02.icc \
		Spec400_10_700-R1_2deg-MAT.icc \
		Spec400_10_700-R2_2deg-Abs.icc \
		Spec400_10_700-R2_2deg-CAT02.icc \
		Spec400_10_700-R2_2deg-MAT.icc \
		Spec400_10_700-Y_2deg-Abs.icc \
		Spec400_10_700-Y_2deg-CAT02.icc \
		Spec400_10_700-Y_2deg-MAT.icc \
		XYZ_float-D50_2deg.icc \
		XYZ_float-D65_2deg-MAT.icc \
		XYZ_int-D50_2deg.icc \
		XYZ_int-D65_2deg-MAT-Lvl2.icc \
		XYZ_int-D65_2deg-MAT.icc \
		CustomLab_int-D65_2deg.icc \
		CustomObserverLab_int-D65_2deg.icc \
		CustomObservers/Cat1Lab-D50_2deg.icc \
		CustomObservers/Cat1Lab-D65_2deg.icc \
		CustomObservers/Cat2Lab-D50_2deg.icc \
		CustomObservers/Cat2Lab-D65_2deg.icc \
		CustomObservers/Cat3Lab-D50_2deg.icc \
		CustomObservers/Cat3Lab-D65_2deg.icc \
		CustomObservers/Cat4Lab-D50_2deg.icc \
		CustomObservers/Cat4Lab-D65_2deg.icc \
		CustomObservers/Cat5Lab-D50_2deg.icc \
		CustomObservers/Cat5Lab-D65_2deg.icc \
		CustomObservers/Cat6Lab-D50_2deg.icc \
		CustomObservers/Cat6Lab-D65_2deg.icc \
		CustomObservers/Cat7Lab-D50_2deg.icc \
		CustomObservers/Cat7Lab-D65_2deg.icc \
		CustomObservers/Cat8Lab-D50_2deg.icc \
		CustomObservers/Cat8Lab-D65_2deg.icc \
		CustomObservers/Cat9Lab-D50_2deg.icc \
		CustomObservers/Cat9Lab-D65_2deg.icc \
		CustomObservers/Cat10Lab-D50_2deg.icc \
		CustomObservers/Cat10Lab-D65_2deg.icc \
		CustomObservers/Lab2015-D50_2deg.icc \
		CustomObservers/Lab2015-D65_2deg.icc
else
	set -x
	iccFromXml Lab_float-D50_2deg.xml Lab_float-D50_2deg.icc
	iccFromXml Lab_float-D93_2deg-MAT.xml Lab_float-D93_2deg-MAT.icc
	iccFromXml Lab_int-D50_2deg.xml Lab_int-D50_2deg.icc
	iccFromXml Lab_int-D65_2deg-MAT.xml Lab_int-D65_2deg-MAT.icc
	iccFromXml Lab_int-IllumA_2deg-MAT.xml Lab_int-IllumA_2deg-MAT.icc
	iccFromXml ReverseBands.xml ReverseBands.icc
	iccFromXml Spec380_10_730-D50_2deg.xml Spec380_10_730-D50_2deg.icc
	iccFromXml Spec380_10_730-D65_2deg-MAT.xml Spec380_10_730-D65_2deg-MAT.icc
	iccFromXml Spec380_1_780-D50_2deg.xml Spec380_1_780-D50_2deg.icc
	iccFromXml Spec380_5_780-D50_2deg.xml Spec380_5_780-D50_2deg.icc
	iccFromXml Spec400_10_700-B_2deg-Abs.xml Spec400_10_700-B_2deg-Abs.icc
	iccFromXml Spec400_10_700-B_2deg-CAM.xml Spec400_10_700-B_2deg-CAM.icc
	iccFromXml Spec400_10_700-B_2deg-CAT02.xml Spec400_10_700-B_2deg-CAT02.icc
	iccFromXml Spec400_10_700-B_2deg-MAT.xml Spec400_10_700-B_2deg-MAT.icc
	iccFromXml Spec400_10_700-D50_10deg-Abs.xml Spec400_10_700-D50_10deg-Abs.icc
	iccFromXml Spec400_10_700-D50_10deg-MAT.xml Spec400_10_700-D50_10deg-MAT.icc
	iccFromXml Spec400_10_700-D50_20yo2deg-MAT.xml Spec400_10_700-D50_20yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D50_2deg-Abs.xml Spec400_10_700-D50_2deg-Abs.icc
	iccFromXml Spec400_10_700-D50_2deg.xml Spec400_10_700-D50_2deg.icc
	iccFromXml Spec400_10_700-D50_40yo2deg-MAT.xml Spec400_10_700-D50_40yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D50_60yo2deg-MAT.xml Spec400_10_700-D50_60yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D50_80yo2deg-MAT.xml Spec400_10_700-D50_80yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D65_10deg-Abs.xml Spec400_10_700-D65_10deg-Abs.icc
	iccFromXml Spec400_10_700-D65_10deg-MAT.xml Spec400_10_700-D65_10deg-MAT.icc
	iccFromXml Spec400_10_700-D65_20yo2deg-MAT.xml Spec400_10_700-D65_20yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D65_2deg-Abs.xml Spec400_10_700-D65_2deg-Abs.icc
	iccFromXml Spec400_10_700-D65_2deg-MAT.xml Spec400_10_700-D65_2deg-MAT.icc
	iccFromXml Spec400_10_700-D65_40yo2deg-MAT.xml Spec400_10_700-D65_40yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D65_60yo2deg-MAT.xml Spec400_10_700-D65_60yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D65_80yo2deg-MAT.xml Spec400_10_700-D65_80yo2deg-MAT.icc
	iccFromXml Spec400_10_700-D93_10deg-Abs.xml Spec400_10_700-D93_10deg-Abs.icc
	iccFromXml Spec400_10_700-D93_10deg-MAT.xml Spec400_10_700-D93_10deg-MAT.icc
	iccFromXml Spec400_10_700-D93_2deg-Abs.xml Spec400_10_700-D93_2deg-Abs.icc
	iccFromXml Spec400_10_700-D93_2deg-MAT.xml Spec400_10_700-D93_2deg-MAT.icc
	iccFromXml Spec400_10_700-DB_2deg-Abs.xml Spec400_10_700-DB_2deg-Abs.icc
	iccFromXml Spec400_10_700-DB_2deg-CAT02.xml Spec400_10_700-DB_2deg-CAT02.icc
	iccFromXml Spec400_10_700-DB_2deg-MAT.xml Spec400_10_700-DB_2deg-MAT.icc
	iccFromXml Spec400_10_700-DG_2deg-Abs.xml Spec400_10_700-DG_2deg-Abs.icc
	iccFromXml Spec400_10_700-DG_2deg-CAT02.xml Spec400_10_700-DG_2deg-CAT02.icc
	iccFromXml Spec400_10_700-DG_2deg-MAT.xml Spec400_10_700-DG_2deg-MAT.icc
	iccFromXml Spec400_10_700-DR_2deg-Abs.xml Spec400_10_700-DR_2deg-Abs.icc
	iccFromXml Spec400_10_700-DR_2deg-CAT02.xml Spec400_10_700-DR_2deg-CAT02.icc
	iccFromXml Spec400_10_700-DR_2deg-MAT.xml Spec400_10_700-DR_2deg-MAT.icc
	iccFromXml Spec400_10_700-F11_2deg-CAT.xml Spec400_10_700-F11_2deg-CAT.icc
	iccFromXml Spec400_10_700-F11_2deg-MAT.xml Spec400_10_700-F11_2deg-MAT.icc
	iccFromXml Spec400_10_700-G_2deg-Abs.xml Spec400_10_700-G_2deg-Abs.icc
	iccFromXml Spec400_10_700-G_2deg-CAT02.xml Spec400_10_700-G_2deg-CAT02.icc
	iccFromXml Spec400_10_700-G_2deg-MAT.xml Spec400_10_700-G_2deg-MAT.icc
	iccFromXml Spec400_10_700-IllumA_10deg-Abs.xml Spec400_10_700-IllumA_10deg-Abs.icc
	iccFromXml Spec400_10_700-IllumA_10deg-MAT.xml Spec400_10_700-IllumA_10deg-MAT.icc
	iccFromXml Spec400_10_700-IllumA_2deg-Abs.xml Spec400_10_700-IllumA_2deg-Abs.icc
	iccFromXml Spec400_10_700-IllumA_2deg-CAT.xml Spec400_10_700-IllumA_2deg-CAT.icc
	iccFromXml Spec400_10_700-IllumA_2deg-MAT.xml Spec400_10_700-IllumA_2deg-MAT.icc
	iccFromXml Spec400_10_700-N_2deg-Abs.xml Spec400_10_700-N_2deg-Abs.icc
	iccFromXml Spec400_10_700-N_2deg-CAT02.xml Spec400_10_700-N_2deg-CAT02.icc
	iccFromXml Spec400_10_700-N_2deg-MAT.xml Spec400_10_700-N_2deg-MAT.icc
	iccFromXml Spec400_10_700-R1_2deg-Abs.xml Spec400_10_700-R1_2deg-Abs.icc
	iccFromXml Spec400_10_700-R1_2deg-CAT02.xml Spec400_10_700-R1_2deg-CAT02.icc
	iccFromXml Spec400_10_700-R1_2deg-MAT.xml Spec400_10_700-R1_2deg-MAT.icc
	iccFromXml Spec400_10_700-R2_2deg-Abs.xml Spec400_10_700-R2_2deg-Abs.icc
	iccFromXml Spec400_10_700-R2_2deg-CAT02.xml Spec400_10_700-R2_2deg-CAT02.icc
	iccFromXml Spec400_10_700-R2_2deg-MAT.xml Spec400_10_700-R2_2deg-MAT.icc
	iccFromXml Spec400_10_700-Y_2deg-Abs.xml Spec400_10_700-Y_2deg-Abs.icc
	iccFromXml Spec400_10_700-Y_2deg-CAT02.xml Spec400_10_700-Y_2deg-CAT02.icc
	iccFromXml Spec400_10_700-Y_2deg-MAT.xml Spec400_10_700-Y_2deg-MAT.icc
	iccFromXml XYZ_float-D50_2deg.xml XYZ_float-D50_2deg.icc
	iccFromXml XYZ_float-D65_2deg-MAT.xml XYZ_float-D65_2deg-MAT.icc
	iccFromXml XYZ_int-D50_2deg.xml XYZ_int-D50_2deg.icc
	iccFromXml XYZ_int-D65_2deg-MAT-Lvl2.xml XYZ_int-D65_2deg-MAT-Lvl2.icc
	iccFromXml XYZ_int-D65_2deg-MAT.xml XYZ_int-D65_2deg-MAT.icc
	set +x
fi

echo "====================== SpecRef =========================="

cd ../SpecRef
if [ "$1" = "clean" ]
then
	rm -f \
		argbRef.icc \
		SixChanCameraRef.icc \
		SixChanInputRef.icc \
		srgbRef.icc \
		RefDecC.icc \
		RefDecH.icc \
		RefIncW.icc
else
	set -x
	iccFromXml argbRef.xml argbRef.icc
	iccFromXml SixChanCameraRef.xml SixChanCameraRef.icc
	iccFromXml SixChanInputRef.xml  SixChanInputRef.icc
	iccFromXml srgbRef.xml srgbRef.icc
	iccFromXml RefDecC.xml RefDecC.icc
	iccFromXml RefDecH.xml RefDecH.icc
	iccFromXml RefIncW.xml RefIncW.icc
	# RefEstimationImport.xml is not a standalone XML file
	set +x
fi
cd ..

echo "====================== HDR =========================="

cd HDR
if [ "$1" = "clean" ]
then
	rm -f \
		BT2100HlgFullScene.icc \
		BT2100HlgNarrowScene.icc \
		BT2100HlgFullDisplay.icc \
		BT2100HlgNarrowDisplay.icc \
		BT2100PQFullScene.icc \
		BT2100PQNarrowScene.icc \
		BT2100PQFullDisplay.icc \
		BT2100PQNarrowDisplay.icc \
		BT2100HlgSceneToDisplayLink.icc \
		BT2100PQSceneToDisplayLink.icc
else
	# #2328: HDR/mkprofiles.sh already builds exactly these ten profiles and is what
	# the CI workflows invoke directly, so call it rather than keeping a second copy
	# of the same command list here. A duplicate list drifts silently: an eleventh
	# HDR profile added to one copy would leave the QA profile manifest either
	# short a profile or short a manifest row, depending on which copy was edited.
	# sh -x, not a bare sh: set -x does not cross the process boundary, and every
	# other section of this script traces its iccFromXml calls into CreateAllProfiles.log.
	sh -x mkprofiles.sh
fi
cd ..

echo "====================== ColorSpace =========================="

cd ColorSpace
rm -f SDR/*.icc HDR/*.icc
if [ "$1" != "clean" ]
then
	set -x
	iccFromXml SDR/BT2020-SDR-BT1886.xml SDR/BT2020-SDR-BT1886.icc || exit 1
	iccFromXml SDR/DisplayP3-SDR.xml SDR/DisplayP3-SDR.icc || exit 1
	iccFromXml HDR/BT2100-HLG-Full-MDCV4000.xml HDR/BT2100-HLG-Full-MDCV4000.icc || exit 1
	iccFromXml HDR/BT2100-HLG-Full.xml HDR/BT2100-HLG-Full.icc || exit 1
	iccFromXml HDR/BT2100-HLG-Narrow.xml HDR/BT2100-HLG-Narrow.icc || exit 1
	iccFromXml HDR/BT2100-Linear-Full-CRWL100.xml HDR/BT2100-Linear-Full-CRWL100.icc || exit 1
	iccFromXml HDR/BT2100-Linear-Full.xml HDR/BT2100-Linear-Full.icc || exit 1
	iccFromXml HDR/BT2100-PQ-Full.xml HDR/BT2100-PQ-Full.icc || exit 1
	iccFromXml HDR/BT2100-PQ-Narrow.xml HDR/BT2100-PQ-Narrow.icc || exit 1
	iccFromXml HDR/P3D65-PQ-Full.xml HDR/P3D65-PQ-Full.icc || exit 1
	iccFromXml HDR/P3D65-PQ-Narrow.xml HDR/P3D65-PQ-Narrow.icc || exit 1
	set +x
fi
cd ..

echo "====================== V2 =========================="

# Issue #1883: before these, the corpus held no ICC v2 profile at all -- a clean
# checkout's 210 profiles are 208 v5 and 2 v4, with no 'mft2' or 'mft1' tag
# anywhere -- so the v2 legacy Lab encoding path was exercised by nothing. These five cover
# the v2 shapes that path depends on: lut16Type ('mft2', which is what selects
# UseLegacyPCS), lut8Type ('mft1'), the matrix/TRC form most real v2 display
# profiles take, and grayTRC ('kTRC') at both PCS encodings.
#
# The grayTRC pair was added because no profile in the tree produced a
# CIccXformMonochrome at all, so that xform's apply path was exercised by
# nothing. Display/GrayGSDF is the only other Gray profile and it is link class
# with GRAY for both device space and PCS, so it builds a devicelink and never
# reaches the monochrome xform.
#
# Both encodings are needed, not just one: CIccXformMonochrome::Apply takes a
# different branch for a Lab PCS, and only that branch reaches XyzToLab and its
# three cube roots. With the XYZ fixture alone, changes to that branch are
# invisible to both the test suite and the throughput harness.
cd V2
if [ "$1" = "clean" ]
then
	rm -f \
		v2CmykLut16.icc \
		v2RgbLut8.icc \
		v2RgbMatrixTRC.icc \
		v2GrayTRC.icc \
		v2GrayTRCLab.icc
else
	set -x
	iccFromXml v2CmykLut16.xml   v2CmykLut16.icc
	iccFromXml v2RgbLut8.xml     v2RgbLut8.icc
	iccFromXml v2RgbMatrixTRC.xml v2RgbMatrixTRC.icc
	iccFromXml v2GrayTRC.xml     v2GrayTRC.icc
	iccFromXml v2GrayTRCLab.xml  v2GrayTRCLab.icc
	set +x
fi
cd ..

echo "====================== Summary Count =========================="

# Count number of ICCs that exist to confirm
if [ "$1" != "clean" ]
then
	printf "ICC files: "
else
	printf "ICC files after clean: "
fi
find . -iname "*.icc" | wc -l

echo "====================== Exiting Testing/CreateAllProfiles.sh =========================="
