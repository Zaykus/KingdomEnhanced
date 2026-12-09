@echo off
setlocal enabledelayedexpansion

set ROOT=%~dp0..
if not defined COMPILER_BIN set COMPILER_BIN=%ROOT%\tools\w64devkit\bin
if not exist "%COMPILER_BIN%\g++.exe" set COMPILER_BIN=%ROOT%\tools\w64devkit\bin
if not exist "%COMPILER_BIN%\g++.exe" set COMPILER_BIN=%ROOT%\..\tools\w64devkit\bin
if not exist "%COMPILER_BIN%\g++.exe" set COMPILER_BIN=C:\msys64\mingw64\bin
set GXX=%COMPILER_BIN%\g++.exe
set WINDRES=%COMPILER_BIN%\windres.exe

if not exist "%GXX%" (
    echo Error: Compiler not found at %GXX%
    echo Run powershell -File tools\setup_compiler.ps1 first!
    exit /b 1
)

:: Ensure MinGW bin directory is in PATH so g++ can locate as, ld, etc.
set PATH=%COMPILER_BIN%;%PATH%

set TARGET=%~1
if "%TARGET%"=="" set TARGET=all
if /I "%TARGET%"=="insiders" set TARGET=dev

set BUILD_PUBLIC=0
set BUILD_DEV=0
if /I "%TARGET%"=="public" (
    set BUILD_PUBLIC=1
) else if /I "%TARGET%"=="dev" (
    set BUILD_DEV=1
) else if /I "%TARGET%"=="all" (
    set BUILD_PUBLIC=1
    set BUILD_DEV=1
) else (
    echo Usage: build.bat [public^|dev^|all]
    exit /b 1
)

set SRC=%ROOT%\src
set THIRD=%ROOT%\third_party
set IMGUI=%THIRD%\imgui
set MINHOOK=%THIRD%\minhook

set BUILD_ROOT=%ROOT%\build
if not exist "%BUILD_ROOT%" mkdir "%BUILD_ROOT%"

set DEPLOY_SRC=
if "%BUILD_PUBLIC%"=="1" (
    call :BuildChannel public 0 "%BUILD_ROOT%\public" || exit /b 1
    set DEPLOY_SRC=%BUILD_ROOT%\public\version.dll
)
if "%BUILD_DEV%"=="1" (
    call :BuildChannel dev 1 "%BUILD_ROOT%\dev" || exit /b 1
    set DEPLOY_SRC=%BUILD_ROOT%\dev\version.dll
)

if defined DEPLOY_SRC (
    copy /Y "%DEPLOY_SRC%" "%ROOT%\version.dll" >nul
    echo.
    echo [ACTIVE] Copied %DEPLOY_SRC% -^> "%ROOT%\version.dll"
    if exist "D:\Games\Kingdom Two Crowns" (
        copy /Y "%DEPLOY_SRC%" "D:\Games\Kingdom Two Crowns\version.dll" >nul
        echo [DEPLOY] Deployed to D:\Games\Kingdom Two Crowns\version.dll
        if not exist "D:\Games\Kingdom Two Crowns\KingdomEnhanced.ini" (
            copy /Y "%ROOT%\KingdomEnhanced.ini" "D:\Games\Kingdom Two Crowns\KingdomEnhanced.ini" >nul
            echo [DEPLOY] Initialized default D:\Games\Kingdom Two Crowns\KingdomEnhanced.ini
        )
    )
    if exist "D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns" (
        copy /Y "%DEPLOY_SRC%" "D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns\version.dll" >nul
        echo [DEPLOY] Deployed to D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns\version.dll
        if not exist "D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns\KingdomEnhanced.ini" (
            copy /Y "%ROOT%\KingdomEnhanced.ini" "D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns\KingdomEnhanced.ini" >nul
            echo [DEPLOY] Initialized default D:\Kingdom-Two-Crowns-AnkerGames\Kingdom_Two_Crowns\KingdomEnhanced.ini
        )
    )
)

