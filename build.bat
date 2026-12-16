@echo off
rem build.bat        builds build\dsound.dll (the mod)
rem build.bat test   builds build\test\dsound.dll (adds the scripted self-test)
rem Needs Visual Studio 2022 Build Tools with C++.
setlocal
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
set OUT=build
set DEFS=
if /i "%1"=="test" set OUT=build\test
if /i "%1"=="test" set DEFS=/DMENYOO_TEST
if not exist %OUT% mkdir %OUT%
cl /nologo /std:c++17 /O2 /MT /EHsc /utf-8 /W3 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS %DEFS% /LD src\*.cpp ^
   /Fo%OUT%\ /Fe%OUT%\dsound.dll /link /DEF:src\dsound.def /IMPLIB:%OUT%\dsound.lib user32.lib || exit /b 1
echo Built %OUT%\dsound.dll
