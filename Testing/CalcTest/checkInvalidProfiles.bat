@echo off
rem The 77 tracked calculator profiles must fail validation with exit -1.
rem Print the real CLI output and every status; do not write a report.txt.
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
where iccDumpProfile
if not "%ERRORLEVEL%"=="0" goto failure
setlocal EnableDelayedExpansion

set /a count=0 >nul
for %%F in (calcOverMem_*.icc calcUnderStack_*.icc) do (
  if not exist "%%F" (
    echo Missing invalid-profile fixture: %%F 1>&2
    goto failure
  )
  echo.
  echo === iccDumpProfile -v %%F ===
  iccDumpProfile -v "%%F"
  set "result=!ERRORLEVEL!"
  echo iccDumpProfile exit status: !result!
  if not "!result!"=="-1" (
    echo Expected critical-error exit -1 for %%F; got !result! 1>&2
    goto failure
  )
  set /a count+=1 >nul
)
if not "!count!"=="77" (
  echo Expected 77 invalid profiles; found !count! 1>&2
  goto failure
)
echo Invalid profiles rejected: !count!
popd
exit /b 0

:failure
popd
exit /b 1
