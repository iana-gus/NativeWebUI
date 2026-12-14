@echo off
rem Builds the plugins for other people to download: Build\Release.bat <engine folder>
rem Writes Saved\Release\NativeWebUI-UE5.8-Win64.zip, and NativeWebUICommonUI-UE5.8-Win64.zip for games that use CommonUI.
setlocal
cd /d "%~dp0.."
set "Plugin=%CD%\Plugins\NativeWebUI"
set "Release=%CD%\Saved\Release"
set "Zip=%Release%\NativeWebUI-UE5.8-Win64.zip"
set "CommonUIPlugin=%CD%\Plugins\NativeWebUICommonUI"
set "CommonUIZip=%Release%\NativeWebUICommonUI-UE5.8-Win64.zip"
if not exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" (
	echo Usage: Build\Release.bat ^<engine folder^>, for example D:\UnrealEngine\UE_5.8
	exit /b 1
)
if exist "%Zip%" del "%Zip%"
if exist "%CommonUIZip%" del "%CommonUIZip%"

rem Games compile the plugin from source, so only the editor's files are built.
call "%~1\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%Plugin%\NativeWebUI.uplugin" -Package="%Release%\NativeWebUI" -NoTargetPlatforms || exit /b 1

rem BuildPlugin removes EnabledByDefault, without which Unreal leaves the plugin out of packaged Blueprint projects.
copy /y "%Plugin%\NativeWebUI.uplugin" "%Release%\NativeWebUI" >nul || exit /b 1
copy /y README.md "%Release%\NativeWebUI" >nul || exit /b 1
mkdir "%Release%\NativeWebUI\docs"
copy /y docs\styles.md "%Release%\NativeWebUI\docs" >nul || exit /b 1
copy /y docs\guide.md "%Release%\NativeWebUI\docs" >nul || exit /b 1
copy /y docs\input.md "%Release%\NativeWebUI\docs" >nul || exit /b 1
copy /y docs\compatibility.md "%Release%\NativeWebUI\docs" >nul || exit /b 1
mkdir "%Release%\NativeWebUI\docs\images"
copy /y docs\images\*.* "%Release%\NativeWebUI\docs\images" >nul || exit /b 1
del /s /q "%Release%\NativeWebUI\*.pdb" >nul

"%SystemRoot%\System32\tar.exe" -a -c -f "%Zip%" -C "%Release%" NativeWebUI || exit /b 1
echo Created %Zip%

rem BuildPlugin builds it in a project that also has the plugin it depends on.
call "%~1\Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin -Plugin="%CommonUIPlugin%\NativeWebUICommonUI.uplugin" -Dependencies="%Plugin%\NativeWebUI.uplugin" -Package="%Release%\NativeWebUICommonUI" -NoTargetPlatforms || exit /b 1
copy /y "%CommonUIPlugin%\NativeWebUICommonUI.uplugin" "%Release%\NativeWebUICommonUI" >nul || exit /b 1
del /s /q "%Release%\NativeWebUICommonUI\*.pdb" >nul
"%SystemRoot%\System32\tar.exe" -a -c -f "%CommonUIZip%" -C "%Release%" NativeWebUICommonUI || exit /b 1
echo Created %CommonUIZip%
