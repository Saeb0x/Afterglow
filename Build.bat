@echo off
setlocal enabledelayedexpansion

call vcvarsall.bat x64 >nul 2>&1
if %errorlevel% neq 0 (
	echo [Afterglow] Failed to call vcvarsall.bat. Ensure Microsoft C/C++ build tools are installed and vcvarsall.bat is accessible from the current environment.
	endlocal
	exit /b 1
)

set BUILD=Debug
if /i "%1"=="release" set BUILD=Release

set BUILD_DIR=%~dp0Build\%BUILD%
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
pushd "%BUILD_DIR%"

xcopy "%~dp0Data" "%BUILD_DIR%\Data" /S /D /I /Y /Q >nul 2>&1
if !errorlevel! neq 0 goto error

set COMMON_COMPILE_FLAGS=/nologo /std:c++14 /permissive- /W4 /WX /wd4505 /wd4201 /GR- /EHa-
set COMMON_INCLUDES=/I"%~dp0Src"
set COMMON_LINKER_FLAGS=/nologo /INCREMENTAL:NO
set COMMON_LIBS=Kernel32.lib User32.lib Ole32.lib Windowscodecs.lib Gdi32.lib Opengl32.lib
set COMMON_MACROS=/DAG_WINDOWS=1

if "%BUILD%"=="Debug" (
	echo [Afterglow] Compiling and linking [Debug]...

	del *.pdb >nul 2>&1
	set RANDOM_VALUE=!RANDOM!

	cl %COMMON_COMPILE_FLAGS% /MTd /Zi /Od %COMMON_MACROS% /DAG_DEBUG=1 /LD ^
	%COMMON_INCLUDES% ^
	"%~dp0Src\Afterglow.cpp" ^
	/Fd"AfterglowGame_!RANDOM_VALUE!.pdb" /Fe"AfterglowGame.dll" ^
	/link %COMMON_LINKER_FLAGS% /DEBUG /PDB:AfterglowGame_!RANDOM_VALUE!.pdb /MAP:AfterglowGame.map /EXPORT:GameUpdate /EXPORT:GameRender
	if !errorlevel! neq 0 goto error

	cl %COMMON_COMPILE_FLAGS% /MTd /Zi /Od %COMMON_MACROS% /DAG_DEBUG=1 ^
	%COMMON_INCLUDES% /I"%~dp0External"^
	"%~dp0Src\Platform\Windows\AfterglowWin32.cpp" ^
	/Fd"Afterglow.pdb" /Fe"Afterglow.exe" ^
	/link %COMMON_LINKER_FLAGS% /DEBUG /PDB:Afterglow.pdb /MAP:Afterglow.map %COMMON_LIBS%
	if !errorlevel! neq 0 goto error
) else (
	echo [Afterglow] Compiling and linking [Release]...

	cl %COMMON_COMPILE_FLAGS% /MT /O2 %COMMON_MACROS% /DAG_RELEASE=1 /LD ^
	%COMMON_INCLUDES% ^
	"%~dp0Src\Afterglow.cpp" ^
	/Fe"AfterglowGame.dll" ^
	/link %COMMON_LINKER_FLAGS% /EXPORT:GameUpdate /EXPORT:GameRender
	if !errorlevel! neq 0 goto error

	cl %COMMON_COMPILE_FLAGS% /MT /O2 %COMMON_MACROS% /DAG_RELEASE=1 ^
	%COMMON_INCLUDES% /I"%~dp0External" ^
	"%~dp0Src\Platform\Windows\AfterglowWin32.cpp" ^
	/Fe"Afterglow.exe" ^
	/link %COMMON_LINKER_FLAGS% %COMMON_LIBS%
	if !errorlevel! neq 0 goto error
)

echo.
echo [Afterglow] Build succeeded.
popd
endlocal
exit /b 0

:error
echo.
echo [Afterglow] Build failed.
popd
endlocal
exit /b 1