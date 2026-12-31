@echo off
setlocal enabledelayedexpansion

REM ============================================================
REM  build_pjsip_windows.bat
REM  Build PJSIP 2.17 for Windows (MSVC x64) and install to C:\pjsip
REM
REM  Requirements:
REM    - Windows 10/11 (curl.exe / tar.exe included)
REM    - Visual Studio 2019 or 2022 with "Desktop development with C++"
REM    - Git for Windows (git in PATH): applies local patches from patches\
REM    - FFmpeg 8.x shared (includes .lib and .dll): auto-downloaded from GitHub
REM    - bcg729: auto-downloaded and compiled from source
REM    - OpenSSL x64 (optional, for TLS): https://slproweb.com/products/Win32OpenSSL.html
REM
REM  Output layout (consumed by CMake with -DPJSIP_ROOT=C:/pjsip):
REM    C:\pjsip\include    PJSIP + bcg729 headers
REM    C:\pjsip\lib        static .lib files (plain names: pjsua2.lib, ...)
REM    C:\pjsip\dll        runtime DLLs (ffmpeg, openssl) for deployment
REM
REM  Codec configuration matches the macOS build:
REM    video + H.264 via FFmpeg 8.x (shared, auto-downloaded),
REM    G.729 via bcg729 (auto-compiled from source),
REM    - Opus: auto-downloaded and compiled from source
REM    - OpenSSL x64 (optional, for TLS): https://slproweb.com/products/Win32OpenSSL.html
REM ============================================================

set PJSIP_VERSION=2.17
set PJSIP_SRC_DIR=C:\pjproject-%PJSIP_VERSION%
set PJSIP_URL=https://github.com/pjsip/pjproject/archive/refs/tags/%PJSIP_VERSION%.tar.gz
set FFMPEG_URL=https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-n8.1-latest-win64-gpl-shared-8.1.zip
set FFMPEG_DIR=C:\ffmpeg
set BCG729_VERSION=1.1.1
set BCG729_URL=https://github.com/BelledonneCommunications/bcg729/archive/refs/tags/%BCG729_VERSION%.tar.gz
set OPUS_VERSION=1.4
set OPUS_URL=https://downloads.xiph.org/releases/opus/opus-%OPUS_VERSION%.tar.gz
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
echo [1/9] MSBuild: %MSBUILD%

REM ---- 2. download and extract PJSIP source ----
if not exist "%PJSIP_SRC_DIR%" (
    echo [2/9] Downloading PJSIP %PJSIP_VERSION%...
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
    for /d %%d in ("%TEMP%\pjproject-extract\pjproject-*") do (
        move "%%d" "%PJSIP_SRC_DIR%"
        goto :pjsip_extracted
    )
    :pjsip_extracted
) else (
    echo [2/9] PJSIP source already present: %PJSIP_SRC_DIR%
)

