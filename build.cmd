@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
  for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VS=%%i"
)
if defined VS call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build mkdir build
cl /nologo /EHsc /std:c++20 /W4 /utf-8 /O2 /MT /DWIN32_LEAN_AND_MEAN /DNOMINMAX /Ithird_party\vise /LD bodyguard_suppressors.cpp /Fobuild\bodyguard_suppressors.obj /link /OUT:build\bodyguard-suppressors.asi /IMPLIB:build\bodyguard_suppressors.lib user32.lib || exit /b 1
dumpbin /nologo /exports build\bodyguard-suppressors.asi | findstr /i "vise_plugin"