echo.
echo [DONE] Channels built cleanly!
if "%BUILD_PUBLIC%"=="1" echo   - Public (With Music)   : %BUILD_ROOT%\public\version.dll
if "%BUILD_DEV%"=="1"    echo   - Dev    (With Music)   : %BUILD_ROOT%\dev\version.dll
exit /b 0

:BuildChannel
set CH_NAME=%~1
set CH_DEV=%~2
set CH_DIR=%~3
set CH_OUT=%CH_DIR%\version.dll
set CH_RES=%CH_DIR%\version_res.o

if not exist "%CH_DIR%" mkdir "%CH_DIR%"

if exist "%SRC%\core\version.rc" (
    echo Compiling version resources [%CH_NAME%]...
    pushd "%SRC%\core"
    "%WINDRES%" -DKE_BUILD_DEV=%CH_DEV% -i version.rc -o "%CH_RES%"
    set RC_ERR=!ERRORLEVEL!
    popd
    if !RC_ERR! neq 0 exit /b !RC_ERR!
)

set EXTRA_SRC="%SRC%\features\music_player.cpp"

echo =======================================================
echo Building Kingdom Enhanced [%CH_NAME%] (KE_BUILD_DEV=%CH_DEV%)
echo =======================================================

"%GXX%" -O2 -DNDEBUG -std=c++17 -DKE_BUILD_DEV=%CH_DEV% -shared -o "%CH_OUT%" ^
    "%SRC%\core\proxy.S" ^
    "%SRC%\core\version.def" ^
    "%CH_RES%" ^
    "%SRC%\core\dllmain.cpp" ^
    "%SRC%\core\il2cpp.cpp" ^
    "%SRC%\core\config.cpp" ^
    "%SRC%\core\updater.cpp" ^
    "%SRC%\localization\i18n.cpp" ^
    "%SRC%\localization\arabic_shaper.cpp" ^
    "%SRC%\ui\overlay.cpp" ^
    "%SRC%\ui\fonts.cpp" ^
    "%SRC%\ui\theme.cpp" ^
    "%SRC%\ui\menu.cpp" ^
    "%SRC%\ui\map.cpp" ^
    "%SRC%\ui\stamina.cpp" ^
    "%SRC%\features\cheats.cpp" ^
    "%SRC%\features\spawner.cpp" ^
    "%SRC%\features\lab.cpp" ^
    "%SRC%\features\hard.cpp" ^
    "%SRC%\features\monitor_catalog.cpp" ^
    "%SRC%\features\monitor_reader.cpp" ^
    "%SRC%\features\monitor_view.cpp" ^
    "%SRC%\features\monitor_hud.cpp" ^
    %EXTRA_SRC% ^
    "%IMGUI%\imgui.cpp" ^
    "%IMGUI%\imgui_draw.cpp" ^
    "%IMGUI%\imgui_tables.cpp" ^
    "%IMGUI%\imgui_widgets.cpp" ^
    "%IMGUI%\backends\imgui_impl_dx11.cpp" ^
    "%IMGUI%\backends\imgui_impl_dx12.cpp" ^
    "%MINHOOK%\src\buffer.c" ^
    "%MINHOOK%\src\hook.c" ^
    "%MINHOOK%\src\trampoline.c" ^
    "%MINHOOK%\src\hde\hde64.c" ^
    -I"%SRC%" ^
    -I"%SRC%\core" ^
    -I"%SRC%\ui" ^
    -I"%SRC%\features" ^
    -I"%SRC%\localization" ^
    -I"%MINHOOK%\include" ^
    -I"%IMGUI%" ^
    -I"%IMGUI%\backends" ^
    -static -static-libgcc -static-libstdc++ -Wall -Wno-unused-function ^
    -Wl,--dynamicbase -Wl,--nxcompat -Wl,--high-entropy-va -s ^
    -ldxguid -lshlwapi -ld3d11 -ld3d12 -ldxgi -lwinhttp

set GXX_ERR=!ERRORLEVEL!
if !GXX_ERR! neq 0 (
    echo.
    echo [FAILURE] [%CH_NAME%] Build failed with error code !GXX_ERR!
    exit /b !GXX_ERR!
)

echo [SUCCESS] built "%CH_OUT%"
exit /b 0
