@echo off
setlocal enabledelayedexpansion

set "VCVARS="
for %%P in (
    "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
) do (
    if exist %%P (
        set "VCVARS=%%~P"
        goto :found_vs
    )
)

echo [ERROR] Could not find vcvars64.bat. Please install Visual Studio C++ Build Tools.
exit /b 1

:found_vs
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC x64 environment.
    exit /b 1
)

if not exist build mkdir build

echo [FluxDrop] Building optimized x64 binary (AVX2 tuned for Intel Core i5-1135G7 / Iris Xe)...
cl.exe /nologo /std:c++20 /O2 /Oi /Ot /GL /arch:AVX2 /fp:fast /EHsc /W3 ^
    /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN ^
    /Fo:build\ /Fe:FluxDrop.exe ^
    src\main.cpp ^
    src\audio_engine.cpp ^
    src\renderer.cpp ^
    src\milk_engine.cpp ^
    src\shadertoy_compat.cpp ^
    src\sprite_engine.cpp ^
    src\media_info.cpp ^
    src\control_deck.cpp ^
    /link /LTCG /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup ^
    d3d11.lib dxgi.lib d3dcompiler.lib ole32.lib avrt.lib dwmapi.lib ^
    windowscodecs.lib user32.lib gdi32.lib comctl32.lib shell32.lib uxtheme.lib

if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

echo [FluxDrop] Build succeeded: FluxDrop.exe
exit /b 0
