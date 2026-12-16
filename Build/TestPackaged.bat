@echo off
rem Copyright (c) 2026 iana-gus
rem SPDX-License-Identifier: MIT
rem Packages the demo game and runs the tests in it: Build\TestPackaged.bat <engine folder>
rem 1. Packages a Shipping game, which checks that the plugin compiles and cooks for players.
rem 2. Packages a Development game and runs the plugin's and the demo's tests in it, from .pak and IoStore files, and the demo's
rem    again with CommonUI's game viewport client.
rem Writes the games to Saved\PackageTest and the test logs to Saved\PackageTest\Logs. Close the editor first.
setlocal
cd /d "%~dp0.."
set "Project=%CD%\NativeWebUI.uproject"
set "Out=%CD%\Saved\PackageTest"
set "UAT=%~1\Engine\Build\BatchFiles\RunUAT.bat"
if not exist "%UAT%" (
	echo Usage: Build\TestPackaged.bat ^<engine folder^>, for example D:\UnrealEngine\UE_5.8
	exit /b 1
)
if exist "%Out%" rmdir /s /q "%Out%"
mkdir "%Out%\Logs"

for %%C in (Shipping Development) do (
	echo Packaging %%C...
	call "%UAT%" BuildCookRun "-project=%Project%" -platform=Win64 -clientconfig=%%C -build -cook -stage -pak -iostore -archive "-archivedirectory=%Out%\%%C" -map=/Engine/Maps/Entry -noP4 -utf8output -unattended > "%Out%\Logs\Package%%C.log" 2>&1
	if errorlevel 1 (
		echo Packaging %%C failed. See %Out%\Logs\Package%%C.log
		exit /b 1
	)
)

set "Game=%Out%\Development\Windows\NativeWebUI.exe"
set Failed=0
for %%T in (NativeWebUI NativeWebUIDemo) do (
	echo Running %%T tests in the packaged game...
	"%Game%" /Engine/Maps/Entry -windowed -ResX=1280 -ResY=720 "-ExecCmds=Automation RunTests %%T;Quit" -unattended -nosplash -log=%%T.log > nul 2>&1
	copy /y "%Out%\Development\Windows\NativeWebUI\Saved\Logs\%%T.log" "%Out%\Logs" > nul
	findstr /c:"Result={Success}" "%Out%\Logs\%%T.log" > nul || set Failed=1
	findstr /c:"Result={Fail}" "%Out%\Logs\%%T.log" && set Failed=1
)
rem Games that use CommonUI use its game viewport client, which the demo does not.
echo Running NativeWebUIDemo and NativeWebUICommonUI tests with CommonUI's game viewport client...
"%Game%" /Engine/Maps/Entry -windowed -ResX=1280 -ResY=720 -ini:Engine:[/Script/Engine.Engine]:GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient "-ExecCmds=Automation RunTests NativeWebUIDemo+NativeWebUICommonUI;Quit" -unattended -nosplash -log=CommonUI.log > nul 2>&1
copy /y "%Out%\Development\Windows\NativeWebUI\Saved\Logs\CommonUI.log" "%Out%\Logs" > nul
findstr /c:"Result={Success}" "%Out%\Logs\CommonUI.log" > nul || set Failed=1
findstr /c:"Result={Fail}" "%Out%\Logs\CommonUI.log" && set Failed=1
if %Failed%==1 (
	echo Tests failed or did not run. See %Out%\Logs
	exit /b 1
)
echo All packaged tests passed.