REM ---- 2b. apply local patches (mirror of build_pjsip_macos.sh) ----
REM Patch files must be LF in the working tree (.gitattributes enforces this);
REM CRLF patch text will not match the LF source files with git apply.
set "PATCH_DIR=%~dp0patches"
if exist "%PATCH_DIR%\*.patch" (
    echo [2b/10] Applying local PJSIP patches...
    where git >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] git not found in PATH - required to apply PJSIP patches
        echo         Install Git for Windows: https://git-scm.com/download/win
        exit /b 1
    )
    pushd "%PJSIP_SRC_DIR%"
    for %%p in ("%PATCH_DIR%\*.patch") do (
        set "PROBE_FILE="
        set "PROBE_SYMBOL="
        if /i "%%~nxp"=="0001-metal-renderer-fix.patch" (
            set "PROBE_FILE=pjmedia\src\pjmedia-videodev\metal_dev.m"
            set "PROBE_SYMBOL=queueFrame"
        )
        if /i "%%~nxp"=="0002-h264-fmtp-fallback.patch" (
            set "PROBE_FILE=pjmedia\src\pjmedia\vid_codec_util.c"
            set "PROBE_SYMBOL=has_pktz_mode"
        )
        if /i "%%~nxp"=="0003-openssl4-asn1-string.patch" (
            set "PROBE_FILE=pjlib\src\pj\ssl_sock_ossl.c"
            set "PROBE_SYMBOL=ASN1_STRING_get0_data"
        )
        set "PATCH_APPLIED="
        if defined PROBE_FILE (
            findstr /c:"!PROBE_SYMBOL!" "!PROBE_FILE!" >nul 2>&1
            if not errorlevel 1 set "PATCH_APPLIED=1"
        )
        if defined PATCH_APPLIED (
            echo   %%~nxp already applied - skipping
        ) else (
            echo   applying %%~nxp ...
            git apply --whitespace=nowarn "%%~fp"
            if errorlevel 1 (
                echo [ERROR] Failed to apply %%~nxp - PJSIP version changed or source modified?
                popd
                exit /b 1
            )
        )
    )
    REM Second pass verification: required patches must be in place
    findstr /c:"42E01F" "%PJSIP_SRC_DIR%\pjmedia\src\pjmedia\vid_codec_util.c" >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] vid_codec_util.c missing H264 42E01F fallback - patch 0002 not effective
        popd
        exit /b 1
    )
    findstr /c:"ASN1_STRING_get0_data" "%PJSIP_SRC_DIR%\pjlib\src\pj\ssl_sock_ossl.c" >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] ssl_sock_ossl.c missing OpenSSL 4 ASN.1 accessor fix - patch 0003 not effective
        popd
        exit /b 1
    )
    popd
)

REM ---- 3. download and extract FFmpeg shared dev package ----
if not exist "%FFMPEG_DIR%\include\libavcodec\avcodec.h" (
    echo [3/9] Downloading FFmpeg shared build (includes .lib and .dll)...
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
    echo [3/9] FFmpeg already present: %FFMPEG_DIR%
)

REM ---- 4. download, build and install bcg729 ----
if not exist "%INSTALL_DIR%\lib\bcg729.lib" (
    echo [4/9] Downloading bcg729 %BCG729_VERSION%...
    curl.exe -L -o "%TEMP%\bcg729.tar.gz" "%BCG729_URL%"
    if errorlevel 1 (
        echo [ERROR] Failed to download bcg729.
        exit /b 1
    )
    if exist "%TEMP%\bcg729-build" rmdir /s /q "%TEMP%\bcg729-build"
    mkdir "%TEMP%\bcg729-build"
    tar -xzf "%TEMP%\bcg729.tar.gz" -C "%TEMP%\bcg729-build"
    for /d %%d in ("%TEMP%\bcg729-build\bcg729-*") do (
        set BCG729_SRC=%%d
        goto :bcg729_extracted
    )
    echo [ERROR] Failed to locate extracted bcg729 folder.
    exit /b 1
    :bcg729_extracted
    echo [4/9] Building bcg729 %BCG729_VERSION%...
    mkdir "!BCG729_SRC!\build"
    pushd "!BCG729_SRC!\build"
    cmake .. -G "Visual Studio 17 2022" -A x64
    cmake --build . --config Release
    if errorlevel 1 (
        echo [ERROR] bcg729 build failed.
        popd
        exit /b 1
    )
    if not exist "%INSTALL_DIR%\lib" mkdir "%INSTALL_DIR%\lib"
    if not exist "%INSTALL_DIR%\include\bcg729" mkdir "%INSTALL_DIR%\include\bcg729"
    copy /y "Release\bcg729.lib" "%INSTALL_DIR%\lib\bcg729.lib" >nul
    xcopy /s /e /i /y "..\include\bcg729\*" "%INSTALL_DIR%\include\bcg729\" >nul
    popd
    echo [4/9] bcg729 installed to %INSTALL_DIR%
) else (
    echo [4/9] bcg729 already present: %INSTALL_DIR%\lib\bcg729.lib
)

