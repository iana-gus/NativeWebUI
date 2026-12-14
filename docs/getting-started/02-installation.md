# 2. Installation

Previous: [1. Introduction](01-introduction.md) · [Getting started](README.md) · Next: [3. A first screen](03-first-screen.md)

## Requirements

| Need | For | Notes |
|---|---|---|
| Unreal Engine 5.8 | Everything | Tested on Windows |
| Visual Studio with the C++ tools ("Game development with C++") | Packaging any game, even a Blueprint-only one; building the plugin from source | Unreal compiles the plugin into the game |
| [Node.js](https://nodejs.org), a current LTS version | Writing React components only | Games run the built scripts without it. Players never need it |
| A text editor | Writing markup, stylesheets, components and scripts | Visual Studio Code works well; see [below](#setting-up-a-text-editor) |

## Installing the plugin

1. **Get the plugin.** Download the release zip and unpack it into your project's `Plugins` folder, so that you have
   `<Project>/Plugins/NativeWebUI/NativeWebUI.uplugin`. To use the latest source instead, copy `Plugins/NativeWebUI` from the
   repository there. Create the `Plugins` folder if the project has none.
2. **Turn it on.** Open the project, turn on **Native Web UI** in **Edit > Plugins**, and restart the editor. This also turns on
   **Enhanced Input**, which decides which keys menus use.
3. **Check it.** Right-click in a Content Browser folder: the menu has a **Web UI** section with **UI Markup**, **UI Stylesheet**,
   **React Component** and **UI Script**. The UMG designer's palette has a **Native Web UI** category.

The plugin must be in the project's own `Plugins` folder, not the engine's: its editor tools and packaging rely on it.

A Blueprint-only project can use the plugin in the editor straight away. To package it, Unreal turns the project into one that
compiles the plugin, which needs Visual Studio.

### Games that use CommonUI

CommonUI turns the gamepad's accept button into a mouse click at the middle of the focused widget. For a document, that is rarely
the selected button. If your game uses CommonUI, also install **Native Web UI for CommonUI**:

1. Unpack its zip from the GitHub release into `Plugins`, or copy `Plugins/NativeWebUICommonUI` from the repository. It is only on
   GitHub, also for Native Web UI from Fab.
2. Turn on **Native Web UI for CommonUI** in **Edit > Plugins** and restart.

If your game has its own CommonUI action router, read [Games that use CommonUI](../input.md#games-that-use-commonui). Games
without CommonUI do not need this plugin.

## Setting up React components

Skip this until you write your first component.

1. Install [Node.js](https://nodejs.org), then restart the editor so that it finds it.
2. In the Content Browser, choose **Web UI > React Component** and save the new file once. The editor offers to set up React for
   the project. Choose **Set Up**: npm downloads Preact, TypeScript and esbuild into the project folder, then builds the component.
3. The setup adds `package.json`, `package-lock.json`, `tsconfig.json` and `node_modules` to the project folder. Commit the first
   three; keep `node_modules` out of version control. Anyone who clones the project gets the same offer.

To set up or build by hand, in a terminal in the project folder:

```powershell
node Plugins/NativeWebUI/React/Build.mjs . setup
```

```powershell
node Plugins/NativeWebUI/React/Build.mjs .
```

On Windows, `Plugins\NativeWebUI\React\Build.bat .` does the same and also finds Node.js installed after the terminal was opened.

The editor and the compile look for Node.js in the `PATH` and where its installers put it. Node.js installed with a version
manager such as nvm is only found when the editor is started from a terminal that has it in the `PATH`. Without Node.js, the
compile warns and uses the scripts built last time.

**Upgrading from 0.2 or earlier:** those versions used React itself. Run the setup command above once; components need no
changes. [Upgrading from 0.1](../compatibility.md#upgrading-from-01) lists the renames of version 0.2.

## Setting up a text editor

Double-clicking a markup, stylesheet, component or script file in the Content Browser opens it in the program Windows uses for its
type. Set that up once: in Explorer, right-click a `.rml` file, choose **Open with**, pick your editor and tick **Always**. Do the
same for `.rcss`, `.tsx` and `.js`.

In Visual Studio Code, tell it what the new extensions are, so that you get highlighting and completion. In your user or
workspace `settings.json`:

```json
"files.associations": {
	"*.rml": "html",
	"*.rcss": "css"
}
```

The CSS mode will flag RmlUi's own properties, such as `decorator`, as unknown; that is expected. For components, Visual Studio
Code uses the `tsconfig.json` that the setup added, so types, completion and errors work for `react` and `native-web-ui`.

## A tour of the demo

The plugin's repository is also a small game, which is the best place to see each feature working. Open `NativeWebUI.uproject`
and press Play.

| What | Where | Shows |
|---|---|---|
| The HUD | `Content/UI/HUD` | A React component: health and stamina bars, ammo, item slots, an objective, and a compass with an objective marker. The game sends the compass its heading every frame, rounded |
| The pause menu | `Content/UI/PauseMenu` | A React component with two pages, a slider, a checkbox and a text field. Works with the mouse, keyboard, gamepad and touch. An Unreal material glows behind the selected button |
| The menu's C++ | `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` | A User Widget that creates its Native Web UI widget in code, opens with an input action, pauses the game, and handles the menu's events. The player controller also sends the HUD its values here |
| The HUD's Blueprints | `Content/UI/BP_HUD`, `BP_WebGameMode` | A HUD class that shows `WBP_HUD`, and the game mode that uses it |
| Input | `Content/Input/IA_Pause`, `IMC_Game`, `Content/UI/DA_UIInput` | The pause action, the game's mapping context, and an input asset that sends `togglePause` to the menu |

Press P, or the gamepad's menu button, to open the pause menu. In Play in Editor, Escape stops the session before the game sees it;
use P or Shift+Escape. See [Escape in Play in Editor](../input.md#escape-in-play-in-editor).

While it runs, open **Tools > Instrumentation > Debug > Native Web UI Inspector** to look inside both screens, and edit
`Content/UI/HUD/HUD.rcss` to see live reload.

## Building and testing from source

If you change the plugin itself, [CONTRIBUTING.md](../../CONTRIBUTING.md) has the commands to compile and run its tests.

Previous: [1. Introduction](01-introduction.md) · [Getting started](README.md) · Next: [3. A first screen](03-first-screen.md)
