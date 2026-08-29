@echo off
setlocal enabledelayedexpansion
REM ===========================================================================
REM  THREE WAY SPLIT - Windows build
REM
REM  Produces:  build\ThreeWaySplit.exe   the game (loading screen and all)
REM             build\gang.wad            textures, city, story, weapons
REM
REM  Needs a C compiler. Either works:
REM    * MinGW-w64 gcc  - w64devkit, MSYS2 (pacman -S mingw-w64-x86_64-gcc),
REM                       or TDM-GCC, with gcc.exe on PATH
REM    * MSVC cl.exe    - run this from a "x64 Native Tools Command Prompt"
REM
REM  raylib is downloaded once into vendor\ the first time you build.
REM ===========================================================================

set "ROOT=%~dp0"
set "OUT=%ROOT%build"
set "VENDOR=%ROOT%vendor"
set "RAYVER=5.5"

set "SRC=%ROOT%src\main.c %ROOT%src\game.c %ROOT%src\actor.c %ROOT%src\vehicle.c %ROOT%src\mission.c %ROOT%src\weapon.c %ROOT%src\audio.c %ROOT%src\city.c %ROOT%src\render.c %ROOT%src\wad.c %ROOT%src\texgen.c"
set "TOOLSRC=%ROOT%tools\makewad.c %ROOT%tools\storydata.c %ROOT%src\texgen.c"

if not exist "%OUT%" mkdir "%OUT%"
if not exist "%VENDOR%" mkdir "%VENDOR%"

REM --------------------------------------------------------- pick a compiler
set "TOOLCHAIN="
where gcc >nul 2>nul && set "TOOLCHAIN=gcc"
if not defined TOOLCHAIN ( where cl >nul 2>nul && set "TOOLCHAIN=msvc" )

if not defined TOOLCHAIN (
    echo.
    echo   No C compiler found on PATH.
    echo.
    echo   Install one of these, then run build.bat again:
    echo     w64devkit   https://github.com/skeeto/w64devkit/releases
    echo     MSYS2       pacman -S mingw-w64-x86_64-gcc
    echo     Visual Studio Build Tools, then use the x64 Native Tools prompt
    echo.
    exit /b 1
)
echo [1/4] toolchain: %TOOLCHAIN%

REM ------------------------------------------------------------------ raylib
if "%TOOLCHAIN%"=="gcc" (
    set "RAYNAME=raylib-%RAYVER%_win64_mingw-w64"
) else (
    set "RAYNAME=raylib-%RAYVER%_win64_msvc16"
)
set "RAYDIR=%VENDOR%\!RAYNAME!"

if not exist "!RAYDIR!\include\raylib.h" (
    echo [2/4] fetching raylib %RAYVER% ...
    set "RAYURL=https://github.com/raysan5/raylib/releases/download/%RAYVER%/!RAYNAME!.zip"
    powershell -NoProfile -ExecutionPolicy Bypass -Command ^
        "[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; Invoke-WebRequest -Uri '!RAYURL!' -OutFile '%VENDOR%\raylib.zip'; Expand-Archive -Path '%VENDOR%\raylib.zip' -DestinationPath '%VENDOR%' -Force; Remove-Item '%VENDOR%\raylib.zip'"
    if not exist "!RAYDIR!\include\raylib.h" (
        echo   raylib download failed. Grab !RAYNAME!.zip by hand,
        echo   unzip it into vendor\ so vendor\!RAYNAME!\include\raylib.h exists.
        exit /b 1
    )
) else (
    echo [2/4] raylib already in vendor\
)

REM ------------------------------------------------- build the packer, pack
echo [3/4] building gang.wad ...
if "%TOOLCHAIN%"=="gcc" (
    gcc -O2 -std=c99 -I"%ROOT%src" %TOOLSRC% -o "%OUT%\makewad.exe" -lm
) else (
    cl /nologo /O2 /I"%ROOT%src" %TOOLSRC% /Fe:"%OUT%\makewad.exe" /Fo:"%OUT%\\" >nul
)
if errorlevel 1 ( echo   packer build failed & exit /b 1 )
"%OUT%\makewad.exe" "%OUT%\gang.wad"
if errorlevel 1 ( echo   wad build failed & exit /b 1 )

REM ------------------------------------------------------------- build game
echo [4/4] building ThreeWaySplit.exe ...
if "%TOOLCHAIN%"=="gcc" (
    gcc -O2 -std=c99 -I"%ROOT%src" -I"!RAYDIR!\include" %SRC% ^
        -o "%OUT%\ThreeWaySplit.exe" ^
        -L"!RAYDIR!\lib" -lraylib -lopengl32 -lgdi32 -lwinmm -lm -mwindows
) else (
    cl /nologo /O2 /I"%ROOT%src" /I"!RAYDIR!\include" %SRC% ^
        /Fe:"%OUT%\ThreeWaySplit.exe" /Fo:"%OUT%\\" ^
        /link /LIBPATH:"!RAYDIR!\lib" raylib.lib opengl32.lib gdi32.lib winmm.lib shell32.lib ^
        /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup >nul
)
if errorlevel 1 ( echo   game build failed & exit /b 1 )

del /q "%OUT%\*.obj" >nul 2>nul
echo.
echo   done:  %OUT%\ThreeWaySplit.exe
echo          %OUT%\gang.wad
echo.
echo   Run it from the build folder so the exe finds gang.wad.
endlocal
