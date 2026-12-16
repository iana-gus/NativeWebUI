@echo off
rem Copyright (c) 2026 iana-gus
rem SPDX-License-Identifier: MIT
rem Builds the React components of a project: Build.bat <project folder> [setup]
rem Runs Build.mjs, which does the work on every platform. See it for details.

rem Programs that were already open when Node.js was installed do not have it in their PATH.
set "PATH=%PATH%;%ProgramFiles%\nodejs"
where node >nul 2>nul || goto NoNode
node "%~dp0Build.mjs" %*
exit /b

:NoNode
if "%~2"=="setup" (echo Node.js was not found.& exit /b 1)
if exist "%~1\node_modules\native-web-ui" echo warning: Node.js was not found, so React components were not built.
exit /b 0
