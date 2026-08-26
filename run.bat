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

REM Clean and create build directory
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
mkdir "%BUILD_DIR%"
cd "%BUILD_DIR%"

REM CMake configuration
cmake .. -G "Visual Studio 17 2022" -A x64 -DPJSIP_ROOT=C:\pjsip >nul 2>&1
if errorlevel 1 (
    call :log_error "CMake configuration failed"
    exit /b 1
)

REM Build
cmake --build . --config Release -j%NUMBER_OF_PROCESSORS% >nul 2>&1
if errorlevel 1 (
    call :log_error "Build failed"
    exit /b 1
)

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