REM ---- 5. download, build and install Opus ----
if not exist "%INSTALL_DIR%\lib\opus.lib" (
    echo [5/10] Downloading Opus %OPUS_VERSION%...
    curl.exe -L -o "%TEMP%\opus.tar.gz" "%OPUS_URL%"
    if errorlevel 1 (
        echo [ERROR] Failed to download Opus.
        exit /b 1
    )
    if exist "%TEMP%\opus-build" rmdir /s /q "%TEMP%\opus-build"
    mkdir "%TEMP%\opus-build"
    tar -xzf "%TEMP%\opus.tar.gz" -C "%TEMP%\opus-build"
    for /d %%d in ("%TEMP%\opus-build\opus-*") do (
        set OPUS_SRC=%%d
        goto :opus_extracted
    )
    echo [ERROR] Failed to locate extracted Opus folder.
    exit /b 1
    :opus_extracted
    echo [5/10] Building Opus %OPUS_VERSION%...
    mkdir "!OPUS_SRC!\build"
    pushd "!OPUS_SRC!\build"
    cmake .. -G "Visual Studio 17 2022" -A x64 -DCMAKE_INSTALL_PREFIX="%INSTALL_DIR%"
    cmake --build . --config Release
    if errorlevel 1 (
        echo [ERROR] Opus build failed.
        popd
        exit /b 1
    )
    cmake --install . --config Release
    if not exist "%INSTALL_DIR%\lib\opus.lib" (
        copy /y "Release\opus.lib" "%INSTALL_DIR%\lib\opus.lib" >nul
    )
    popd
    echo [5/10] Opus installed to %INSTALL_DIR%
) else (
    echo [5/10] Opus already present: %INSTALL_DIR%\lib\opus.lib
)

REM ---- 6. locate OpenSSL (optional, TLS support) ----
if not defined OPENSSL_DIR (
    for %%p in ("C:\Program Files\OpenSSL-Win64" "C:\OpenSSL-Win64" "C:\Program Files\OpenSSL") do (
        if exist "%%~p\include\openssl\ssl.h" set OPENSSL_DIR=%%~p
    )
)
if not defined OPENSSL_DIR (
    echo [6/10] [WARN] OpenSSL not found - TLS transport will be disabled.
    echo         To enable TLS: install Win64 OpenSSL from
    echo         https://slproweb.com/products/Win32OpenSSL.html
    echo         (or set the OPENSSL_DIR environment variable) and re-run this script.
) else (
    echo [6/10] OpenSSL: !OPENSSL_DIR!
    REM Detect library subdirectory (flat layout vs VC/x64/MD layout)
    set OPENSSL_LIB_DIR=
    if exist "!OPENSSL_DIR!\lib\libssl.lib" (
        set OPENSSL_LIB_DIR=!OPENSSL_DIR!\lib
    ) else if exist "!OPENSSL_DIR!\lib\VC\x64\MD\libssl.lib" (
        set OPENSSL_LIB_DIR=!OPENSSL_DIR!\lib\VC\x64\MD
    )
    if defined OPENSSL_LIB_DIR (
        echo [6/10] OpenSSL libs: !OPENSSL_LIB_DIR!
    ) else (
        echo [6/10] [WARN] OpenSSL libs not found under !OPENSSL_DIR!
    )
)

REM ---- 7. write config_site.h ----
echo [7/10] Writing config_site.h...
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
    echo /* BCG729 codec enabled (bcg729 compiled above) */
    echo #define PJMEDIA_HAS_BCG729 1
    echo /* bcg729 is linked as a static library */
    echo #define BCG729_STATIC 1
    echo /* Opus codec enabled (opus compiled above) */
    echo #define PJMEDIA_HAS_OPUS_CODEC 1
    echo /* Enable SSL/TLS socket support */
    echo #define PJ_HAS_SSL_SOCK 1
    echo /* Use OpenSSL as SSL backend */
    echo #define PJ_SSL_SOCK_IMP PJ_SSL_SOCK_IMP_OPENSSL
) > "%PJSIP_SRC_DIR%\pjlib\include\pj\config_site.h"

