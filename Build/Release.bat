@echo off
rem Copyright (c) 2026 iana-gus
rem SPDX-License-Identifier: MIT
rem Builds the plugins for other people to download: Build\Release.bat <engine folder>
rem Writes Saved\Release\NativeWebUI-UE5.8-Win64.zip, and NativeWebUICommonUI-UE5.8-Win64.zip for games that use CommonUI, to download
rem from GitHub, and NativeWebUI-UE5.8-Fab.zip, the source that Fab builds itself.
setlocal
cd /d "%~dp0.."
set "Plugin=%CD%\Plugins\NativeWebUI"
set "Release=%CD%\Saved\Release"
set "Zip=%Release%\NativeWebUI-UE5.8-Win64.zip"
set "FabZip=%Release%\NativeWebUI-UE5.8-Fab.zip"
set "CommonUIPlugin=%CD%\Plugins\NativeWebUICommonUI"
set "CommonUIZip=%Release%\NativeWebUICommonUI-UE5.8-Win64.zip"
if not exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" (
	echo Usage: Build\Release.bat ^<engine folder^>, for example D:\UnrealEngine\UE_5.8
	exit /b 1
)
if exist "%Zip%" del "%Zip%"
if exist "%CommonUIZip%" del "%CommonUIZip%"
if exist "%FabZip%" del "%FabZip%"

rem Builds the editor and Win64 games, as Fab does, with each file compiled on its own, so that a missing include fails here.
call "%~1\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%Plugin%\NativeWebUI.uplugin" -Package="%Release%\NativeWebUI" -TargetPlatforms=Win64 -StrictIncludes || exit /b 1
rem Games compile the plugin from source, so the zip leaves out the games' libraries.
rmdir /s /q "%Release%\NativeWebUI\Intermediate\Build\Win64\UnrealGame" "%Release%\NativeWebUI\Intermediate\Build\Win64\x64\UnrealGame"

rem BuildPlugin removes EnabledByDefault, without which Unreal leaves the plugin out of packaged Blueprint projects.
copy /y "%Plugin%\NativeWebUI.uplugin" "%Release%\NativeWebUI" >nul || exit /b 1
copy /y README.md "%Release%\NativeWebUI" >nul || exit /b 1
rem Robocopy's exit codes below 8 mean success.
robocopy docs "%Release%\NativeWebUI\docs" /e /njh /njs /nfl /ndl >nul
if errorlevel 8 exit /b 1
del /s /q "%Release%\NativeWebUI\*.pdb" >nul

"%SystemRoot%\System32\tar.exe" -a -c -f "%Zip%" -C "%Release%" NativeWebUI || exit /b 1
echo Created %Zip%

rem Fab wants the plugin's source without built files, and builds it for each engine version itself. The listing links to the
rem documentation on GitHub, as Fab allows only letters, digits and underscores in file names.
set "FabFolder=%Release%\Fab\NativeWebUI"
if exist "%Release%\Fab" rmdir /s /q "%Release%\Fab"
robocopy "%Plugin%" "%FabFolder%" /e /xd Binaries Intermediate /njh /njs /nfl /ndl >nul
if errorlevel 8 exit /b 1
copy /y README.md "%FabFolder%" >nul || exit /b 1
"%SystemRoot%\System32\tar.exe" -a -c -f "%FabZip%" -C "%Release%\Fab" NativeWebUI || exit /b 1
echo Created %FabZip%

rem BuildPlugin builds it in a project that also has the plugin it depends on.
call "%~1\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%CommonUIPlugin%\NativeWebUICommonUI.uplugin" -Dependencies="%Plugin%\NativeWebUI.uplugin" -Package="%Release%\NativeWebUICommonUI" -NoTargetPlatforms || exit /b 1
copy /y "%CommonUIPlugin%\NativeWebUICommonUI.uplugin" "%Release%\NativeWebUICommonUI" >nul || exit /b 1
del /s /q "%Release%\NativeWebUICommonUI\*.pdb" >nul
"%SystemRoot%\System32\tar.exe" -a -c -f "%CommonUIZip%" -C "%Release%" NativeWebUICommonUI || exit /b 1
echo Created %CommonUIZip%
