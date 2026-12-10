@echo off
rem Builds the offline panel preview renderer.
rem Override the toolchain with: set VCVARS=<path to vcvars64.bat>
setlocal
if not defined VCVARS (
    for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%I\VC\Auxiliary\Build\vcvars64.bat"
)
if not exist "%VCVARS%" (
    >&2 echo Visual Studio x64 C++ Build Tools are required.
    exit /b 1
)
call "%VCVARS%" >nul || exit /b 1
pushd "%~dp0" || exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /O2 /MT /W4 /WX /wd4191 /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
   /I"..\..\Source\FactoryModPanel\Public" /I"..\..\Source\FactoryModPanel\Private" preview.cpp ^
   /link gdiplus.lib user32.lib /OUT:preview.exe || exit /b 1
popd
