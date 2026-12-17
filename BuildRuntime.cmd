@echo off
setlocal
if "%~1"=="" exit /b 2
set "SRC=%~dp0"
pushd "%~f1" || exit /b 1
powershell.exe -NoProfile -Command "$s=[IO.File]::ReadAllText((Resolve-Path Lmxxf/src/LmxxfNrRuntime.cpp)); if(!$s.Contains('transfer_strength > 1.0f')){exit 1}; [IO.File]::WriteAllText((Join-Path $pwd RuntimeSource.inc),$s.Replace('transfer_strength > 1.0f','transfer_strength > 1.5f').Replace('transfer_strength and color_strength must be in [0, 1]','transfer_strength [0, 1.5], color_strength [0, 1]'))" || exit /b 1
cl /I. /nologo /std:c++17 /EHsc /O2 /MT /utf-8 /LD /DNOMINMAX /FI"%SRC%RuntimeCompat.h" /D_WIN32_WINNT=0x0A00 /DLMXXF_NR_RUNTIME_EXPORTS /I Lmxxf/include /I Lmxxf/src /I Lmxxf/Development/HIP "%SRC%Runtime.cpp" d3d12.lib dxgi.lib d3dcompiler.lib dxguid.lib user32.lib /link /OUT:LmxxfNrRuntime.dll || exit /b 1
popd
