@ECHO OFF
REM Mix Two local Windows build helper (MSVC Build Tools + Ninja + Mixxx buildenv).
REM   tools\mixtwo_windows.bat configure      Configure build\x64__portable
REM   tools\mixtwo_windows.bat build [target] Build everything or one target (e.g. mixxx-test)
REM   tools\mixtwo_windows.bat test [gtest args]  Run mixxx-test, e.g. --gtest_filter=*Midi*
REM   tools\mixtwo_windows.bat                No arguments (e.g. a double-click in Explorer):
REM                                               the same as "run"; the window stays open if
REM                                               the build or Mix Two fails.
REM   tools\mixtwo_windows.bat run [--nobuild] [mixxx args]
REM                                               Build everything, then run Mix Two with a
REM                                               separate dev profile (MIXTWO_PROFILE, default
REM                                               build\mixtwo-profile), e.g. run --controller-debug.
REM                                               --nobuild starts the current build without building.
REM   tools\mixtwo_windows.bat roadmap        Update the roadmap data and open the project
REM                                               roadmap (docs\roadmap\index.html) in the browser.
REM   tools\mixtwo_windows.bat manager        Start the roadmap helper and open the Manager tab.
SETLOCAL
SET MIXXX_ROOT=%~dp0..
FOR %%I IN ("%MIXXX_ROOT%") DO SET MIXXX_ROOT=%%~fI
SET BUILD_DIR=%MIXXX_ROOT%\build\x64__portable
SET BUILDENV_NAME=mixxx-deps-2.7-x64-windows-1c20f84a
SET MIXXX_VCPKG_ROOT=%MIXXX_ROOT%\buildenv\%BUILDENV_NAME%
SET DEPS=%MIXXX_VCPKG_ROOT%\installed\x64-windows
IF NOT DEFINED MIXTWO_BUILDTOOLS SET MIXTWO_BUILDTOOLS=Z:\Program Files\BuildTools
SET NINJA=%MIXTWO_BUILDTOOLS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe

IF NOT DEFINED MIXTWO_PROFILE SET MIXTWO_PROFILE=%MIXXX_ROOT%\build\mixtwo-profile

SET DOUBLECLICK=
IF "%~1"=="" GOTO :RUN_DEFAULT
IF /I "%1"=="test" GOTO :TEST
IF /I "%1"=="run" GOTO :RUN
IF /I "%1"=="configure" GOTO :CONFIGURE
IF /I "%1"=="build" GOTO :BUILD
IF /I "%1"=="roadmap" GOTO :ROADMAP
IF /I "%1"=="manager" GOTO :MANAGER
ECHO Usage: %~nx0 configure ^| build [target] ^| test [gtest args] ^| run [--nobuild] [mixxx args] ^| roadmap ^| manager
EXIT /B 1

REM Exit codes are returned with a top-level EXIT /B only: inside a
REM parenthesized block %ERRORLEVEL% is read too early, and "cmd /c" loses an
REM EXIT /B there.

:CONFIGURE
REM vcvars64 reports a missing vswhere.exe on stderr; it is harmless.
CALL "%MIXTWO_BUILDTOOLS%\VC\Auxiliary\Build\vcvars64.bat" >NUL 2>&1 || EXIT /B 1
cmake -S "%MIXXX_ROOT%" -B "%BUILD_DIR%" -G Ninja ^
    -DCMAKE_MAKE_PROGRAM="%NINJA%" ^
    -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
    -DCMAKE_TOOLCHAIN_FILE="%MIXXX_VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
    -DMIXXX_VCPKG_ROOT="%MIXXX_VCPKG_ROOT%" ^
    -DVCPKG_TARGET_TRIPLET=x64-windows ^
    -DBUILDENV_BASEPATH="%MIXXX_ROOT%\buildenv" ^
    -DBUILDENV_URL=https://downloads.mixxx.org/dependencies/2.7/Windows/%BUILDENV_NAME%.zip ^
    -DBUILDENV_SHA256=77b75ab17f06e07b1c140e90f86aafb8658d66d8d581d488ab9b9545996fdc6e ^
    -DGIT_DESCRIBE=2.7-mixtwo ^
    -DOPTIMIZE=portable ^
    -DQT6=ON -DSTATIC_DEPS=OFF -DKEYFINDER=OFF ^
    -DBATTERY=ON -DBROADCAST=ON -DBULK=ON -DHID=ON -DHSS1394=ON ^
    -DFFMPEG=ON -DLILV=ON -DMAD=ON -DMEDIAFOUNDATION=ON -DMODPLUG=ON ^
    -DOPUS=ON -DQTKEYCHAIN=ON -DVINYLCONTROL=ON -DWAVPACK=ON ^
    -DLOCALECOMPARE=ON -DDEBUG_ASSERTIONS_FATAL=ON ^
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
EXIT /B %ERRORLEVEL%

:ROADMAP
CALL :FIND_PYTHON || EXIT /B 1
%PYTHON% "%MIXXX_ROOT%\tools\roadmap_site.py"
START "" "%MIXXX_ROOT%\docs\roadmap\index.html"
EXIT /B 0