REM ---- 8. write Directory.Build.props (MSBuild auto-loads it) ----
echo [8/10] Writing Directory.Build.props...
set PROPS_INC=
set PROPS_LIB=
if exist "%FFMPEG_DIR%\include" (
    set PROPS_INC=!PROPS_INC!%FFMPEG_DIR%\include;
    set PROPS_LIB=!PROPS_LIB!%FFMPEG_DIR%\lib;
)
if defined OPENSSL_DIR (
    set PROPS_INC=!PROPS_INC!%OPENSSL_DIR%\include;
    if defined OPENSSL_LIB_DIR set PROPS_LIB=!PROPS_LIB!!OPENSSL_LIB_DIR!;
)
(
    echo ^<Project^>
    echo   ^<PropertyGroup^>
    echo     ^<IncludePath^>$(IncludePath^);!PROPS_INC!%INSTALL_DIR%\include;^</IncludePath^>
    echo     ^<LibraryPath^>$(LibraryPath^);!PROPS_LIB!%INSTALL_DIR%\lib;^</LibraryPath^>
    echo     ^<PreprocessorDefinitions^>$(PreprocessorDefinitions^);BCG729_STATIC;^</PreprocessorDefinitions^>
    echo   ^</PropertyGroup^>
    echo ^</Project^>
) > "%PJSIP_SRC_DIR%\Directory.Build.props"

REM ---- 9. build ----
REM Build the static library targets only. The bundled test/sample projects
REM (pjlib_test, samples, pjsua, ...) link via nmake/cl without a vcvars
REM environment and fail on system libs (Iphlpapi.lib, dsound.lib, ...).
set LIB_TARGETS=pjlib;pjlib_util;pjnath;pjmedia;pjmedia_codec;pjmedia_videodev;pjmedia_audiodev;pjsip_core;pjsip_simple;pjsip_ua;pjsua_lib;pjsua2_lib;libgsmcodec;libilbccodec;libresample;libspeex;libmilenage;libsrtp;libg7221codec;libbaseclasses;libwebrtc;libyuv
echo [9/10] Building PJSIP libraries (%BUILD_CONFIG% %BUILD_PLATFORM%), may take several minutes...
"%MSBUILD%" "%PJSIP_SRC_DIR%\pjproject-vs14.sln" /m /t:%LIB_TARGETS% /p:Configuration=%BUILD_CONFIG% /p:Platform=%BUILD_PLATFORM% /p:PlatformToolset=v143 /p:VisualStudioVersion=17.0 /v:m
if errorlevel 1 (
    echo [ERROR] PJSIP build failed.
    echo         Re-run the script or open pjproject-vs14.sln in Visual Studio for details.
    exit /b 1
)

REM ---- 10. collect artifacts to C:\pjsip ----
echo [10/10] Collecting libraries to %INSTALL_DIR%...
if not exist "%INSTALL_DIR%\include" mkdir "%INSTALL_DIR%\include"
if not exist "%INSTALL_DIR%\lib"     mkdir "%INSTALL_DIR%\lib"
if not exist "%INSTALL_DIR%\dll"     mkdir "%INSTALL_DIR%\dll"

REM headers
for %%M in (pjlib pjlib-util pjnath pjmedia pjsip) do (
    xcopy /s /e /i /y "%PJSIP_SRC_DIR%\%%M\include\*" "%INSTALL_DIR%\include\" >nul
)

