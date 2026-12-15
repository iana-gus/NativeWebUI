# 5. Project structure

Previous: [4. How it works](04-how-it-works.md) · [Getting started](README.md) · Next: [6. Ways to build a screen](06-building-screens.md)

## Files, not assets

Markup, stylesheets, components, scripts, fonts, image files and SVG files are plain files in the `Content` folder. They are not
assets:

- The Content Browser lists them beside your assets, and double-clicking one opens it in your text editor.
- They are compared, reviewed and merged in version control like code.
- **Moving or renaming one does not update the paths that refer to it.** Unreal's redirectors do not apply. Settle on a layout
  early, and search the UI folder for the old name after moving anything.
- **The cooker does not find them by itself.** Packaging needs the UI folder listed; see [Packaging](#packaging).

Textures and materials named in stylesheets *are* assets, and keep their compression, mipmaps and shader compilation. Widget
Blueprints, input actions and the input asset are assets too.

## A recommended layout

One folder for each screen keeps everything that belongs together in one place, and a shared folder holds what screens have in
common:

```
Content/
  UI/
    Common/
      Theme.rcss              Colours, fonts and shared classes, linked by every screen
      Components/             Shared React components, imported by screens (.tsx only, no render call)
      Fonts/                  .ttf and .otf files, loaded with @font-face
      Icons/                  SVG and PNG files
    HUD/
      HUD.rml                 The document: links the stylesheets and the script
      HUD.rcss                Styles for this screen only
      HUD.tsx                 The screen's component, ending with render(...)
      HUD.js                  Built from HUD.tsx. Committed; never edited by hand
      WBP_HUD.uasset          The Widget Blueprint that shows HUD.rml
    PauseMenu/
      PauseMenu.rml
      PauseMenu.rcss
      PauseMenu.tsx
      PauseMenu.js
      M_MenuHighlight.uasset  A material the stylesheet names
    Textures/                 Texture assets that stylesheets name by path
  Input/
    IA_Pause.uasset           The game's own actions
    IMC_Game.uasset
    DA_UIInput.uasset         The project's Native Web UI Input asset, if it has its own keys
```

The demo follows this layout in `Content/UI`.

Why this way:

- **A screen moves or is deleted as one folder.**
- **Each `.tsx` file under `Content` is built into its own script** beside it, which includes Preact and everything the file
  imports. Shared components are imported by the screens that use them, so each screen's built script contains what it needs.
  A shared `.tsx` that only exports components is built too, into a `.js` that nothing loads, which is harmless. Helpers without
  JSX can be `.ts` files, which are only built into the screens that import them.
- **A theme stylesheet** keeps colours and fonts in one place. Link it after `Base.rcss` and before each screen's own stylesheet.
- **Textures and materials in their own folders** make it easy to list them for cooking.

## Paths

| Path | Means |
|---|---|
| `/Game/UI/HUD/HUD.rml` | `Content/UI/HUD/HUD.rml` in the project |
| `/MyPlugin/HUD.rml` | `HUD.rml` in the `Content` folder of the project plugin `MyPlugin` |
| `/NativeWebUI/Base.rcss` | The default styles that come with this plugin |
| `/Engine/Slate/Fonts/Roboto-Light.ttf` | A file in the engine's content |
| `UI/HUD.rml` | In a widget's **Document Path**: also `Content/UI/HUD.rml` |
| `HUD.rcss`, `../Common/Theme.rcss` | Inside a document or stylesheet: relative to that file's folder |
| `/Game/UI/Textures/T_Frame` | In a stylesheet, a path without an extension is a texture or material asset |

Inside a document, `<link href="HUD.rcss"/>` in `/Game/UI/HUD/HUD.rml` reads `/Game/UI/HUD/HUD.rcss`. Image files in a
stylesheet are relative to the stylesheet, while SVG files are relative to the document; when in doubt, write the full path
from `/Game/`.

Screens can live in a plugin of your own, too: put them in its `Content` folder and refer to them as `/PluginName/...`. This
suits UI shared between projects.

## What to commit

| Commit | Do not commit |
|---|---|
| `.rml`, `.rcss`, `.tsx`, `.js`, `.svg`, fonts and images | `node_modules` |
| The built `.js` beside each component: the game runs it, and builds without Node.js use it | |
| `package.json`, `package-lock.json` and `tsconfig.json` in the project folder, which the React setup made | |

Built `.js` files change whenever their component does. Review the `.tsx`, and accept the `.js` as it is built. If two people
change the same component, resolve the conflict in the `.tsx` and save it again to rebuild the `.js`.

To keep the built files in step, compile the project before committing: compiling builds every component. A build server that has
Node.js can run `node Plugins/NativeWebUI/React/Build.mjs .` and check that no `.js` differs from what is committed.

The build checks the types of every component together, and builds nothing while any of them has a type error; the scripts built
last time stay in use. So a mistake in one screen stops the others from updating too, until it is fixed. The Output Log shows the
error as a warning.

## Packaging

The cooker only packages what assets refer to, and nothing refers to plain files:

1. In **Project Settings > Packaging**, add your UI folder, such as `UI`, to **Additional Non-Asset Directories to Package**. The
   path is relative to `Content`.
2. If stylesheets or markup name **textures or materials** by path, add their folder to **Additional Asset Directories to Cook**.
3. **Compile the project before packaging**, which builds every component's `.js`.

The plugin's own `Base.rcss`, its fonts and the input asset chosen in Project Settings are packaged automatically.

The added folder is packaged whole, including `.tsx` sources. To leave them out, exclude them in the packaging settings.

[Chapter 12](12-debugging-and-shipping.md#packaging) has more on shipping, including translation.

## C++ modules

If your game creates or talks to widgets from C++, add these to your module's `.Build.cs`:

| Module | When |
|---|---|
| `NativeWebUI` | Always |
| `Json` | When you set or read values, which are JSON |
| `UMG`, `Slate`, `SlateCore` | When you create widgets in code |
| `EnhancedInput`, `InputCore` | When you bind input actions or use the input asset in code |
| `NativeWebUICommonUI` | When your CommonUI action router derives from the plugin's or makes its analog cursor |

The public headers are in `Plugins/NativeWebUI/Source/NativeWebUI/Public`:

| Header | Class |
|---|---|
| `NativeWebUIWidget.h` | `UNativeWebUIWidget`, the UMG widget |
| `SNativeWebUI.h` | `SNativeWebUI`, the Slate widget, for Slate code and editor tools |
| `NativeWebUIData.h` | `FNativeWebUIData`, values kept apart from a widget |
| `NativeWebUIInputConfig.h` | `UNativeWebUIInputConfig`, the input asset |
| `NativeWebUISettings.h` | `UNativeWebUISettings`, the project settings |
| `NativeWebUIFonts.h` | `NativeWebUI::LoadFont`, which loads a font for every document |

RmlUi and QuickJS types never appear in these headers, so your code does not depend on them.

## The plugin's own layout

You only need this to read or change the plugin:

| Folder | Holds |
|---|---|
| `Plugins/NativeWebUI/Source/NativeWebUI` | The runtime: the widgets, values, renderer, scripts, input, inspector and benchmark |
| `Plugins/NativeWebUI/Source/NativeWebUIRendering` | The render-thread drawing. Its shaders are in `Plugins/NativeWebUI/Shaders`. It is a separate module because shaders must load before the engine starts |
| `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: the **Web UI** file types, live reload, **Create Widget Blueprint**, building components, and cooking the input asset |
| `Plugins/NativeWebUI/Source/ThirdParty/RmlUiLibrary` | RmlUi with its SVG plugin, LunaSVG and PlutoVG, unchanged but for PlutoVG's file names |
| `Plugins/NativeWebUI/Source/ThirdParty/QuickJSLibrary` | QuickJS-ng, unchanged but for file names |
| `Plugins/NativeWebUI/React` | The `native-web-ui` package that components import, its types (`native.d.ts`), and the build script `Build.mjs` |
| `Plugins/NativeWebUI/Content` | `Base.rcss`, the default input asset and its actions, and test and benchmark files |
| `Plugins/NativeWebUICommonUI` | The separate plugin for games that use CommonUI |

The [architecture notes](../architecture.md) describe each part and the decisions behind it.

Previous: [4. How it works](04-how-it-works.md) · [Getting started](README.md) · Next: [6. Ways to build a screen](06-building-screens.md)
