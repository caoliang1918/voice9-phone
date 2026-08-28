@echo off
setlocal enabledelayedexpansion

REM ============================================================
REM  build_pjsip_windows.bat
REM  Build PJSIP 2.14.1 for Windows (MSVC x64) and install to C:\pjsip
REM
REM  Requirements:
REM    - Windows 10/11 (curl.exe / tar.exe included)
REM    - Visual Studio 2019 or 2022 with "Desktop development with C++"
REM    - OpenSSL x64 (optional, for TLS): https://slproweb.com/products/Win32OpenSSL.html
REM
REM  Output layout (consumed by CMake with -DPJSIP_ROOT=C:/pjsip):
REM    C:\pjsip\include    PJSIP headers
REM    C:\pjsip\lib        static .lib files (plain names: pjsua2.lib, ...)
REM    C:\pjsip\dll        runtime DLLs (ffmpeg, openssl) for deployment
REM
REM  Codec configuration matches the macOS build:
REM    video + H.264 via FFmpeg 5.1 (LTS, required by PJSIP 2.14.1),
REM    G.729 / Opus need external libs and are disabled by default here
REM    (edit config_site.h section below and provide the libs via vcpkg
REM     if you need them on Windows too).
REM ============================================================

set PJSIP_VERSION=2.14.1
set PJSIP_SRC_DIR=C:\pjproject-%PJSIP_VERSION%
set PJSIP_URL=https://github.com/pjsip/pjproject/archive/refs/tags/%PJSIP_VERSION%.tar.gz
set FFMPEG_URL=https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-n5.1-latest-win64-gpl-shared.zip
set FFMPEG_DIR=C:\ffmpeg
set INSTALL_DIR=C:\pjsip
set BUILD_CONFIG=Release
set BUILD_PLATFORM=x64

echo ============================================
echo  PJSIP %PJSIP_VERSION% build script (Windows/MSVC %BUILD_PLATFORM%)
echo ============================================

