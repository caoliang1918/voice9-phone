@echo off
REM Voice9 Phone Windows Startup Script
REM Usage: run.bat [build|restart|clean]

setlocal enabledelayedexpansion

set SCRIPT_DIR=%~dp0
set BUILD_DIR=%SCRIPT_DIR%build
set APP_PATH=%BUILD_DIR%\Release\Voice9Phone.exe

REM Check if running with admin privileges
net session >nul 2>&1
if %errorLevel% == 0 (
    set IS_ADMIN=1
) else (
    set IS_ADMIN=0
)

goto :main

:log_info
echo [INFO] %*
goto :eof

:log_warn
echo [WARN] %*
goto :eof

:log_error
echo [ERROR] %*
goto :eof

:is_running
tasklist /FI "IMAGENAME eq Voice9Phone.exe" 2>NUL | find /I /N "Voice9Phone.exe">NUL
if "%ERRORLEVEL%"=="0" (
    exit /b 0
) else (
    exit /b 1
)

:stop_app
call :is_running
if %errorlevel% equ 0 (
    call :log_info "Stopping existing Voice9Phone instance..."
    taskkill /F /IM Voice9Phone.exe >nul 2>&1
    timeout /t 2 /nobreak >nul
)
goto :eof

:build_app
call :log_info "Building Voice9Phone..."

cd /d "%SCRIPT_DIR%"

set BUILD_LOG=%BUILD_DIR%\build.log

REM Create build directory if needed (incremental build)
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd "%BUILD_DIR%"

REM Qt prefix: prefer QTDIR env var, otherwise try to locate windeployqt's Qt
if not defined QTDIR (
    for /f "delims=" %%i in ('where windeployqt 2^>nul') do (
        set QTDIR=%%~dpi..
        goto :qt_found
    )
)
:qt_found
if not defined QTDIR (
    call :log_error "QTDIR is not set and Qt was not found in PATH."
    call :log_error "Example: set QTDIR=C:\Qt\6.8.3\msvc2022_64"
    exit /b 1
)
call :log_info "Using Qt from %QTDIR%"

REM CMake configuration
cmake .. -G "Visual Studio 17 2022" -A x64 -DPJSIP_ROOT=C:\pjsip -DCMAKE_PREFIX_PATH="%QTDIR%" > "%BUILD_LOG%" 2>&1
if errorlevel 1 (
    call :log_error "CMake configuration failed. Last 30 lines of %BUILD_LOG%:"
    powershell -NoProfile -Command "Get-Content '%BUILD_LOG%' -Tail 30"
    exit /b 1
)

REM Build
cmake --build . --config Release --parallel > "%BUILD_LOG%" 2>&1
if errorlevel 1 (
    call :log_error "Build failed. Last 30 lines of %BUILD_LOG%:"
    powershell -NoProfile -Command "Get-Content '%BUILD_LOG%' -Tail 30"
    exit /b 1
)

REM Deploy Qt runtime and PJSIP runtime DLLs next to the exe
set DEPLOY_DIR=%BUILD_DIR%\Release
call :log_info "Deploying Qt runtime (windeployqt6)..."
"%QTDIR%\bin\windeployqt6.exe" --release --no-translations --qmldir "%SCRIPT_DIR%src\ui\qml" "%DEPLOY_DIR%\Voice9Phone.exe" >nul 2>&1
if errorlevel 1 (
    call :log_warn "windeployqt6 failed - Qt DLLs may be missing at runtime"
)
REM Copy FFmpeg DLLs
if exist "C:\ffmpeg\bin\*.dll" (
    copy /y "C:\ffmpeg\bin\*.dll" "%DEPLOY_DIR%\" >nul
)
REM Copy OpenSSL DLLs (TLS transport)
for %%p in ("C:\Program Files\OpenSSL-Win64\bin" "C:\OpenSSL-Win64\bin") do (
    if exist "%%~p\libssl-*.dll" (
        copy /y "%%~p\libssl-*.dll" "%DEPLOY_DIR%\" >nul
        copy /y "%%~p\libcrypto-*.dll" "%DEPLOY_DIR%\" >nul
        goto :openssl_deployed
    )
)
:openssl_deployed

call :log_info "Build completed successfully"
goto :eof

:start_app
if not exist "%APP_PATH%" (
    call :log_error "Application not found. Please run 'run.bat build' first."
    exit /b 1
)

call :log_info "Starting Voice9Phone..."
start "" "%APP_PATH%"

timeout /t 2 /nobreak >nul

call :is_running
if %errorlevel% equ 0 (
    call :log_info "Voice9Phone started successfully"
) else (
    call :log_error "Failed to start Voice9Phone"
    exit /b 1
)
goto :eof

:show_help
echo Usage: %0 [command]
echo.
echo Commands:
echo   build     Build the application
echo   restart   Restart the application ^(stop + start^)
echo   clean     Clean build directory
echo   status    Show application status
echo   help      Show this help message
echo.
echo If no command is specified, the script will:
echo   1. Stop any running instance
echo   2. Start the application ^(without rebuilding^)
goto :eof

:show_status
call :is_running
if %errorlevel% equ 0 (
    call :log_info "Voice9Phone is running"
    tasklist /FI "IMAGENAME eq Voice9Phone.exe" /FO TABLE /NH
) else (
    call :log_info "Voice9Phone is not running"
)
goto :eof

:main
if "%~1"=="" goto default_action

if /i "%~1"=="build" (
    call :stop_app
    call :build_app
    call :start_app
    goto :eof
)

if /i "%~1"=="restart" (
    call :stop_app
    call :start_app
    goto :eof
)

if /i "%~1"=="clean" (
    call :stop_app
    call :log_info "Cleaning build directory..."
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
    call :log_info "Cleaned"
    goto :eof
)

if /i "%~1"=="status" (
    call :show_status
    goto :eof
)

if /i "%~1"=="help" (
    call :show_help
    goto :eof
)

call :log_error "Unknown command: %~1"
call :show_help
exit /b 1

:default_action
call :stop_app
call :start_app
goto :eof
