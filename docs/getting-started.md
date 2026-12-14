# Getting started

This page is for someone new to Native Web UI. It goes from installing the plugin to a first screen, explains how the system works
and how a project is laid out, compares the ways of building a screen and moving data between it and the game, and ends with what
performs best and the practices that keep a project healthy.

It explains and recommends; the other pages are the reference:

- The [guide](guide.md) covers every feature in detail.
- The [style guide](styles.md) lists the stylesheet properties that work.
- [Input](input.md) covers the mouse, keyboard, gamepad and menus.
- [Performance](performance.md) has the benchmark and how to measure your own screens.
- The [architecture notes](architecture.md) explain the design decisions inside the plugin.

1. [What it is](#what-it-is)
2. [Installing](#installing)
3. [A first screen](#a-first-screen)
4. [How it works](#how-it-works)
5. [Laying out a project](#laying-out-a-project)
6. [Ways to build a screen](#ways-to-build-a-screen)
7. [Moving data between the game and the screen](#moving-data-between-the-game-and-the-screen)
8. [HUDs, menus and screens in the world](#huds-menus-and-screens-in-the-world)
9. [Styling well](#styling-well)
10. [Performance](#performance)
11. [Best practices](#best-practices)
12. [Day-to-day work](#day-to-day-work)
13. [Where to go next](#where-to-go-next)

## What it is

Native Web UI lets you build Unreal Engine interfaces the way web pages are built:

- **Markup** (`.rml`, like HTML) describes what is on the screen.
- **Stylesheets** (`.rcss`, like CSS) describe how it looks: layout with flexbox, colours, fonts, gradients, shadows, transitions
  and animations.
- **Scripts** (`.js`), optional, add behaviour. They are usually built from **React components** in TypeScript (`.tsx`), which
  the plugin renders with Preact, a small library with React's API.

There is no browser inside. [RmlUi](https://github.com/mikke89/RmlUi) lays out and draws the markup, and
[QuickJS-ng](https://github.com/quickjs-ng/quickjs) runs the scripts. The plugin draws the result on the GPU into a texture that
Unreal's Slate shows like any image. A screen is an ordinary UMG widget, so it can be added to the viewport, placed beside other
widgets, put on a Widget Component in the level, and given focus.

It suits screens that are mostly layout, text and data: HUDs, menus, settings, inventories, shops, dialogue, scoreboards, and
screens in the level such as terminals. People who know HTML and CSS can work on them without learning UMG, and text files are
easy to review, compare and merge in version control.

Know the limits before you start:

- The plugin is beta, version 0.2. Until 1.0, a release may change the API; [compatibility](compatibility.md) says what 1.0 will
  keep stable.
- It is tested with Unreal Engine 5.8 on Windows. Other platforms are expected to work but are untested.
- Markup and stylesheets resemble HTML and CSS but are not the same. There is no CSS grid, `calc()`, `::before` or `::after`, and no
  right-to-left text yet. The [style guide](styles.md#if-you-know-css) lists the differences.
- Scripts are JavaScript without a JIT, so heavy scripts cost more than in a browser.

## Installing

### What you need

| Need | For |
|---|---|
| Unreal Engine 5.8 | Everything |
| Visual Studio with the C++ tools | Packaging a game, even a Blueprint-only one, and building the plugin from source |
| [Node.js](https://nodejs.org) | Only for writing React components. Games run the built scripts without it |
| A text editor, such as Visual Studio Code | Writing markup, stylesheets and components. Use an XML or HTML mode for markup |

### Steps

1. Unpack the release zip into your project's `Plugins` folder. To use the latest source instead, copy `Plugins/NativeWebUI` from
   the repository there. The plugin must be in the project's `Plugins` folder, not the engine's.
2. Open the project, turn on **Native Web UI** in **Edit > Plugins**, and restart the editor. This also turns on **Enhanced
   Input**, which decides the keys that menus use.
3. If your game uses **CommonUI**, also install **Native Web UI for CommonUI** from its own zip, or the gamepad's accept button
   will not reach documents. See [Games that use CommonUI](input.md#games-that-use-commonui).

To check the installation, right-click in a Content Browser folder: the menu has a **Web UI** section.

### Trying the demo

The plugin's repository is also a small game. Open `NativeWebUI.uproject` and press Play:

- The HUD, `Content/UI/HUD`, is a React component that shows health, stamina, ammo, items, an objective and a compass. The game
  sends the compass its values each frame.
- P, or the gamepad's menu button, opens the pause menu in `Content/UI/PauseMenu`. It works with the mouse, keyboard, gamepad and
  touch, has a settings page, and shows an Unreal material behind the selected button.

Both are good examples to copy from. `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` shows how the game opens the menu and sends
the HUD its values.

## A first screen

This builds a health display with a button, using markup only.

1. In the Content Browser, make a folder `UI/Status`, right-click in it and choose **Web UI > UI Markup**. Name it `Status`.
2. Double-click it to open it in your text editor, and write:

   ```html
   <rml>
   <head>
   	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
   	<style>
   		body { pointer-events: none; }
   		#panel { position: absolute; left: 32dp; bottom: 32dp; width: 260dp; padding: 16dp; border-radius: 8dp;
   			background-color: #141a26e0; color: #e8e8e8; }
   		.bar { height: 8dp; margin: 8dp 0; background-color: #2a3244; }
   		.fill { height: 100%; background-color: #4caf50; transition: width 0.2s cubic-out; }
   		#panel.low .fill { background-color: #e53935; }
   		button { pointer-events: auto; padding: 6dp 12dp; background-color: #2f6fed; }
   	</style>
   </head>
   <body>
   	<div id="panel" data-class-low="health < 25">
   		Health {{health | round}}
   		<div class="bar"><div class="fill" data-style-width="health + '%'"/></div>
   		<button id="heal">Heal</button>
   	</div>
   </body>
   </rml>
   ```

3. Right-click `Status` and choose **Create Widget Blueprint**. This makes `WBP_Status`, with a Native Web UI widget named `WebUI`
   that shows the file.
4. In `WBP_Status`'s graph, on **Event On Initialized**, call **Set UI Value** on `WebUI` with the name `health` and a float, such
   as 80. Setting it here, before the document loads, avoids a warning about the bar's width.
5. Select `WebUI`, and under **Events** add **On Element Clicked**. When the element id is `heal`, raise your health variable and
   call **Set UI Value** again.
6. Show the widget with **Create Widget** and **Add to Viewport**, for example in the player controller's **Begin Play**. For the
   button to be clickable, also call **Set Show Mouse Cursor** with true and **Set Input Mode Game and UI** there. Press Play.

Leave the game running and change the colour in `Status.rml`: saving shows the change at once, and keeps the values the game set.

To see the elements and where each style comes from, open **Tools > Instrumentation > Debug > Native Web UI Inspector**.

## How it works

### The pieces

```mermaid
flowchart LR
    Game([Game code: Blueprint or C++]) -->|Set UI Value| Values[(Values)]
    Values --> Document
    subgraph Widget[Native Web UI widget]
        Document[Document: markup and styles, laid out by RmlUi]
        Scripts[Scripts and components, run by QuickJS]
        Document <--> Scripts
    end
    Document -->|On Element Clicked| Game
    Scripts -->|sendEvent, then On UI Event| Game
    Widget -->|texture| Slate[Slate and the screen]
```

- **The widget** (`UNativeWebUIWidget` in UMG, `SNativeWebUI` in Slate) shows one document. Each widget is independent: its own
  document, its own values, and its own JavaScript engine if the document has scripts.
- **The document** is the markup with its stylesheets. RmlUi keeps it as a tree of elements, applies the styles, and lays it out.
- **Values** are named data that the game sets: numbers, text, true or false, structures, arrays and maps, kept as JSON. Markup
  shows them with `{{name}}` and `data-*` attributes; scripts and components read them.
- **Scripts** run in QuickJS, one engine for each document that has scripts. React components are built into such scripts ahead
  of time by Node.js tools; the game only runs the built `.js` files.
- **Events** go back to the game: a click on an element with an id calls **On Element Clicked**, and a script's `sendEvent` calls
  **On UI Event**.

### One frame

Everything except the final GPU work happens on the game thread, during Slate's tick and paint:

1. **Input.** Slate sends the mouse, keys and gamepad to the widget, which passes them to the document. Event handlers in scripts
   run at once.
2. **Tick.** Events that scripts sent since the last tick are delivered to **On UI Event**. Values the game set are applied to the
   document, and scripts hear about them. Scripts' timers run. RmlUi updates styles and, if anything changed, lays out the whole
   document again.
3. **Paint.** If anything may have changed the picture, the widget records what the document draws. If the recording is the same
   as last time, nothing is drawn. If nothing changed at all, this step is skipped and Slate shows the texture from before.
4. **Render thread.** A recording that changed is drawn on the GPU into the widget's texture, with the gradients, shadows,
   blurs and filters that need shaders.
5. **Slate** draws the texture with the rest of the UI.

So a screen that does not change costs almost nothing, and a screen that changes pays for styles, layout, scripts and
recording on the game thread in the frame where it changes.

### What happens when

| Action | Takes effect |
|---|---|
| **Set UI Value** | Stored at once; shown on the widget's next tick |
| The player clicks an element with an id | **On Element Clicked** is called during the click |
| A script calls `sendEvent` | **On UI Event** is called on the widget's next tick, when no script is running |
| A field with `data-value` changes | The value is stored at once; **Get UI Value** reads it |
| **Send UI Event** | Scripts receive it before the function returns |
| **Set Element Text**, **Class** or **Style** | The element changes at once |

[The full data flow](input.md#the-full-data-flow) traces every step.

## Laying out a project

### Your files

Markup, stylesheets, components, scripts, fonts and image files are plain files in the `Content` folder, not assets. The Content
Browser lists them beside your assets, and double-clicking one opens it in your text editor. One folder for each screen keeps
everything that belongs together in one place:

```
Content/
  UI/
    Common/
      Theme.rcss            Colours, fonts and shared classes, linked by every screen
      Fonts/                .ttf and .otf files, loaded with @font-face
      Icons/                SVG and PNG files
    HUD/
      HUD.rml               The document: links the stylesheets and scripts
      HUD.rcss              Styles for this screen only
      HUD.tsx               A React component, if the screen uses one
      HUD.js                Built from HUD.tsx. Commit it, never edit it
      WBP_HUD.uasset        The Widget Blueprint that shows HUD.rml
    PauseMenu/
      ...
    Textures/               Texture assets named by path in stylesheets
```

- **Paths inside a document are relative to its folder**: `<link href="HUD.rcss"/>` in `/Game/UI/HUD/HUD.rml` reads
  `/Game/UI/HUD/HUD.rcss`. A path that starts with `/Game/` starts in `Content`, and `/NativeWebUI/` in the plugin's content. See
  [Paths](guide.md#paths).
- **Moving or renaming a file does not update the paths** that refer to it, since these files are not assets. Settle on a layout
  early.
- **Textures named in stylesheets** can be assets, such as `decorator: image(/Game/UI/Textures/T_Frame)`. They keep their
  compression and mipmaps, which plain image files do not.

### What to commit

| Commit | Do not commit |
|---|---|
| `.rml`, `.rcss`, `.tsx`, `.svg`, fonts, images | `node_modules` |
| The built `.js` beside each component: the game runs it, without Node.js | |
| `package.json`, `package-lock.json` and `tsconfig.json`, which the React setup adds to the project folder | |

### Packaging

The cooker does not find plain files by itself:

1. In **Project Settings > Packaging**, add your UI folder, such as `UI`, to **Additional Non-Asset Directories to Package**.
2. If stylesheets or markup name textures or materials by path, add their folder to **Additional Asset Directories to Cook**, since
   nothing else refers to them.
3. Compile the project before packaging, which builds every component's `.js`.

The added folder is packaged whole, including `.tsx` sources. To leave them out, exclude them in the packaging settings. See
[Packaging a game](guide.md#packaging-a-game).

### The plugin's own layout

You only need this to read or change the plugin:

| Folder | Holds |
|---|---|
| `Plugins/NativeWebUI/Source/NativeWebUI` | The runtime: the widgets, values, renderer, scripts, input, inspector and benchmark. Public headers are in `Public` |
| `Plugins/NativeWebUI/Source/NativeWebUIRendering` | The render-thread drawing and its shaders, in `Plugins/NativeWebUI/Shaders` |
| `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: the **Web UI** file types, live reload, **Create Widget Blueprint**, and building components |
| `Plugins/NativeWebUI/Source/RmlUiLibrary`, `QuickJSLibrary` | Unmodified RmlUi, LunaSVG, PlutoVG and QuickJS-ng source |
| `Plugins/NativeWebUI/React` | The `native-web-ui` TypeScript package that components import, and the build script |
| `Plugins/NativeWebUI/Content` | `Base.rcss`, the default input asset and its actions, and test and benchmark files |
| `Plugins/NativeWebUICommonUI` | The separate plugin for games that use CommonUI |

The [architecture notes](architecture.md) describe each part and why it is built that way.

## Ways to build a screen

Every screen starts as markup and a stylesheet. What makes it change can be any of four things, and they combine freely.

### 1. Markup with data binding

The game sets values; the markup shows them. No script runs.

```html
<div id="ammo" data-class-low="ammo < 6">{{ammo}} / {{reserveAmmo}}</div>
<div class="bar"><div class="fill" data-style-width="health + '%'"/></div>
<div data-if="objective != ''">{{objective}}</div>
<div data-for="item : items" class="slot" data-class-empty="item.count == 0">
	<img data-attr-src="item.icon"/> {{item.name}} ×{{item.count}}
</div>
<input type="range" min="0" max="100" data-value="volume"/>
```

- **Good for:** HUDs, scoreboards, lists, settings screens, anything that mostly shows game data. Fields with `data-value` and
  `data-checked` change values as the player edits them, which the game reads with **Get UI Value**.
- **Clicks** reach the game through **On Element Clicked** with the element's id.
- **Cost:** the cheapest way to show changing data. Nothing runs between changes, and a change costs a style update and a
  layout of the document.
- **Limits:** logic is limited to expressions in the markup: arithmetic, comparisons, `? :`, and a few formatters such as
  `round` and `format`. State that only the screen knows, such as which tab is open, needs a value the game keeps, or a script.

The guide's [Showing game data](guide.md#showing-game-data) lists every attribute and expression.

### 2. Blueprint or C++ changing elements

The game changes elements by id: **Set Element Text**, **Set Element Class**, **Set Element Style**, and the material functions.

- **Good for:** one-off changes the game decides, such as showing a message or marking a button.
- **Cost:** like data binding: no script, one layout.
- **Limits:** the changes are lost when the document loads again, after a live reload or a language change. Prefer values and
  `data-class-*` for anything lasting, since values survive reloads.

### 3. Plain JavaScript

A `.js` file, loaded from the document's head, changes elements directly with `ui.getElementById`, `setText`, `setStyle` and
`addEventListener`, and reads values with `ui.getValue` and the `valuechange` event.

```js
const timer = ui.createText("");
ui.getElementById("timer").insertBefore(timer, null);
let seconds = 0;
setInterval(() => timer.setText(`${Math.floor(++seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`), 1000);
```

- **Good for:** small behaviour: a timer, a typewriter effect, a screen that reacts to a few events. No Node.js or build step.
- **Cost:** a JavaScript engine for the document, which takes longer to start than markup alone, and then only the work the
  script does.
- **Limits:** you manage elements by hand, which gets hard as a screen grows.

See [Plain JavaScript](guide.md#plain-javascript).

### 4. React components

Components in TypeScript, written with React's API and rendered by Preact. The document holds an empty element, and `render`
fills it.

```tsx
import { render, sendEvent, useValue } from "native-web-ui";
import { useState } from "react";

function Shop() {
	const items = useValue<{ name: string; price: number }[]>("items", []);
	const gold = useValue("gold", 0);
	const [selected, setSelected] = useState(0);
	return (
		<div className="shop">
			{items.map((item, index) => (
				<button key={item.name} className={index === selected ? "selected" : ""} onClick={() => setSelected(index)}>
					{item.name} ({item.price})
				</button>
			))}
			<button disabled={!items[selected] || items[selected].price > gold} onClick={() => sendEvent("buy", items[selected].name)}>
				Buy
			</button>
		</div>
	);
}

render(<Shop />, "app");
```

- **Good for:** screens with state and structure of their own: menus with pages, tabs, dialogs, inventories that sort and filter,
  forms that validate, anything that would be many `data-if`s and values otherwise. Types are checked when you save, and
  components can be shared between screens and use npm packages that do not need a browser.
- **Cost:** a JavaScript engine for the document, about 6 to 7 ms and 1 MB to start. Each component that reads a changed value
  renders again in an interpreter, which costs more than data binding; see [Performance](#performance).
- **Limits:** needs Node.js on the machines that change components, and building before packaging. Libraries that rely on
  React's internals, rather than its API, may not work. There is no `window`, `document` or `fetch`.

See [React components](guide.md#react-components).

### Combining them

- **One screen, several ways.** A document can use data binding in its markup and also load a script or a component that fills
  one element. Data binding works in the document's own markup; elements that a script or component creates show values through
  `ui.getValue` and `useValue` instead of `{{...}}`. Blueprints can set values, change elements by id and send events to the same
  document.
- **One project, several ways.** The demo's HUD and pause menu are both components. A game might use data binding for the HUD,
  which changes every frame, and components for menus, which have more state but change only when the player acts.

### Choosing

| If the screen... | Use |
|---|---|
| Shows game data, with little logic of its own | Markup with data binding |
| Shows values that change every frame, such as a timer, ammo or a speedometer | Markup with data binding, in a small widget of its own if the rest of the screen is large |
| Needs a few changes the game decides | Blueprint or C++ element functions, or better, values with `data-class-*` |
| Needs a little behaviour, and you do not want a build step | Plain JavaScript |
| Has pages, tabs, dialogs, sorting, validation, or state of its own | React components |
| Is opened often, such as a menu | Any of them, but keep it loaded rather than creating it each time |

## Moving data between the game and the screen

### Values: from the game

**Set UI Value** takes a name and any variable:

| Unreal type | Arrives as |
|---|---|
| Integer, float | A number |
| Boolean | `true` or `false` |
| String, Name, Text | Text |
| Enumeration | Its name, as text |
| Structure | An object; members lose their spaces, so `Item Name` is `itemName` |
| Array or set | A list, which `data-for` repeats over and components `map` over |
| Map | An object whose member names are the keys |

In C++, values are JSON: `Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(75));`.

Things to know:

- **Names are case-sensitive.** `health` and `Health` are two values.
- **Values belong to the widget, not the document.** They can be set before the widget is on screen, survive **Remove from
  Parent**, and survive live reloads and language changes, which reload the document.
- **Set values used in styles in On Initialized**, such as a bar's width, so they exist when the document loads.
- **Set a value only when it changes**, and round it to what the player can see. Every change costs a layout of the document. The
  demo sends the compass heading rounded to a tenth of a degree, and only when it differs from the last one sent:
  `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp`.
- **Prefer one value per thing that changes on its own.** A structure is fine for data that changes together, such as an item.
  But a component that reads one large structure renders again when any of it changes.
- In C++, `FNativeWebUIData` keeps values apart from any widget, for values that must exist before an `SNativeWebUI` is
  created. Give it to one widget at a time.

### Events: to the game

There are three ways for the screen to tell the game something:

| Way | Use for | The game reads it with |
|---|---|---|
| A click on an element with an `id` | Buttons in markup | **On Element Clicked**, with the id, or the id of the nearest ancestor that has one |
| `sendEvent(name, value)` from a script or component | Anything with a meaning beyond a click: `buy`, `resume`, `equip` | **On UI Event** with the name; **Get UI Value** with the same name reads the value |
| A field with `data-value` or `data-checked` | Settings and forms | **Get UI Value**, at any time |

- **Name events by what happened**, such as `buy` or `resume`, and never after a value the game sets: sending an event stores its
  value under the event's name, which would overwrite that value.
- **On UI Event runs on the next tick**, when no script is running, so the handler can safely remove the widget.

A setting that both the game and the player change can use one name for both. The game sets `volume`, the slider shows it, and
moving it sends `sendEvent("volume", value)`, which stores the new value and tells the game. The demo's pause menu works this way.

### Events: from the game

**Send UI Event** tells the document that something happened, such as a shoulder button that should switch tabs. The event goes to
the selected element and up through its ancestors; the innermost script handler receives it, and the function returns whether one
did. React handles it with `onSomething`: `onNextTab` receives `nextTab`.

For input actions, list them in the input asset's **Events** instead: they then reach the document with no Blueprint at all, even
while a menu blocks the game's input. See [More buttons](input.md#more-buttons).

## HUDs, menus and screens in the world

### A HUD

- Add the widget to the viewport and leave the input mode as **Game Only**.
- Give `body` `pointer-events: none` so clicks reach the game, and `pointer-events: auto` to anything clickable.
- Keep it loaded for the whole game, and change it with values.

### A menu

1. Open it from an input action, for example Escape and the gamepad's menu button, in one of your game's mapping contexts.
2. After **Add to Viewport**, call **Set Input Mode UI Only** with the Native Web UI widget itself to focus, show the mouse
   cursor, and pause the game if it should stop.
3. Set the widget's **Navigation** to **Stop** in every direction, so the arrow keys and D-pad stay in the menu.
4. Give the first button `autofocus` (`autoFocus` in React), and style the selected element with `:focus-visible`.
5. Close it with Back: handle `cancel` (`onCancel` in React) on its first page. To close it with the key that opened it, add that
   action to the input asset's **Events**.
6. When it closes, **Remove from Parent**, **Set Input Mode Game Only**, hide the cursor and unpause.

The arrow keys, D-pad and left stick move between buttons; Enter, Space and the gamepad's accept button click; Escape and the back
button send `cancel`. These keys come from Enhanced Input, so the player's key remapping applies to menus too. [Input](input.md)
has every step for Blueprints only and for C++ only, and how to choose the keys.

### A screen in the world

Put a Widget Blueprint that holds the Native Web UI widget on a **Widget Component**, and set its **Draw Size**: the document is
laid out at that size. Add a **Widget Interaction Component** to the player to point and click. See [In the
world](guide.md#in-the-world).

## Styling well

- **Link `Base.rcss` first**, then your own stylesheets. Elements have no built-in styles in RmlUi; `Base.rcss` makes `div` a
  block, gives headings their sizes, and makes buttons and fields selectable with the keyboard and gamepad.
- **Use `dp` for sizes.** It follows Unreal's DPI scaling, so a screen looks the same at 1080p and 4K. `px` is a physical pixel.
- **Keep a theme stylesheet** with your colours, fonts and shared classes, linked from every screen, and keep each screen's own
  styles in its own file.
- **Change looks with classes**, through `data-class-*`, `className` in components, or **Set Element Class**, rather than setting
  style properties one by one. The stylesheet stays the one place that decides how things look.
- **Animate in stylesheets.** Transitions and `@keyframes` run inside RmlUi, without scripts. Use names such as `cubic-out`, not
  `ease`, and seconds.
- **Give `font-family` one name.** A list, such as `Title, sans-serif`, makes the text disappear. Load fonts with `@font-face`.
- **Gradients, images and SVG are decorators**: `decorator: linear-gradient(...)`, `decorator: image(icon.png)`,
  `decorator: svg(icon.svg)`. `decorator: material(...)` shows an Unreal material.
- **Write sizes in components as text with a unit**: `style={{ width: "10dp" }}`.

The [style guide](styles.md) lists what works, and its [If you know CSS](styles.md#if-you-know-css) table lists the differences
that catch most people out.

## Performance

### What things cost

Measured with the built-in benchmark in a packaged Development game, on a desktop PC (AMD Ryzen 9 9900X), in milliseconds of the
game thread per frame. The [performance page](performance.md) has the full results and how to run the benchmark yourself.

| Screen | Game thread per frame | Start |
|---|---|---|
| A HUD of about 750 elements that does not change | 0.02 | 5 |
| A list of 1,000 rows made with `data-for`, not changing | 0.06 | 20 |
| 50 rows in markup with data binding, 2 values changing every frame | 0.23 | 1.3 |
| The same, all 50 values changing every frame | 0.34 | 1.3 |
| The same 50 rows as React components, 2 values changing every frame | 0.39 | 6 |
| The same as components, all 50 values changing every frame | 2.3 | 7 |

The render thread adds about 0.15 ms in frames where the picture changed, and the GPU work depends on the area that blurs, shadows
and filters cover.

### From cheapest to most expensive

1. **A screen that does not change.** Almost free, whatever its size. Slate shows the finished texture again.
2. **Markup with data binding, Blueprint element functions.** No script runs. A change costs a style update and a layout of the
   whole document, and recording what it draws.
3. **Plain JavaScript.** The same as above, plus the script's own work in an interpreter. Small scripts that change a few elements
   cost little.
4. **React components.** Each component that reads a changed value renders again in an interpreter. Cheap when a few small
   components change, and the most expensive option when many do every frame.

Independent of the approach:

- **Anything that moves is drawn every frame**: animations, transitions, a value that changes every frame, a blinking text
  cursor. Recording costs about 0.1 ms of the game thread for a few hundred elements.
- **A change lays out the whole document.** Large documents pay more for each change.
- **`backdrop-filter: blur()`** blurs the game behind it on the GPU every frame, even when the document does not change.
- **An animated material** is drawn every frame; a material that is not animated costs nothing after it is drawn once.
- **SVG images** are drawn on the CPU when they appear or change size. Animate `transform: scale()`, not their size.
- **Each widget has a texture as large as itself**: about 33 MB for a full-screen widget at 4K.
- **Starting a document** costs 1 to 3 ms in markup, and about 6 to 7 ms and 1 MB with components.

### Rules of thumb

- **Show values that change every frame with markup data binding**, not components. Put them in a small widget of their own if
  the rest of the screen is large, so that only the small document is laid out each frame.
- **Set values only when they change, and round them** to what the player can see.
- **In components, read each value in the component that shows it.** An `Ammo` component that reads `ammo` renders alone; one
  component that reads every value renders everything.
- **Keep screens that are used often loaded**, such as the HUD and the pause menu, and hide or show them, rather than creating
  them each time.
- **Avoid endless animations on screens that are always visible**, and large blurs over the whole screen.
- **Measure your own screens** with Unreal Insights: the plugin's timers all start with `NativeWebUI`. See [Measuring your own
  screens](performance.md#measuring-your-own-screens).

## Best practices

### Structure

- One folder for each screen, holding its markup, stylesheet, component, built script and Widget Blueprint.
- A shared theme stylesheet for colours, fonts and common classes.
- Decide the folder layout early: moving a file does not update the paths that refer to it.
- Give an element an `id` only if the game or a script needs to find it, and make ids meaningful: `buy`, not `button3`.

### Data

- Treat values as the interface between the game and the screen. Write down each screen's values and events in one place, such
  as a comment at the top of its markup or component, so that gameplay and UI programmers agree on the names.
- Use values and `data-class-*` rather than **Set Element Text** and **Set Element Style** for anything lasting: values survive
  reloads, element changes do not.
- Never name an event after a value.
- Set values used in styles in **On Initialized**.

### Markup and styles

- Close every tag: markup is XML. Write `&lt;` and `&amp;` for `<` and `&`.
- Use `dp`, link `Base.rcss` first, and use one font family name.
- Style the keyboard and gamepad selection with `:focus-visible`, and test every menu with a gamepad.

### Scripts and components

- Never edit a `.js` file that is built from a `.tsx` beside it; building the component replaces it.
- Keep components that read often-changing values small.
- Call `NSLOCTEXT` inside components, not in constants outside them, so text changes with the language.
- Keep heavy work in the game, not in scripts: scripts run on the game thread, and one that runs longer than the script time
  limit, 1 second by default, is stopped.

### Input

- Focus the Native Web UI widget itself, not the Widget Blueprint around it.
- Set a menu's navigation to **Stop**.
- Use the input asset's actions for menu keys, so that players' key remapping applies to menus.
- Test Escape in a standalone game or with Shift+Escape: in Play in Editor, Escape stops the session.

### Translation

- Write text as `NSLOCTEXT("Namespace", "Key", "Text")`, in markup between tags and in components.
- Add the UI folder and the `rml` and `tsx` extensions to the Localization Dashboard's **Gather from Text Files**.

### Shipping

- Add the UI folder to **Additional Non-Asset Directories to Package**, and folders of textures named by path to **Additional
  Asset Directories to Cook**.
- Commit the built `.js` files, and compile before packaging.
- Test the packaged game: a screen that works in the editor but is empty when packaged is almost always a folder missing from
  the packaging settings.

## Day-to-day work

- **Live reload.** Saving markup, a stylesheet, a script or a component updates every screen that uses it, in the designer and
  while playing. Values are kept; scripts start over, so components lose their state.
- **The inspector**, under **Tools > Instrumentation > Debug > Native Web UI Inspector**, or `NativeWebUI.Inspector` in a
  Development game's console, shows the elements, their boxes, where each style comes from, the widget's values, and its log. You
  can edit styles and values in it to try changes.
- **The Output Log**, category `LogNativeWebUI`, shows files that could not be loaded, style lines that were skipped, script
  errors and `console.log`. Component build errors appear as warnings when you save.
- **A picture that does not update** until the mouse moves may be a change the plugin missed. Run `NativeWebUI.RecordEveryFrame 1`
  in the console; if that fixes it, please report it.
- [Troubleshooting](guide.md#troubleshooting) lists the common problems and where to look.

## Where to go next

- The [guide](guide.md) for every feature: elements, data binding, events, input, components, scripts, translation, fonts,
  images, packaging and the full reference.
- The [style guide](styles.md) for the stylesheet properties.
- [Input](input.md) for menus, focus, keys and CommonUI.
- [Performance](performance.md) for the benchmark and profiling.
- [Compatibility](compatibility.md) for what will stay stable.
- The demo in `Content/UI` and `Source/NativeWebUIDemo`, for working examples.