REM ---- 1. locate MSBuild via vswhere ----
set MSBUILD=
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe 2^>nul`) do (
    set MSBUILD=%%i
)
if not defined MSBUILD (
    echo [ERROR] MSBuild not found.
    echo         Install Visual Studio 2019/2022 with "Desktop development with C++".
    exit /b 1
)
echo [1/8] MSBuild: %MSBUILD%

REM ---- 2. download and extract PJSIP source ----
if not exist "%PJSIP_SRC_DIR%" (
    echo [2/8] Downloading PJSIP %PJSIP_VERSION%...
    curl.exe -L -o "%TEMP%\pjproject.tar.gz" "%PJSIP_URL%"
    if errorlevel 1 (
        echo [ERROR] Failed to download PJSIP source.
        exit /b 1
    )
    if exist "%TEMP%\pjproject-extract" rmdir /s /q "%TEMP%\pjproject-extract"
    mkdir "%TEMP%\pjproject-extract"
    tar -xzf "%TEMP%\pjproject.tar.gz" -C "%TEMP%\pjproject-extract"
    if errorlevel 1 (
        echo [ERROR] Failed to extract PJSIP source.
        exit /b 1
    )
    move "%TEMP%\pjproject-extract\pjproject-%PJSIP_VERSION%" "%PJSIP_SRC_DIR%"
) else (
    echo [2/8] PJSIP source already present: %PJSIP_SRC_DIR%
)

REM ---- 3. download and extract FFmpeg 5.1 (LTS) shared dev package ----
if not exist "%FFMPEG_DIR%\include\libavcodec\avcodec.h" (
    echo [3/8] Downloading FFmpeg 5.1 shared build (includes .lib and .dll)...
    curl.exe -L -o "%TEMP%\ffmpeg.zip" "%FFMPEG_URL%"
    if errorlevel 1 (
        echo [ERROR] Failed to download FFmpeg.
        exit /b 1
    )
    if exist "%TEMP%\ffmpeg-extract" rmdir /s /q "%TEMP%\ffmpeg-extract"
    mkdir "%TEMP%\ffmpeg-extract"
    tar -xf "%TEMP%\ffmpeg.zip" -C "%TEMP%\ffmpeg-extract"
    for /d %%d in ("%TEMP%\ffmpeg-extract\ffmpeg-*") do (
        move "%%d" "%FFMPEG_DIR%"
        goto :ffmpeg_done
    )
    echo [ERROR] Failed to locate extracted FFmpeg folder.
    exit /b 1
    :ffmpeg_done
) else (
    echo [3/8] FFmpeg already present: %FFMPEG_DIR%
)

REM ---- 4. locate OpenSSL (optional, TLS support) ----
if not defined OPENSSL_DIR (
    for %%p in ("C:\Program Files\OpenSSL-Win64" "C:\OpenSSL-Win64" "C:\Program Files\OpenSSL") do (
        if exist "%%~p\include\openssl\ssl.h" set OPENSSL_DIR=%%~p
    )
)
if not defined OPENSSL_DIR (
    echo [4/8] [WARN] OpenSSL not found - TLS transport will be disabled.
    echo         To enable TLS: install Win64 OpenSSL from
    echo         https://slproweb.com/products/Win32OpenSSL.html
    echo         (or set the OPENSSL_DIR environment variable) and re-run this script.
) else (
    echo [4/8] OpenSSL: %OPENSSL_DIR%
)

REM ---- 5. write config_site.h ----
echo [5/8] Writing config_site.h...
(
    echo /* Voice9 Phone custom configuration ^(Windows/MSVC^) */
    echo /* Enable video support */
    echo #define PJMEDIA_HAS_VIDEO 1
    echo /* Enable FFmpeg support ^(H.264^) */
    echo #define PJMEDIA_HAS_FFMPEG 1
    echo /* Max simultaneous calls */
    echo #define PJSUA_MAX_CALLS 8
    echo /* Max accounts */
    echo #define PJSUA_MAX_ACC 32
    echo /* Enable ICE */
    echo #define PJMEDIA_HAS_ICE 1
    echo /* Enable TURN */
    echo #define PJMEDIA_HAS_TURN 1
    echo /* Log level */
    echo #define PJ_LOG_MAX_LEVEL 5
    echo /* Pre-emptive auth caching, same as the macOS build */
    echo #define PJSIP_AUTH_HEADER_CACHING 1
    echo #define PJSIP_AUTH_AUTO_SEND_NEXT 1
    echo /* G.729 / Opus need external libs ^(vcpkg^); enabled on macOS, */
    echo /* disabled here by default. Uncomment and provide the libs to enable. */
    echo /* #define PJMEDIA_HAS_G729_CODEC 1 */
    echo /* #define PJMEDIA_HAS_OPUS_CODEC 1 */
) > "%PJSIP_SRC_DIR%\pjlib\include\pj\config_site.h"

REM ---- 6. write Directory.Build.props (MSBuild auto-loads it) ----
echo [6/8] Writing Directory.Build.props...
set PROPS_INC=
set PROPS_LIB=
if exist "%FFMPEG_DIR%\include" (
    set PROPS_INC=!PROPS_INC!%FFMPEG_DIR%\include;
    set PROPS_LIB=!PROPS_LIB!%FFMPEG_DIR%\lib;
)
if defined OPENSSL_DIR (
    set PROPS_INC=!PROPS_INC!%OPENSSL_DIR%\include;
    set PROPS_LIB=!PROPS_LIB!%OPENSSL_DIR%\lib;
)
(
    echo ^<Project^>
    echo   ^<PropertyGroup^>
    echo     ^<IncludePath^>$(IncludePath^);!PROPS_INC!^</IncludePath^>
    echo     ^<LibraryPath^>$(LibraryPath^);!PROPS_LIB!^</LibraryPath^>
    echo   ^</PropertyGroup^>
    echo ^</Project^>
) > "%PJSIP_SRC_DIR%\build\vs14\Directory.Build.props"

REM ---- 7. build ----
echo [7/8] Building PJSIP (%BUILD_CONFIG% %BUILD_PLATFORM%), may take several minutes...
"%MSBUILD%" "%PJSIP_SRC_DIR%\build\vs14\pjproject-vs14.sln" /m /p:Configuration=%BUILD_CONFIG% /p:Platform=%BUILD_PLATFORM% /v:m
if errorlevel 1 (
    echo [ERROR] PJSIP build failed.
    echo         Re-run the script or open pjproject-vs14.sln in Visual Studio for details.
    exit /b 1
)

REM ---- 8. collect artifacts to C:\pjsip ----
echo [8/8] Collecting libraries to %INSTALL_DIR%...
if not exist "%INSTALL_DIR%\include" mkdir "%INSTALL_DIR%\include"
if not exist "%INSTALL_DIR%\lib"     mkdir "%INSTALL_DIR%\lib"
if not exist "%INSTALL_DIR%\dll"     mkdir "%INSTALL_DIR%\dll"

REM headers
for %%M in (pjlib pjlib-util pjnath pjmedia pjsip) do (
    xcopy /s /e /i /y "%PJSIP_SRC_DIR%\%%M\include\*" "%INSTALL_DIR%\include\" >nul
)

REM static libraries (Release only, plain names for CMake)
for %%L in (pjsua2 pjsua pjsip-ua pjsip-simple pjsip pjmedia-codec pjmedia-videodev pjmedia-audiodev pjmedia pjnath pjlib-util pj srtp resample gsmcodec ilbccodec g7221codec webrtc yuv) do (
    set FOUND=
    for /r "%PJSIP_SRC_DIR%" %%f in (*.lib) do (
        set FN=%%~nxf
        echo !FN! | findstr /i /r "lib%%L[-._]" >nul
        if not errorlevel 1 (
            echo !FN! | findstr /i "release" >nul
            if not errorlevel 1 (
                if not defined FOUND (
                    copy /y "%%f" "%INSTALL_DIR%\lib\%%L.lib" >nul
                    set FOUND=1
                    echo   %%~nxf
                )
            )
        )
    )
    if not defined FOUND (
        echo   [WARN] %%L: no Release .lib found - check the build output
    )
)

REM OpenSSL libs (renamed to plain names; CMake finds them as ssl/crypto)
if defined OPENSSL_DIR (
    if exist "%OPENSSL_DIR%\lib\libssl.lib"    copy /y "%OPENSSL_DIR%\lib\libssl.lib"    "%INSTALL_DIR%\lib\ssl.lib"    >nul
    if exist "%OPENSSL_DIR%\lib\libcrypto.lib" copy /y "%OPENSSL_DIR%\lib\libcrypto.lib" "%INSTALL_DIR%\lib\crypto.lib" >nul
)

REM runtime DLLs (ffmpeg + openssl) - copy next to Voice9Phone.exe at deploy time
if exist "%FFMPEG_DIR%\bin\*.dll" copy /y "%FFMPEG_DIR%\bin\*.dll" "%INSTALL_DIR%\dll\" >nul
if defined OPENSSL_DIR (
    if exist "%OPENSSL_DIR%\bin\libssl-*.dll"   copy /y "%OPENSSL_DIR%\bin\libssl-*.dll"   "%INSTALL_DIR%\dll\" >nul
    if exist "%OPENSSL_DIR%\bin\libcrypto-*.dll" copy /y "%OPENSSL_DIR%\bin\libcrypto-*.dll" "%INSTALL_DIR%\dll\" >nul
)

echo.
echo ============================================
echo  PJSIP build completed!
echo  Installed to: %INSTALL_DIR%
echo.
echo  Next steps:
echo    1. Install Qt 6 for Windows (MSVC 2022 64-bit) if not done yet
echo    2. Open a Developer Command Prompt for VS, then:
echo         cd voice9-phone
echo         run.bat build
echo ============================================
endlocal
