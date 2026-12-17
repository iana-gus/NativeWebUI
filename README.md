# Native Web UI

Build Unreal Engine interfaces with web-style markup and stylesheets. Unreal draws them directly: there is no embedded
browser. User interfaces can also be written as React components in TypeScript, which the plugin renders with
[Preact](https://preactjs.com), a smaller library with the same API.

**Status:** beta, version 0.2. Unreal Engine 5.8 on Windows. Other platforms are expected to work but are untested. Until 1.0,
any release may change the API; [compatibility](docs/compatibility.md) says what 1.0 will keep stable.

![The demo's HUD, drawn by a React component over the game](docs/images/hud.jpg)

- **No browser.** [RmlUi](https://github.com/mikke89/RmlUi) lays out the markup and
  [QuickJS-ng](https://github.com/quickjs-ng/quickjs) runs the scripts, both compiled into the plugin. A screen of markup starts in 1 to 3 ms, and needs no JIT, which consoles and
  iOS forbid.
- **HTML and CSS skills carry over**: flexbox, gradients, shadows, rounded corners, blur, filters, masks, transforms, transitions,
  animations and SVG.
- **Gameplay data without code**: the game sets named values from Blueprint or C++, and markup shows them.
- **React components** in TypeScript, with types checked as you save.
- **Menus for every device**: mouse, keyboard, gamepad and touch, with keys from Enhanced Input, so players' key remapping applies.
- **Part of Unreal**: an ordinary UMG widget, Unreal materials and textures in stylesheets, Unreal's translation tools, screens in
  the world, and CommonUI.
- **Editor tools**: Content Browser files, one-click Widget Blueprints, live reload, and an element inspector.
- **Cheap when idle**: a screen that does not change costs about 0.02 ms per frame.

## Contents

1. [Features](#features)
2. [Try the demo](#try-the-demo)
3. [Use it in a project](#use-it-in-a-project)
4. [Documentation](#documentation)
5. [What differs from a browser](#what-differs-from-a-browser)
6. [Make a release](#make-a-release), [Contributing](#contributing), [Licence](#licence)

## Features

The screenshots below are drawn by the plugin. The HUD and pause menu are the demo's; the others are screens made for this page,
in `Plugins/NativeWebUI/Content/Showcase`, which a test draws.

### Styles that game interfaces need

![A gallery of gradients, shadows, rounded corners, filters, masks, text effects, transforms and SVG icons beside a frosted glass panel](docs/images/styles.jpg)

Stylesheets (`.rcss`) work like CSS for layout, colour and text:

- **Layout:** flexbox, absolute positions, `gap`, `@media` rules for the widget's size, scrolling with styled scrollbars.
- **Colour and depth:** linear, radial, conic and repeating gradients; box shadows and glows; rounded corners and borders;
  translucency.
- **Effects:** `filter` (blur, brightness, contrast, drop shadow, grayscale, hue, invert, saturate, sepia), `mask-image`, and
  `backdrop-filter: blur()`, which blurs the game behind a panel with Slate's own blur.
- **Text:** your own TrueType and OpenType fonts, outlines, glows and shadows, letter spacing, ellipsis.
- **Movement:** transitions, `@keyframes` animations, 2D and 3D transforms.
- **Images:** image files, Unreal textures with their compression and mipmaps, nine-slice frames, sprite sheets, and SVG images
  that stay sharp at every size.
- **Unreal materials:** `decorator: material(/Game/UI/M_Shimmer animated)` fills an element with a User Interface material, with
  parameters set from markup, scripts or Blueprint. The demo's pause menu draws a sweeping light behind the selected button this
  way.
- **Sizes in `dp`**, which follow Unreal's DPI scaling, so a screen looks the same at 1080p and 4K.

Gradients, shadows, blur, filters and smooth curved edges are drawn on the GPU by the plugin's own shaders. The
[style guide](docs/styles.md) lists every property, with examples.

### Gameplay data, with no script

![An inventory: character stats with bars, a grid of items coloured by rarity, and the selected item's details, all from values the game set](docs/images/data-binding.jpg)

The game sets named values with one Blueprint node, **Set UI Value**, which takes any variable: numbers, text, enumerations,
structures, arrays and maps. Markup shows them, and updates when they change:

```html
<div class="stat" data-class-low="health < 25">
	Health {{health | round}}
	<div class="bar"><div class="fill" data-style-width="health + '%'"/></div>
</div>

<div data-for="item, i : items" class="slot" data-class-selected="i == selected" data-class-broken="item.durability == 0">
	{{item.name}} ×{{item.count}}
</div>

<input type="range" min="0" max="100" data-value="volume"/>
```

| Markup | Does |
|---|---|
| `{{health}}`, `{{price \| format(2)}}`, `{{alive ? 'Alive' : 'Down'}}` | Shows values and expressions |
| `data-if`, `data-visible` | Shows an element while an expression is true |
| `data-class-low`, `data-style-width`, `data-attr-src` | Sets a class, a style or an attribute |
| `data-for="item : items"` | Repeats an element for each item of a list |
| `data-value`, `data-checked` | Lets the player change a value, which the game reads with **Get UI Value** |
| `data-event-click="tab = 2"` | Changes values when something happens |

Back to the game: clicks on elements with an id arrive in **On Element Clicked**, and scripts send named events with values to
**On UI Event**. Blueprint and C++ can also change elements by id, and send events to the document. This runs in C++ inside RmlUi:
a HUD of 50 rows whose values all change every frame costs about 0.34 ms. See [Showing game data](docs/guide.md#showing-game-data).

### React components in TypeScript

![The demo's pause menu, a React component, which the keyboard, gamepad, mouse and touch can use](docs/images/pause-menu.png)

Screens with state of their own, such as menus with pages, inventories that sort, and dialogs, can be written as React components:

```tsx
import { render, sendEvent, useValue } from "native-web-ui";
import { useState } from "react";

function PauseMenu() {
	const volume = useValue("volume", 100);          // Set by the game with Set UI Value.
	const [page, setPage] = useState("main");
	return page === "main"
		? <div onCancel={() => sendEvent("resume")}>
			<button autoFocus onClick={() => sendEvent("resume")}>{NSLOCTEXT("Menu", "Resume", "Resume")}</button>
			<button onClick={() => setPage("settings")}>{NSLOCTEXT("Menu", "Settings", "Settings")}</button>
		</div>
		: <div onCancel={() => setPage("main")}>
			<input type="range" min={0} max={100} value={volume} autoFocus
				onChange={event => sendEvent("volume", Number(event.target.value))} />
		</div>;
}

render(<PauseMenu />, "app");
```

- React's API: state, effects, context, memo, reducers, refs and custom hooks, rendered by Preact, which starts in half the time
  of React and uses 1 MB of script memory.
- `useValue` reads the game's values and renders again only the components that read a changed one; `sendEvent` reports to
  the game.
- Saving a component checks its types and builds it, in the editor. Mistakes appear in the Output Log, and the last working version
  stays in use.
- npm packages that do not need a browser work. Games run the built scripts, without Node.js.
- Plain JavaScript works too, with a small API for elements, values, events and timers.

Each document's scripts have their own engine, with a time limit, so an endless loop costs one long frame, and a memory limit.
See [React components](docs/guide.md#react-components).

### Menus for mouse, keyboard, gamepad and touch

![A settings screen with tabs, sliders, a toggle, choice buttons, a drop-down list, a text field and a progress bar](docs/images/forms.jpg)

- **Form controls:** buttons, sliders, checkboxes, radio buttons, drop-down lists, one-line and multi-line text fields, progress
  bars, tabs and forms. All can be styled.
- **Gamepad and keyboard:** the arrow keys, D-pad and left stick move between controls; the accept button clicks; the back button
  sends `cancel`. `autofocus` chooses where a menu starts and `:focus-visible` styles the selection.
- **Enhanced Input decides the keys.** A data asset names the input actions for accept, back and the four directions, so players'
  key remapping applies to menus. Other actions, such as the shoulder buttons, can send named events to the document, even while
  the menu blocks the game's input.
- **Text input:** the system clipboard, undo, input methods for Chinese, Japanese and Korean, and the platform's on-screen keyboard
  on consoles and phones.
- **Touch:** taps click, drags scroll with a flick.
- **CommonUI:** the optional **Native Web UI for CommonUI** plugin lets the gamepad's accept button reach the selected element.

See [Input](docs/input.md).

### Every language

![The same menu text in English, Japanese, Chinese, Korean, Russian, Greek, Thai and Polish](docs/images/languages.jpg)

Text is written as `NSLOCTEXT("Menu", "Resume", "Resume game")`, in markup and in components. Unreal's Localization Dashboard
gathers it from the files, with no extra tools, and the screen follows the game's language while it runs: markup with translated
text reloads, and components render again keeping their state. Characters a font lacks, such as Chinese, Japanese, Korean and
Thai, come from Unreal's fallback fonts. See [Translation](docs/guide.md#translation).

### Part of Unreal

- **An ordinary UMG widget.** Put **Native Web UI** in any Widget Blueprint, beside other widgets, or use `SNativeWebUI` in
  Slate code and editor tools.
- **Screens in the world:** put the Widget Blueprint on a Widget Component, and point at it with a Widget Interaction Component.
- **Assets in stylesheets:** textures, User Interface materials with live parameters, and fonts.
- **C++ API** for values as JSON, element changes, events, element positions, and values kept apart from widgets.
- **Packaged games** read files from `.pak` and IoStore containers; the plugin is tested in packaged games.

### Editor tools

![The inspector beside the inventory: the selected item is highlighted in the game, with its element tree, box, attributes and styles](docs/images/inspector.jpg)

- **Content Browser:** markup, stylesheets, components and scripts are listed beside your assets, and **Web UI** in the
  right-click menu creates them. Double-click to open one in your text editor.
- **Create Widget Blueprint** turns a markup file into a Widget Blueprint in one click.
- **Live reload:** saving a file updates every screen that uses it, in the designer and while playing. Values the game set are
  kept.
- **The inspector**, in the editor and in Development games, shows every widget's element tree, each element's box and attributes,
  every style with the file, line and selector it comes from, the widget's values and its log. Pick an element by pointing at the
  game, even in a HUD that ignores the mouse, and edit styles and values live.

### Performance

A document is only drawn again when something in it changes; otherwise Slate shows the texture from before. From the built-in
benchmark in a packaged game on a desktop PC, in milliseconds of the game thread per frame:

| Screen | Per frame | Start |
|---|---|---|
| A HUD of about 750 elements that does not change | 0.022 | 5.1 |
| A list of 1,000 rows, not changing | 0.061 | 19.6 |
| 50 rows in markup, all values changing every frame | 0.34 | 1.3 |
| The same 50 rows as React components, 2 values changing every frame | 0.39 | 5.8 |
| The same as components, all values changing every frame | 2.3 | 6.8 |

`NativeWebUI.Benchmark` runs the benchmark on your own computer, and every step appears in Unreal Insights. See
[Performance](docs/performance.md).

## Try the demo

1. Open `NativeWebUI.uproject` with Unreal Engine 5.8 and let it compile the modules.
2. Press Play to see an example HUD. Its React component, `Content/UI/HUD/HUD.tsx`, lists the values a game can set; those
   not set show sample data. `HUD.rcss` holds its styles.
   The compass guides you to an amber beacon and shows its distance. Walk up to it and it moves on.
   `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` sends the compass its values each frame.
3. Press P, or the gamepad's menu button, for the pause menu in `Content/UI/PauseMenu`. Press it again to close the menu. The keys
   are Enhanced Input mappings in `Content/Input/IMC_Game`. Escape works too, but in Play in Editor it stops the game, so press
   Shift+Escape there.
4. Open **Tools > Instrumentation > Debug > Native Web UI Inspector** to look inside both screens, and edit
   `Content/UI/HUD/HUD.rcss` while the game runs to see live reload.

## Use it in a project

1. Unpack the release zip into your project's `Plugins` folder and open the project. To use the latest source instead, copy
   `Plugins/NativeWebUI` there.
2. Turn on **Native Web UI** in **Edit > Plugins** and restart the editor. This also turns on **Enhanced Input**, which the
   plugin uses for menu keys.
3. In the Content Browser, right-click in a folder and choose **Web UI > UI Markup**. Write something like the example below.
4. Right-click the file and choose **Create Widget Blueprint**.
5. Show it like any other widget, with **Create Widget** and **Add to Viewport**, and set its values with **Set UI Value**.

```html
<rml>
<head>
	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
	<style>
		#panel { display: flex; gap: 12dp; padding: 24dp; background-color: #141a26; color: white; }
	</style>
</head>
<body><div id="panel">Health <b>{{health}}</b></div></body>
</rml>
```

- You need Visual Studio with the C++ tools to package a game, even from a Blueprint project, and to use the source instead of
  the zip.
- React components need [Node.js](https://nodejs.org) on the machines that change them. The first time you save one, the editor
  offers to set React up.
- To include your UI in a packaged game, add its folder to **Project Settings > Packaging > Additional Non-Asset Directories to
  Package**.
- Games that use CommonUI also need **Native Web UI for CommonUI**, from its own zip. See
  [Games that use CommonUI](docs/input.md#games-that-use-commonui).

[Getting started](docs/getting-started/README.md) goes from here step by step.

## Documentation

| Page | For |
|---|---|
| [Getting started](docs/getting-started/README.md) | A twelve-chapter introduction: how the system works, how to lay out a project, the ways to build a screen and move data, and what performs best |
| [Guide](docs/guide.md) | Every feature, with the full Blueprint, C++ and React reference |
| [Styles](docs/styles.md) | The stylesheet properties that work, with examples, and the differences from CSS |
| [Input](docs/input.md) | Focus, menus, keys and gamepad buttons, Enhanced Input and CommonUI |
| [Performance](docs/performance.md) | What screens cost, the benchmark, and how to measure your own |
| [Architecture](docs/architecture.md) | How the plugin works inside, and why |
| [Compatibility](docs/compatibility.md) | What will stay stable, and how to upgrade |

## What differs from a browser

Markup and styles follow RmlUi's [RML and RCSS](https://mikke89.github.io/RmlUiDoc/), which resemble HTML and CSS but are
not the same. The [style guide](docs/styles.md) lists what works. The main differences:

- Markup must be valid XML, so close every tag.
- Use `dp` for sizes that follow Unreal's DPI scaling. `px` means physical pixels.
- Link `Base.rcss` for familiar defaults; elements have no built-in styles.
- Gradients and images are decorators: `decorator: linear-gradient(to right, #f00, #00f)`.
- A `body` that fills the screen blocks game clicks unless it has `pointer-events: none`.
- Scripts have no `window`, `document`, `fetch` or `localStorage`, and run in an interpreter, so animations belong in stylesheets.

Not supported yet: CSS grid, `calc()`, right-to-left languages such as Arabic and Hebrew, and line breaks inside Thai sentences.

## Make a release

Run `Build\Release.bat D:\UnrealEngine\UE_5.8`, with your own engine folder. It builds the plugin for the editor and Win64 games,
as Fab does, and writes three zips to `Saved/Release`: the plugin and Native Web UI for CommonUI to download from GitHub, and the
plugin's source to send to Fab.

## Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) explains how to build, test and send a change. [Compatibility](docs/compatibility.md)
describes what each release keeps working.

## Licence

MIT, see [LICENSE](LICENSE). The plugin includes [RmlUi](https://github.com/mikke89/RmlUi),
[QuickJS-ng](https://github.com/quickjs-ng/quickjs), [LunaSVG](https://github.com/sammycage/lunasvg) and
[PlutoVG](https://github.com/sammycage/plutovg) (all MIT). PlutoVG contains parts of the FreeType rasterizer, under the FreeType
License, and stb libraries, in the public domain or under MIT; their licences are in
`Plugins/NativeWebUI/Source/ThirdParty/RmlUiLibrary`.
Portions of this software are copyright © 2000-2014 The FreeType Project (www.freetype.org). All rights reserved.
It links the FreeType library and the Enhanced Input plugin that ship with Unreal Engine.
Native Web UI for CommonUI links the CommonUI plugin, which also ships with Unreal Engine.
Built scripts contain [Preact](https://github.com/preactjs/preact) (MIT). The build tools, esbuild (MIT) and TypeScript
(Apache 2.0), are not shipped, nor is fontTools (MIT), which makes a font for the tests.
