@echo off
setlocal

set BUILD=Debug
if /i "%1"=="release" set BUILD=Release

set BUILD_DIR=%~dp0Build\%BUILD%

if exist "%BUILD_DIR%" (
	pushd "%BUILD_DIR%"

	if not exist "Afterglow.exe" (
		echo [Afterglow] Afterglow.exe not found. Run Build.bat %BUILD% first.
		popd
		endlocal
		exit /b 1
	)

	start "" "Afterglow.exe"
	popd
	endlocal
	exit /b 0
) else (
	echo [Afterglow] Afterglow.exe not found. Run Build.bat %BUILD% first.
	endlocal
	exit /b 1
)