REM static libraries (Release only, plain names for CMake)
REM Matches the pjproject-vs14.sln x64 Release output names, e.g.
REM   pjsip\lib\pjsua2-lib-x86_64-x64-vc14-Release.lib -> pjsua2.lib
REM   third_party\lib\libsrtp-x86_64-x64-vc14-Release.lib -> srtp.lib
call :collect_lib pjsua2          pjsip\lib\pjsua2-lib-*-Release.lib
call :collect_lib pjsua           pjsip\lib\pjsua-lib-*-Release.lib
call :collect_lib pjsip-ua        pjsip\lib\pjsip-ua-*-Release.lib
call :collect_lib pjsip-simple    pjsip\lib\pjsip-simple-*-Release.lib
call :collect_lib pjsip           pjsip\lib\pjsip-core-*-Release.lib
call :collect_lib pjmedia-codec   pjmedia\lib\pjmedia-codec-*-Release.lib
call :collect_lib pjmedia-videodev pjmedia\lib\pjmedia-videodev-*-Release.lib
call :collect_lib pjmedia-audiodev pjmedia\lib\pjmedia-audiodev-*-Release.lib
call :collect_lib pjmedia         pjmedia\lib\pjmedia-x86_64-*-Release.lib
call :collect_lib pjnath          pjnath\lib\pjnath-*-Release.lib
call :collect_lib pjlib-util      pjlib-util\lib\pjlib-util-*-Release.lib
call :collect_lib pj              pjlib\lib\pjlib-x86_64-*-Release.lib
call :collect_lib srtp            third_party\lib\libsrtp-*-Release.lib
call :collect_lib resample        third_party\lib\libresample-*-Release.lib
call :collect_lib gsmcodec        third_party\lib\libgsmcodec-*-Release.lib
call :collect_lib ilbccodec       third_party\lib\libilbccodec-*-Release.lib
call :collect_lib g7221codec      third_party\lib\libg7221codec-*-Release.lib
call :collect_lib webrtc          third_party\lib\libwebrtc-*-Release.lib
call :collect_lib yuv             third_party\lib\libyuv-*-Release.lib
call :collect_lib speex           third_party\lib\libspeex-*-Release.lib
call :collect_lib milenage        third_party\lib\libmilenage-*-Release.lib

REM OpenSSL libs - provide both CMake-friendly names (ssl/crypto) and DEFAULTLIB names (libssl/libcrypto)
REM PJSIP static libs embed DEFAULTLIB directives referencing libssl.lib/libcrypto.lib
if defined OPENSSL_LIB_DIR (
    if exist "!OPENSSL_LIB_DIR!\libssl.lib" (
        copy /y "!OPENSSL_LIB_DIR!\libssl.lib"    "%INSTALL_DIR%\lib\ssl.lib"       >nul
        copy /y "!OPENSSL_LIB_DIR!\libssl.lib"    "%INSTALL_DIR%\lib\libssl.lib"    >nul
    )
    if exist "!OPENSSL_LIB_DIR!\libcrypto.lib" (
        copy /y "!OPENSSL_LIB_DIR!\libcrypto.lib" "%INSTALL_DIR%\lib\crypto.lib"    >nul
        copy /y "!OPENSSL_LIB_DIR!\libcrypto.lib" "%INSTALL_DIR%\lib\libcrypto.lib" >nul
    )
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
exit /b 0

REM ---- helper: copy one Release static library to INSTALL_DIR\lib ----
:collect_lib
REM %1 = destination library name (without .lib)
REM %2 = source pattern relative to PJSIP_SRC_DIR
set "LIB_FOUND="
for %%f in ("%PJSIP_SRC_DIR%\%~2") do (
    if not defined LIB_FOUND (
        copy /y "%%f" "%INSTALL_DIR%\lib\%~1.lib" >nul
        set "LIB_FOUND=1"
        echo   %%~nxf
    )
)
if not defined LIB_FOUND echo   [WARN] %~1: no Release .lib found - check the build output
goto :eof
