@setlocal EnableExtensions DisableDelayedExpansion
@set "script_pushed="
@pushd "%~dp0"
@if not "%ERRORLEVEL%"=="0" goto :fail
@set "script_pushed=1"
@set "TOOLDIR="
@if exist "..\iccFromXml.exe" set "TOOLDIR=..\"
@rem Four hosts below embed an ICC.2 child of a different device space, which
@rem Technical Note 04-2018 rules out, so iccFromXml validates them invalid and
@rem exits 1 while still writing the profile (#2693, #2781). Require that
@rem status and a fresh, nonempty output before continuing.

@if not exist "ICC" mkdir "ICC"
@if not "%ERRORLEVEL%"=="0" goto :fail
@if not exist "Results" mkdir "Results"
@if not "%ERRORLEVEL%"=="0" goto :fail
@if not exist "config" mkdir "config"
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO First lets build some useful ICC profiles 

@if exist "ICC\MultSpectralRGB.icc" del /f /q "ICC\MultSpectralRGB.icc"
@if exist "ICC\MultSpectralRGB.icc" goto :fail
"%TOOLDIR%iccFromXml" MultSpectralRGB.xml ICC\MultSpectralRGB.icc
@if not "%ERRORLEVEL%"=="1" goto :fail
@if not exist "ICC\MultSpectralRGB.icc" goto :fail
@for %%I in ("ICC\MultSpectralRGB.icc") do @if %%~zI LEQ 0 goto :fail
@echo WARN: MultSpectralRGB: embedded profile device space differs from the host (#2693); profile written
"%TOOLDIR%iccFromXml" LCDDisplay.xml ICC\LCDDisplay.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" CMYK_Hybrid_Profile.xml ICC\CMYK_Hybrid_Profile.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
@if exist "ICC\CMYK-W_Overprint_Profile.icc" del /f /q "ICC\CMYK-W_Overprint_Profile.icc"
@if exist "ICC\CMYK-W_Overprint_Profile.icc" goto :fail
"%TOOLDIR%iccFromXml" CMYK-W_Overprint_Profile.xml ICC\CMYK-W_Overprint_Profile.icc
@if not "%ERRORLEVEL%"=="1" goto :fail
@if not exist "ICC\CMYK-W_Overprint_Profile.icc" goto :fail
@for %%I in ("ICC\CMYK-W_Overprint_Profile.icc") do @if %%~zI LEQ 0 goto :fail
@echo WARN: CMYK-W_Overprint_Profile: embedded profile device space differs from the host (#2693); profile written
@if exist "ICC\CMYK-S_Overprint_Profile.icc" del /f /q "ICC\CMYK-S_Overprint_Profile.icc"
@if exist "ICC\CMYK-S_Overprint_Profile.icc" goto :fail
"%TOOLDIR%iccFromXml" CMYK-S_Overprint_Profile.xml ICC\CMYK-S_Overprint_Profile.icc
@if not "%ERRORLEVEL%"=="1" goto :fail
@if not exist "ICC\CMYK-S_Overprint_Profile.icc" goto :fail
@for %%I in ("ICC\CMYK-S_Overprint_Profile.icc") do @if %%~zI LEQ 0 goto :fail
@echo WARN: CMYK-S_Overprint_Profile: embedded profile device space differs from the host (#2693); profile written
@if exist "ICC\CMYK-STop_Overprint_Profile.icc" del /f /q "ICC\CMYK-STop_Overprint_Profile.icc"
@if exist "ICC\CMYK-STop_Overprint_Profile.icc" goto :fail
"%TOOLDIR%iccFromXml" CMYK-STop_Overprint_Profile.xml ICC\CMYK-STop_Overprint_Profile.icc
@if not "%ERRORLEVEL%"=="1" goto :fail
@if not exist "ICC\CMYK-STop_Overprint_Profile.icc" goto :fail
@for %%I in ("ICC\CMYK-STop_Overprint_Profile.icc") do @if %%~zI LEQ 0 goto :fail
@echo WARN: CMYK-STop_Overprint_Profile: embedded profile device space differs from the host (#2693); profile written
"%TOOLDIR%iccFromXml" MW-Mid_Overprint.xml ICC\MW-Mid_Overprint.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" MS-Mid_Overprint.xml ICC\MS-Mid_Overprint.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" SC-Mid_Overprint.xml ICC\SC-Mid_Overprint.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccFromXml" Data\Lab_float-D50_2deg.xml ICC\Lab_float-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Lab_float-D93_2deg-MAT.xml ICC\Lab_float-D93_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Lab_float-F11_2deg-MAT.xml ICC\Lab_float-F11_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Lab_float-IllumA_2deg-MAT.xml ICC\Lab_float-IllumA_2deg-MAT.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Cat8Lab-D65_2deg.xml ICC\Cat8Lab-D65_2deg.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccFromXml" Data\Spec400_10_700-D50_2deg.xml ICC\Spec400_10_700-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Spec400_10_700-IllumA_2deg-Abs.xml ICC\Spec400_10_700-IllumA_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Spec400_10_700-F11_2deg-Abs.xml ICC\Spec400_10_700-F11_2deg-Abs.icc
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccFromXml" Data\Spec380_10_730-D50_2deg.xml ICC\Spec380_10_730-D50_2deg.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO ************************************************
@ECHO Make a multi-spectral image from a spectral one
@ECHO ************************************************

"%TOOLDIR%iccTiffDump" Data\smCows380_5_780.tif
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\makeMS_smCows.json Data\smCows380_5_780.tif Results\MS_smCows.tif 2 1 0 1 1 -embedded 3 ICC\MultSpectralRGB.icc 10003
@if not "%ERRORLEVEL%"=="0" goto :fail
@if not exist "Results\MS_smCows.tif" goto :fail
@for %%I in ("Results\MS_smCows.tif") do @if %%~zI LEQ 0 goto :fail

"%TOOLDIR%iccTiffDump" Results\MS_smCows.tif
@if not "%ERRORLEVEL%"=="1" goto :fail

@ECHO *****************************************************************
@ECHO Apply PCC's to the spectral images to get colorimetric renderings
@ECHO *****************************************************************

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\makeCowsA_fromRef.json Data\smCows380_5_780.tif Results\cowsA_fromRef.tif 1 1 0 1 1 -embedded 3 -pcc ICC\Spec400_10_700-IllumA_2deg-Abs.icc ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\makeCowsA_fromMS.json Results\MS_smCows.tif Results\cowsA_fromMS.tif 1 1 0 1 1 -embedded 10003 -pcc ICC\Spec400_10_700-IllumA_2deg-Abs.icc ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\makeCowsF11_fromRef.json Data\smCows380_5_780.tif Results\cowsF11_fromRef.tif 1 1 0 1 1 -embedded 3 -pcc ICC\Spec400_10_700-F11_2deg-Abs.icc ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\makeCowsF11_fromMS.json Results\MS_smCows.tif Results\cowsF11_fromMS.tif 1 1 0 1 1 -embedded 10003 -pcc ICC\Spec400_10_700-F11_2deg-Abs.icc ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO *****************************************************************
@ECHO Apply custom observer
@ECHO *****************************************************************

"%TOOLDIR%iccDumpProfile" ICC\LCDDisplay.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccV5DspObsToV4Dsp" ICC\LCDDisplay.icc ICC\Cat8Lab-D65_2deg.icc Results\LCDDisplayCat8Obs.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccDumpProfile" Results\LCDDisplayCat8Obs.icc
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO *****************************************************************
@ECHO Do some spectral color management from an hybrid print profile
@ECHO *****************************************************************

@type Data\cmykGrays.txt

"%TOOLDIR%iccApplyNamedCmm" -exportcfganddata config/cmykGraysRef.json Data\cmykGrays.txt 3 1 ICC\CMYK_Hybrid_Profile.icc 10003 ICC\Spec380_10_730-D50_2deg.icc 3 > Results\cmykGraysRef.txt
@if not "%ERRORLEVEL%"=="0" goto :fail

@type Results\cmykGraysRef.txt
@if not exist "Results\cmykGraysRef.txt" goto :fail
@for %%I in ("Results\cmykGraysRef.txt") do @if %%~zI LEQ 0 goto :fail
"%TOOLDIR%iccApplyNamedCmm" --table --cfg config/cmykGraysRef.json
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccApplySearch" -threads 0  -exportcfganddata config/cmykGraysEst.json Results\cmykGraysRef.txt 0 1 ICC\Spec380_10_730-D50_2deg.icc 3 ICC\Lab_float-D50_2deg.icc 3 ICC\CMYK_Hybrid_Profile.icc 10003 -INIT 3 ICC\Lab_float-D50_2deg.icc 1 ICC\Lab_float-D93_2deg-MAT.icc 1 ICC\Lab_float-F11_2deg-MAT.icc 1 ICC\Lab_float-IllumA_2deg-MAT.icc 1 > Results\cmykGraysEst.txt
@if not "%ERRORLEVEL%"=="0" goto :fail

@type Results\cmykGraysEst.txt
@if not exist "Results\cmykGraysEst.txt" goto :fail
@for %%I in ("Results\cmykGraysEst.txt") do @if %%~zI LEQ 0 goto :fail
"%TOOLDIR%iccApplySearch" --table --cfg config/cmykGraysEst.json
@if not "%ERRORLEVEL%"=="0" goto :fail

@ECHO *****************************************************************
@ECHO Spectral image reproduction: MS cows icon to hybrid CMYK by inverse search
@ECHO *****************************************************************

"%TOOLDIR%iccApplyProfiles" -threads 0 -cfg config/msCowsIconToCmyk.json
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccTiffDump" Results\MS_smCowsIconCmyk.tif
@if not "%ERRORLEVEL%"=="0" goto :fail
@ECHO *****************************************************************
@ECHO Apply Overprint simulation to CMYKW image to get background previews
@ECHO *****************************************************************

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-W.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUW-W.tif 1 1 0 0 0 -embedded 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-R.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUW-R.tif 1 1 0 0 0 -ENV:bkgX 0.264 -ENV:bkgY 0.168 -ENV:bkgZ 0.033 -embedded 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-G.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUW-G.tif 1 1 0 0 0 -ENV:bkgX 0.0985 -ENV:bkgY 0.159 -ENV:bkgZ 0.122 -embedded 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-B.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUW-B.tif 1 1 0 0 0 -ENV:bkgX 0.2099 -ENV:bkgY 0.182 -ENV:bkgZ 0.498 -embedded 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-K.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUW-K.tif 1 1 0 0 0 -ENV:bkgX 0 -ENV:bkgY 0 -ENV:bkgZ 0 -embedded 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-W.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUS-W.tif 1 1 0 0 0 ICC\CMYK-S_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-R.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUS-R.tif 1 1 0 0 0 -ENV:bkgX 0.264 -ENV:bkgY 0.168 -ENV:bkgZ 0.033 ICC\CMYK-S_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-G.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUS-G.tif 1 1 0 0 0 -ENV:bkgX 0.0985 -ENV:bkgY 0.159 -ENV:bkgZ 0.122 ICC\CMYK-S_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-B.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUS-B.tif 1 1 0 0 0 -ENV:bkgX 0.2099 -ENV:bkgY 0.182 -ENV:bkgZ 0.498 ICC\CMYK-S_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-K.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevUS-K.tif 1 1 0 0 0 -ENV:bkgX 0 -ENV:bkgY 0 -ENV:bkgZ 0 ICC\CMYK-S_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevOS-W.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevOS-W.tif 1 1 0 0 0 ICC\CMYK-STop_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevOS-R.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevOS-R.tif 1 1 0 0 0 -ENV:bkgX 0.264 -ENV:bkgY 0.168 -ENV:bkgZ 0.033 ICC\CMYK-STop_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevOS-G.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevOS-G.tif 1 1 0 0 0 -ENV:bkgX 0.0985 -ENV:bkgY 0.159 -ENV:bkgZ 0.122 ICC\CMYK-STop_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevOS-B.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevOS-B.tif 1 1 0 0 0 -ENV:bkgX 0.2099 -ENV:bkgY 0.182 -ENV:bkgZ 0.498 ICC\CMYK-STop_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevOS-K.json Data\TShirtDesignCMYKW.tif Results\TShirtDesignPrevOS-K.tif 1 1 0 0 0 -ENV:bkgX 0 -ENV:bkgY 0 -ENV:bkgZ 0 ICC\CMYK-STop_Overprint_Profile.icc 10001 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUW-G-M.json Data\TShirtDesignKW.tif Results\TShirtDesignPrevUW-G-M.tif 1 1 0 0 0 ICC\MW-Mid_Overprint.icc 80 -ENV:bkgX 0.0985 -ENV:bkgY 0.159 -ENV:bkgZ 0.122 "-ENV:0ni?" 1 ICC\CMYK-W_Overprint_Profile.icc 10080 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-G-M.json Data\TShirtDesignKW.tif Results\TShirtDesignPrevUS-G-M.tif 1 1 0 0 0 ICC\MS-Mid_Overprint.icc 80 -ENV:bkgX 0.0985 -ENV:bkgY 0.159 -ENV:bkgZ 0.122 "-ENV:0ni?" 1 ICC\CMYK-S_Overprint_Profile.icc 10080 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail
"%TOOLDIR%iccApplyProfiles" -threads 0 -exportcfg config\TShirtDesignPrevUS-W-CS.json Data\TShirtDesignKW.tif Results\TShirtDesignPrevUS-W-CS.tif 1 1 0 0 0 ICC\SC-Mid_Overprint.icc 80 "-ENV:0ni?" 1 ICC\CMYK-STop_Overprint_Profile.icc 10080 ..\sRGB_v4_ICC_preference.icc 1
@if not "%ERRORLEVEL%"=="0" goto :fail

@set "script_status=0"
@goto :done

:fail
@set "script_status=%ERRORLEVEL%"
@if "%script_status%"=="0" set "script_status=1"
:done
@if defined script_pushed popd
@endlocal & exit /b %script_status%
