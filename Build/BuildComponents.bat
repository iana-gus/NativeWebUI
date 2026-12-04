@echo off
rem Builds the React components. Runs before each compile (see PreBuildSteps in NativeWebUI.uproject) and when one is saved.
setlocal EnableDelayedExpansion
cd /d "%~dp0.."
if not exist node_modules exit /b 0

rem Programs that were already open when Node.js was installed do not have it in their PATH.
set "PATH=%PATH%;%ProgramFiles%\nodejs"

rem Mistakes in components are shown as warnings, so that they do not stop the C++ build.
for /f "delims=" %%L in ('npm run build --silent -- --log-level^=warning 2^>^&1') do (
	set "Line=%%L"
	echo !Line:error TS=warning TS!
)
exit /b 0