:MANAGER
CALL :FIND_PYTHON || EXIT /B 1
%PYTHON% "%MIXXX_ROOT%\tools\roadmap_site.py" manager
EXIT /B %ERRORLEVEL%

REM Python on PATH, then the py launcher, then the usual per-user installs.
:FIND_PYTHON
SET PYTHON=
python --version >NUL 2>&1 && SET PYTHON=python
IF NOT DEFINED PYTHON py -3 --version >NUL 2>&1 && SET PYTHON=py -3
IF NOT DEFINED PYTHON FOR /D %%D IN ("%LOCALAPPDATA%\Python\pythoncore-3*") DO IF EXIST "%%D\python.exe" SET PYTHON="%%D\python.exe"
IF NOT DEFINED PYTHON FOR /D %%D IN ("%LOCALAPPDATA%\Programs\Python\Python3*") DO IF EXIST "%%D\python.exe" SET PYTHON="%%D\python.exe"
IF DEFINED PYTHON EXIT /B 0
ECHO Python 3 not found. Install it from python.org, or add python to PATH.
EXIT /B 1

:BUILD
CALL "%MIXTWO_BUILDTOOLS%\VC\Auxiliary\Build\vcvars64.bat" >NUL 2>&1 || EXIT /B 1
"%NINJA%" -C "%BUILD_DIR%" %2
EXIT /B %ERRORLEVEL%

:RUN
REM Forward the raw arguments, as for :TEST.
SET "RUN_ARGS=%*"
CALL SET "RUN_ARGS=%%RUN_ARGS:*run=%%"
IF NOT DEFINED RUN_ARGS SET "RUN_ARGS= "
REM --nobuild skips the build and starts the current one.
SET NOBUILD=
IF NOT "%RUN_ARGS:--nobuild=%"=="%RUN_ARGS%" (
    SET NOBUILD=1
    CALL SET "RUN_ARGS=%%RUN_ARGS:--nobuild=%%"
)
GOTO :RUN_BUILD

:RUN_DEFAULT
SET DOUBLECLICK=1
SET "RUN_ARGS= "
SET NOBUILD=

:RUN_BUILD
IF DEFINED NOBUILD GOTO :RUN_START
REM Build everything first, so that the app always matches the source.
ECHO Building Mix Two. Use "run --nobuild" to start the current build instead.
CALL "%MIXTWO_BUILDTOOLS%\VC\Auxiliary\Build\vcvars64.bat" >NUL 2>&1 || GOTO :RUN_BUILD_FAILED
"%NINJA%" -C "%BUILD_DIR%"
IF ERRORLEVEL 1 GOTO :RUN_BUILD_FAILED
:RUN_START
IF NOT EXIST "%BUILD_DIR%\mixtwo.exe" GOTO :RUN_NOT_BUILT
REM Keep Mix Two away from an installed Mixxx's profile in %%LOCALAPPDATA%%\Mixxx.
IF NOT EXIST "%MIXTWO_PROFILE%" MKDIR "%MIXTWO_PROFILE%"
SET PATH=%DEPS%\bin;%DEPS%\Qt6\bin;%PATH%
SET QT_PLUGIN_PATH=%DEPS%\Qt6\plugins
SET QML_IMPORT_PATH=%DEPS%\Qt6\qml
SET QML2_IMPORT_PATH=%DEPS%\Qt6\qml
ECHO Profile: %MIXTWO_PROFILE%
"%BUILD_DIR%\mixtwo.exe" --settings-path "%MIXTWO_PROFILE%" %RUN_ARGS%
IF ERRORLEVEL 1 GOTO :RUN_FAILED
EXIT /B 0

:RUN_FAILED
SET RUN_EXIT=%ERRORLEVEL%
ECHO Mix Two exited with code %RUN_EXIT%.
IF DEFINED DOUBLECLICK PAUSE
EXIT /B %RUN_EXIT%

:RUN_BUILD_FAILED
ECHO Build failed; not starting Mix Two.
IF DEFINED DOUBLECLICK PAUSE
EXIT /B 1

:RUN_NOT_BUILT
ECHO mixtwo.exe not found. Build it first: %~nx0 build mixxx
IF DEFINED DOUBLECLICK PAUSE
EXIT /B 1

:TEST
REM Forward the raw arguments: %1..%9 would split --gtest_filter=... at "=".
SET "TEST_ARGS=%*"
CALL SET "TEST_ARGS=%%TEST_ARGS:*test=%%"
SET PATH=%DEPS%\bin;%DEPS%\Qt6\bin;%PATH%
SET QT_PLUGIN_PATH=%DEPS%\Qt6\plugins
SET QML_IMPORT_PATH=%DEPS%\Qt6\qml
SET QML2_IMPORT_PATH=%DEPS%\Qt6\qml
SET QT_QPA_PLATFORM=offscreen
cd /d "%BUILD_DIR%"
.\mixxx-test.exe %TEST_ARGS%
EXIT /B %ERRORLEVEL%
