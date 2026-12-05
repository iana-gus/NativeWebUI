@echo off
rem Builds the React components of a project: Build.bat <project folder> [setup]
rem Runs before each compile (see NativeWebUI.uplugin) and when a component is saved. "setup" first installs the tools with npm.
setlocal EnableDelayedExpansion
cd /d "%~1" || exit /b 1

rem Programs that were already open when Node.js was installed do not have it in their PATH.
set "PATH=%PATH%;%ProgramFiles%\nodejs"

if "%~2"=="setup" (
	rem Without a package.json, npm would install into a parent folder that has one.
	if not exist package.json echo { "private": true }>package.json
	if not exist tsconfig.json echo { "extends": "native-web-ui/tsconfig.json", "include": ["Content"] }>tsconfig.json
	call npm install --save-dev --loglevel=error "%~dp0." 2>&1 >nul || exit /b 1
)
if not exist node_modules\native-web-ui exit /b 0
dir /s /b Content\*.tsx >nul 2>nul || exit /b 0

rem Mistakes in components are shown as warnings, so that they do not stop the C++ build.
set "PATH=%CD%\node_modules\.bin;%PATH%"
set "Bundle=esbuild "Content/**/*.tsx" --bundle --minify --target=es2023 --outdir=Content --outbase=Content --log-level=warning"
for /f "delims=" %%L in ('tsc 2^>^&1 ^&^& !Bundle! 2^>^&1') do (
	set "Line=%%L"
	echo !Line:error TS=warning TS!
)
exit /b 0
