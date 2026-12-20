@echo off
setlocal
pushd "%~dp0.."
if not exist logs mkdir logs
if not exist tests\out mkdir tests\out
where cl.exe >nul 2>nul
if errorlevel 1 (
    if not defined VCVARS64 set "VCVARS64=%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
)
if defined VCVARS64 call "%VCVARS64%" >nul
cl.exe /nologo /std:c11 /W4 /WX /O2 /DHOST_TEST /DPROPOSED_P2_12T_LEDLOW /Isrc /Fotests\out\ /Fetests\out\cabinet_host.exe tests\host.c src\cabinet.c src\storage.c src\matrix.c >logs\offline.txt 2>&1
if errorlevel 1 goto fail
tests\out\cabinet_host.exe >>logs\offline.txt 2>&1
if errorlevel 1 goto fail
type logs\offline.txt
cl.exe /nologo /std:c11 /W3 /O2 /Fotests\out\hex_check.obj /Fetests\out\hex_check.exe tests\hex_check.c >logs\hex_check.txt 2>&1
if errorlevel 1 goto failhex
tests\out\hex_check.exe Objects\Cabinet51_P2_12T.hex >>logs\hex_check.txt 2>&1
if errorlevel 1 goto failhex
type logs\hex_check.txt
popd
exit /b 0
:failhex
type logs\hex_check.txt
popd
exit /b 1
:fail
type logs\offline.txt
popd
exit /b 1
