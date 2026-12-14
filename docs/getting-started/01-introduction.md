# 1. Introduction

[Getting started](README.md) · Next: [2. Installation](02-installation.md)

## What Native Web UI is

Native Web UI is an Unreal Engine plugin for building game interfaces the way web pages are built:

- **Markup** (`.rml`, like HTML) describes what is on the screen: panels, text, buttons, fields, lists.
- **Stylesheets** (`.rcss`, like CSS) describe how it looks: layout with flexbox, colours, fonts, gradients, shadows, blur,
  transitions and animations.
- **Scripts** (`.js`), optional, add behaviour. They are usually built from **React components** in TypeScript (`.tsx`), which
  the plugin renders with [Preact](https://preactjs.com), a small library with React's API.

The screen is an ordinary UMG widget, **Native Web UI**. You place it in a Widget Blueprint, add it to the viewport, give it
focus, or put it on a Widget Component in the level, as with any other widget. The game talks to it through named **values** that
it sets, and hears from it through **clicks** and **events**.

## There is no browser

The plugin does not embed a browser, a WebView or the Chromium Embedded Framework, and never will. Instead:

| Job | Done by |
|---|---|
| Reading markup and stylesheets, layout, text, events, data binding | [RmlUi](https://github.com/mikke89/RmlUi), a C++ library made for game interfaces, compiled into the plugin from source |
| Running scripts and components | [QuickJS-ng](https://github.com/quickjs-ng/quickjs), a small JavaScript engine, also compiled from source |
| Drawing gradients, shadows, blur, filters, masks and anti-aliased curves | The plugin's own shaders, on the GPU |
| Showing the result | Slate, Unreal's UI framework, which draws each document as a texture |

This has consequences you will meet:

- **Start-up is fast and memory is small.** A document of markup starts in 1 to 3 ms. One with React components needs about 6 to
  7 ms and 1 MB for its JavaScript engine. There is no browser process.
- **It works where browsers cannot.** QuickJS needs no JIT compiler, which consoles and iOS forbid.
- **Markup and stylesheets are close to HTML and CSS, not the same.** There is no CSS grid, no `calc()`, no `::before`, and
  gradients are written as `decorator: linear-gradient(...)`. The [style guide](../styles.md) lists what works.
- **Scripts run in an interpreter**, so heavy JavaScript costs more than in a browser. Animations belong in stylesheets.
- **There is no `window`, `document`, `fetch` or `localStorage`.** npm packages that need a browser do not work.

## What it suits

Screens that are mostly layout, text and data:

- HUDs: health, ammo, objectives, compasses, notifications, subtitles.
- Menus: title screens, pause menus, settings, save and load.
- Inventories, shops, crafting, skill trees, quest logs, maps with markers.
- Dialogue, scoreboards, results, loading screens.
- Screens in the level: terminals, signs, name plates, in-world displays.
- Editor tools and Editor Utility Widgets.

It also suits teams: people who know HTML and CSS can build screens without learning UMG, and text files are easy to review,
compare and merge in version control.

## What it does not suit (yet)

- **Right-to-left languages**, such as Arabic and Hebrew, and line breaks inside Thai sentences. RmlUi's font engine has no text
  shaping.
- **Layouts that need CSS grid**; use flexbox.
- **Very heavy per-frame logic in scripts.** Keep it in the game and send the results.
- **Platforms other than Windows** are expected to work but are untested. See [Compatibility](../compatibility.md#platforms).

The plugin is beta, version 0.2. Until 1.0, a release may change the API, and the release notes say how to update.
[Compatibility](../compatibility.md) lists what 1.0 will keep stable.

## Words these chapters use

| Word | Means |
|---|---|
| **Document** | One markup file with the stylesheets and scripts it links. A widget shows one document at a time |
| **Element** | One node of the document, such as a `div` or a `button` |
| **Widget** | The **Native Web UI** UMG widget (`UNativeWebUIWidget`), or the Slate widget inside it (`SNativeWebUI`) |
| **Value** | A named piece of game data that the game sets on a widget, such as `health`, kept as JSON |
| **Data binding** | Markup that shows values: `{{health}}` and attributes such as `data-if` and `data-class-low` |
| **Event** | A named message: from a script to the game (**On UI Event**), or from the game to a script (**Send UI Event**) |
| **Component** | A React function component in a `.tsx` file, built into a `.js` script ahead of time |
| **Input asset** | A **Native Web UI Input** data asset that names the Enhanced Input actions menus use |
| **dp** | A size unit that follows Unreal's DPI scaling. Use it for almost everything |
| **Recording** | Capturing what the document draws, so the render thread can draw it into the widget's texture |

[Getting started](README.md) · Next: [2. Installation](02-installation.md)
