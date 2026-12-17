# Contributing

Thank you for helping with Native Web UI. This page explains how to build the project, test a change, and send it.

Bug reports, documentation fixes and small changes are welcome as pull requests. For a new feature or a larger change, open an
issue first and describe what you want to do: the project owner makes the architecture and product decisions, and agreeing on an
approach first saves work on both sides. [docs/architecture.md](docs/architecture.md) explains how the plugin is built and why.

## What you need

- Unreal Engine 5.8. The launcher version is enough.
- Visual Studio with the C++ tools for games ("Game development with C++").
- [Node.js](https://nodejs.org), only to change the React package or the demo's components.
- Python with [fontTools](https://github.com/fonttools/fonttools) (MIT), only to change the variable font that the tests use, which
  `Build/MakeTestFont.py` writes.
- Windows. The plugin itself and the React build script (`Plugins/NativeWebUI/React/Build.mjs`) are written for every platform
  Unreal supports, but they and the tests have only been run on Windows so far.

Open `NativeWebUI.uproject` once in the editor to compile the modules and set up the demo.

## Building and testing

Run these in PowerShell from the repository root. Set `$UE` to your engine folder first, for example `D:\UnrealEngine\UE_5.8`.
Close the editor before compiling.

```powershell
# Compile the editor modules
& "$UE\Engine\Build\BatchFiles\Build.bat" NativeWebUIEditor Win64 Development "-Project=$PWD\NativeWebUI.uproject" -WaitMutex

# Plugin tests: layout, input, scripts, rendering and the editor tools
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\NativeWebUI.uproject" "-ExecCmds=Automation RunTests NativeWebUI;Quit" -unattended -nosplash -stdout

# Demo tests: run the game and use its HUD and pause menu, and the gamepad's accept button with CommonUI
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\NativeWebUI.uproject" /Engine/Maps/Entry -game -windowed -ResX=1280 -ResY=720 "-ExecCmds=Automation RunTests NativeWebUIDemo+NativeWebUICommonUI;Quit" -unattended -nosplash -stdout

# The same with CommonUI's game viewport client, as games that use CommonUI have
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\NativeWebUI.uproject" /Engine/Maps/Entry -game -windowed -ResX=1280 -ResY=720 '-ini:Engine:[/Script/Engine.Engine]:GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient' "-ExecCmds=Automation RunTests NativeWebUIDemo+NativeWebUICommonUI;Quit" -unattended -nosplash -stdout
```

Each test writes `Test Completed. Result={Success}` or `Result={Fail}` to the log, with the reason for each failure. Tests that
compare pictures save them to `Saved/NativeWebUI`.

After changes to packaging, file loading, fonts, or code that only builds outside the editor, also run the packaged test. It
packages a Shipping game, then runs the tests in a packaged Development game, the demo's and CommonUI's with both game viewport
clients. It takes several minutes and writes its
logs to `Saved/PackageTest/Logs`.

```powershell
Build\TestPackaged.bat $UE
```

### The README's screenshots

The plugin tests draw most of the README's screenshots. `NativeWebUI.Showcase` loads the screens in
`Plugins/NativeWebUI/Content/Showcase`, lays them out at 1280 by 720 and draws them at 1.5 times that, 1920 by 1080 pixels, the
smallest size Fab's gallery takes. It sets the inventory's values as a game would, draws the inspector beside it, and saves the
pictures to `Saved/NativeWebUI/Showcase`. Sizes in these screens are in `dp`, so that they scale. To change a screenshot, edit
its screen, run the test alone, and save the picture as a JPEG of about 90% quality over the one in `docs/images`:

```powershell
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\NativeWebUI.uproject" "-ExecCmds=Automation RunTests NativeWebUI.Showcase;Quit" -unattended -nosplash -stdout
```

| Picture | Screen |
|---|---|
| `docs/images/styles.jpg` | `Styles.rml` |
| `docs/images/data-binding.jpg` | `Inventory.rml` |
| `docs/images/forms.jpg` | `Settings.rml` |
| `docs/images/languages.jpg` | `Languages.rml` |
| `docs/images/inspector.jpg` | `Inventory.rml` with the inspector |
| Fab's thumbnail | `Thumbnail.rml` |

The HUD and pause menu pictures, `hud.jpg` and `pause-menu.png`, are `HUDAfter.png` and `PauseMenu.png` from the demo tests, run
in the demo's level at 1920 by 1080:

```powershell
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\NativeWebUI.uproject" -game -windowed -ResX=1920 -ResY=1080 "-ExecCmds=Automation RunTests NativeWebUIDemo.HUD+NativeWebUIDemo.PauseMenu;Quit" -unattended -nosplash -stdout
```

There is no automatic build or test run for pull requests yet: Unreal is too large for hosted runners, and a self-hosted runner
would run pull requests' code on a maintainer's computer. Run the tests yourself and say in the pull request which ones you ran.
Maintainers run the packaged test before each release.

## Rules for changes

- **No browser.** Do not add a browser or browser engine, such as CEF, a WebView or Unreal's Web Browser plugin. The plugin draws
  everything itself.
- **Licences.** Every dependency must be compatible with MIT. Record each one, with its licence, in the Licence section of the
  README. Do not read or copy source from projects whose licence does not allow it in an MIT project, such as RmlUiUnreal
  (noncommercial licence) or Folio (Commons Clause).
- **Upstream code.** The libraries in `Plugins/NativeWebUI/Source/ThirdParty` are copies of RmlUi, LunaSVG, PlutoVG and
  QuickJS-ng. Do not edit them. Work around a problem in the plugin's own code, or fix it upstream and update the copy as the
  `README.md` beside it explains. The one change, made by `Build/RenameThirdParty.mjs`, is underscores in place of hyphens in
  file names, for Fab.
- **Public headers.** Keep RmlUi and QuickJS types out of `Public/` headers. A change to a public header, a Blueprint node, a
  setting, the React package or the `ui` object in scripts changes what games rely on: say so in the pull request.
- **Shaders.** Run a new or changed shader with `-warp`, which renders in software, before running it on your graphics card. A
  shader that hangs the GPU can also crash other programs that use it, such as an open editor.
- **Tests.** Add or change a test for each change in behaviour, and run all tests before sending it. A pull request whose tests
  fail is not merged.
- **Speed.** For a change that may affect speed, run `NativeWebUI.Benchmark` before and after it and compare the results, as
  [performance](docs/performance.md#benchmark) describes.
- **Documentation.** Update the docs in the same change: the [guide](docs/guide.md) for what users do, the
  [style guide](docs/styles.md) for stylesheet properties, [input](docs/input.md) for keys and menus, and
  [architecture](docs/architecture.md) for how the plugin works inside and the decisions behind it. Write plainly, with short
  sentences, and describe what the reader sees and does.
- **Style.** Follow the code around your change: Unreal's naming and formatting, tabs for indentation, and a short comment where
  the reason for the code is not obvious. New files start with
  `// Copyright (c) 2026 iana-gus` and `// SPDX-License-Identifier: MIT` on two lines; Fab requires the copyright line in
  every source and header file.

## Sending a change

1. Fork the repository and make a branch for your change.
2. Make the change, with its tests and docs.
3. Compile and run the tests.
4. Open a pull request. Describe what changed and why, how you tested it, on which platforms, and any change to public APIs.
   For a visible change, add a screenshot.

## Publishing to Fab

`Build\Release.bat` writes `Saved/Release/NativeWebUI-UE5.8-Fab.zip`, the plugin's source without built files, which Fab builds
for each engine version itself. Before it builds, `Release.bat` checks the plugin the way Fab does: it builds it for the editor
and Win64 games with each file compiled on its own, so a missing include fails there. Run the packaged test too.

Some of Fab's requirements are not in the zip:

- `FabURL` in `NativeWebUI.uplugin` needs the product's ID, which Fab gives once the product exists:
  `"FabURL": "com.epicgames.launcher://ue/Fab/product/<ID>"`, with the ID from the end of the product's Publisher Portal address.
- The listing declares that the product uses third-party software, with the details from `Plugins/NativeWebUI/ThirdPartyNotices.md`
  in Fab's form for code plugins.
- The listing links to the documentation on GitHub. The documents are not in the zip, because Fab allows only letters, digits
  and underscores in file names.
- Fab needs a product version for each engine version, each with its own zip whose `EngineVersion` names that version.
- Native Web UI for CommonUI stays on GitHub. Fab does not allow a plugin that depends on another user-made plugin, and putting
  its module in Native Web UI would turn on CommonUI, and its action router, in every game.
- Fab installs code plugins into the engine (`Engine/Plugins/Fab`), not into the project. To try that, copy the plugin that
  `BuildPlugin` makes there, enable it in a new project and run the plugin tests, then remove it.

## Reporting a bug

Open an issue with:

- the Unreal Engine version and the platform;
- the smallest markup, stylesheet or component that shows the problem;
- what you expected and what happened, with a screenshot if it is visible;
- the lines from the Output Log that start with `LogNativeWebUI`.

The [inspector](docs/guide.md#inspecting-a-widget) shows a widget's elements, the styles that apply and where they come from, and
the document's log. It often explains the problem.

## Licence

By contributing, you agree that your contribution is released under the project's [MIT licence](LICENSE).
