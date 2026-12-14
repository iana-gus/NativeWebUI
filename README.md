# Native Web UI

Build Unreal Engine interfaces with web-style markup and stylesheets. Unreal draws them directly: there is no embedded
browser. User interfaces can also be written as React components in TypeScript, which the plugin renders with
[Preact](https://preactjs.com), a smaller library with the same API.

**Status:** beta, version 0.2. Unreal Engine 5.8 on Windows. Other platforms are expected to work but are untested. Until 1.0,
any release may change the API; [compatibility](docs/compatibility.md) says what 1.0 will keep stable.

![The demo's HUD, drawn by a React component over the game](docs/images/hud.jpg)

![The demo's pause menu, which the keyboard, gamepad, mouse and touch can use](docs/images/pause-menu.png)

This page gets you started. [Getting started](docs/getting-started/README.md) is a longer introduction in twelve chapters: how the
system works, how to lay out a project, the ways to build a screen and move data, and what performs best. The
[guide](docs/guide.md) covers everything the plugin can do, the [style guide](docs/styles.md) lists the stylesheet properties
that work, [input](docs/input.md) explains how menus receive the mouse, keyboard and gamepad, and
[performance](docs/performance.md) shows what screens cost.

## Try the demo

1. Open `NativeWebUI.uproject` with Unreal Engine 5.8 and let it compile the modules.
2. Press Play to see an example HUD. Its React component, `Content/UI/HUD/HUD.tsx`, lists the values a game can set; those
   not set show sample data. `HUD.rcss` holds its styles.
   The compass guides you to an amber beacon and shows its distance. Walk up to it and it moves on.
   `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` sends the compass its values each frame.
3. Press P, or the gamepad's menu button, for the pause menu in `Content/UI/PauseMenu`. Press it again to close the menu. The keys
   are Enhanced Input mappings in `Content/Input/IMC_Game`. Escape works too, but in Play in Editor it stops the game, so press
   Shift+Escape there.

## Use it in a project

1. Unpack the release zip into your project's `Plugins` folder and open the project. To use the latest source instead, copy
   `Plugins/NativeWebUI` there.
2. Turn on **Native Web UI** in **Edit > Plugins** and restart the editor. This also turns on **Enhanced Input**, which the
   plugin uses for menu keys.
3. In the Content Browser, right-click in a folder and choose **Web UI > UI Markup**. Write something like the example below.
4. Right-click the file and choose **Create Widget Blueprint**.
5. Show it like any other widget, with **Create Widget** and **Add to Viewport**.

You need Visual Studio with the C++ tools to package a game, even from a Blueprint project, and to use the source instead of the zip.

Games that use CommonUI also need the **Native Web UI for CommonUI** plugin, from its own zip, for the gamepad's accept button to
reach documents. See [Games that use CommonUI](docs/input.md#games-that-use-commonui).

You can also add a **Native Web UI** widget to an existing Widget Blueprint and pick its **Document Path**.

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

To see a widget's elements, where each style comes from, and its values and log, open **Tools > Instrumentation > Debug > Native Web UI Inspector**, or run
`NativeWebUI.Inspector` in a game's console. The [guide](docs/guide.md#inspecting-a-widget) explains it.

Double-click a markup, stylesheet, component or script file to open it in your text editor. Saved changes show at once, even while
playing in the editor. Values set by the game are kept; React components start over.

### Show gameplay data

Write a name in the markup, then set it with the **Set UI Value** Blueprint node or `SetValue` in C++ (add the `Json` module). Everything that uses
the name updates. Names are case-sensitive.

| Markup | Result |
|---|---|
| `{{health}}` | Shows the value. `{{health \| round}}` rounds it |
| `data-style-width="health + '%'"` | Sets a style |
| `data-class-low="health < 25"` | Adds the class `low` while true |
| `data-if="alive"` | Shows the element while true |
| `<p data-for="item : items">{{item.name}}</p>` | Repeats for each item of an array, here an array of structures |
| `<input type="text" data-value="player"/>` | Lets the player change the value. Read it with **Get UI Value** |
| `<input type="checkbox" data-checked="ready"/>` | The same for a checkbox |

Use member names without their spaces: `Item Name` becomes `item.itemName`. Set values used in styles in **On Initialized**,
before the document loads, or RmlUi logs a warning about the missing value.

Handle clicks with `OnElementClicked`. `SetElementText`, `SetElementClass` and `SetElementStyle` change one element by id.

To include markup in a packaged game, add its folder to **Project Settings > Packaging > Additional Non-Asset Directories
to Package**.

### Use React

React components appear inside an element of a markup file. To change or add some, install [Node.js](https://nodejs.org).

1. In the Content Browser, right-click in a folder and choose **Web UI > React Component**. Name it `Hello` and write:

   ```tsx
   import { render } from "native-web-ui";
   import { useState } from "react";

   function Hello() {
   	const [count, setCount] = useState(0);
   	return <button onClick={() => setCount(count + 1)}>Clicked {count} times</button>;
   }

   render(<Hello />, "app");
   ```

2. Save it. The first time, the editor offers to set up React: choose **Set Up**. From then on it checks the types and writes
   `Hello.js` beside the component. Mistakes appear as warnings in the Output Log, and the last working version stays in use.
3. In the head of a markup file in the same folder, add `<script src="Hello.js"/>`. In its body, add `<div id="app"/>`.
4. Press Play. Errors and `console.log` go to Unreal's Output Log.

Compiling the project also builds the components. The setup adds `package.json`, `package-lock.json`, `tsconfig.json` and
`node_modules` to the project folder. Keep `node_modules` out of version control. To build the components yourself, run
`node Plugins/NativeWebUI/React/Build.mjs .` in the project folder. This works on Windows, macOS and Linux; only Windows has
been tested.

To exchange data with the game, import `useValue` and `sendEvent` from `native-web-ui`:

```tsx
function Health() {
	const health = useValue("health", 100); // 100 until the game sets a value.
	return <button onClick={() => sendEvent("heal", 25)}>Heal ({health})</button>;
}
```

- `useValue` reads what **Set UI Value** or `SetValue` set, and updates the component when it changes.
- `sendEvent` calls **On UI Event** on the Native Web UI widget. To read what was sent, use **Get UI Value** with the event's
  name, here `heal`. Sending replaces any value with that name, so do not name an event after a value such as `health`.
- Structure members lose their spaces when React reads them, as in markup. When sending a structure, write the member's exact
  name: `sendEvent("buy", { "Item Name": "Sword" })`.

For menus, which need the keyboard and gamepad as well as the mouse:

- Add `autoFocus` to the control that should be selected first. Style the selected one with `:focus-visible`.
- Arrow keys, the D-pad and the left stick move between buttons, and the gamepad's accept button clicks, as with Unreal's own
  widgets. `Base.rcss` makes buttons and form fields selectable; give other elements `tab-index: auto; nav: auto`.
- `onCancel` runs on Escape or the gamepad's back button.
- These keys come from Enhanced Input, so the game's key remapping applies to menus too. A data asset names the input actions for
  accept, back and moving the selection, with a mapping context of keys for them; the plugin's own asset has Unreal's usual keys.
  Choose another in **Project Settings > Plugins > Native Web UI**, or on one widget.
- The asset's **Events** list sends other input actions to the document, even while the menu blocks the game's input: a shoulder
  button's action can send `nextTab`, handled with `onNextTab`. The game can also call **Send UI Event**.
- Open the menu from an input action, show the mouse cursor and focus the widget. Set its navigation to **Stop**, or the arrow
  keys can leave it. `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` shows how, and [input](docs/input.md) has the steps
  with Blueprints only.

For a script without React, choose **Web UI > UI Script** instead. Do not edit or create a `.js` file that has the same name as a
component beside it: building the component replaces it.

Style values need units, such as `style={{ width: "10dp" }}`. There is no `window`,
`document` or `fetch`; `Plugins/NativeWebUI/React/native.d.ts` lists what scripts can use.

### Translate text

Write text as Unreal's C++ code does, with a namespace, a key and the text. It works in markup and in React components:

```html
<p>NSLOCTEXT("HUD", "Ammo", "Bullets: {{ammo}}")</p>
```

```tsx
<button>{NSLOCTEXT("Menu", "Resume", "Resume")}</button>
```

1. Open **Tools > Localization Dashboard** and select the **Game** target.
2. Under **Gather from Text Files**, add your UI folder, such as `Content/UI`, to the search directories, and `rml` and `tsx` to the
   file extensions.
3. Add your languages, then gather, translate and compile as usual.
4. For packaged games, open **Project Settings > Packaging** and set **Languages to Package** and **Internationalization Support**.

To switch language while playing, use the **Set Current Language** Blueprint node. Markup with translated text then loads again, which
restarts its scripts and undoes changes made with `SetElementText` and similar functions. React in other documents keeps its
state. Two things need care:

- Call `NSLOCTEXT` inside a component. Text stored outside one, or in a component wrapped in `memo`, keeps the old language.
- In markup, `NSLOCTEXT` only works between tags, not in attributes such as `placeholder`.

Chinese, Japanese, Korean and Thai characters that a font lacks come from Unreal's fallback fonts.

## What differs from a browser

Markup and styles follow RmlUi's [RML and RCSS](https://mikke89.github.io/RmlUiDoc/), which resemble HTML and CSS but are
not the same. The [style guide](docs/styles.md) lists what works, with examples. The main differences:

- Markup must be valid XML, so close every tag.
- Use `dp` for sizes that follow Unreal's DPI scaling. `px` means physical pixels.
- Link `Base.rcss` for familiar defaults; elements have no built-in styles.
- Gradients and images are decorators: `decorator: linear-gradient(to right, #f00, #00f)`.
- A `body` that fills the screen blocks game clicks unless it has `pointer-events: none`.

Not supported yet: CSS grid, right-to-left languages such as Arabic and Hebrew, and line breaks inside Thai sentences.

## Make a release

Run `Build\Release.bat D:\UnrealEngine\UE_5.8`, with your own engine folder. It writes two zips to `Saved/Release`: the plugin, and
Native Web UI for CommonUI.

## Contributing

[CONTRIBUTING.md](CONTRIBUTING.md) explains how to build, test and send a change. [Compatibility](docs/compatibility.md)
describes what each release keeps working.

## Licence

MIT, see [LICENSE](LICENSE). The plugin includes [RmlUi](https://github.com/mikke89/RmlUi),
[QuickJS-ng](https://github.com/quickjs-ng/quickjs), [LunaSVG](https://github.com/sammycage/lunasvg) and
[PlutoVG](https://github.com/sammycage/plutovg) (all MIT). PlutoVG contains parts of the FreeType rasterizer, under the FreeType
License, and stb libraries, in the public domain or under MIT; their licences are in `Plugins/NativeWebUI/Source/RmlUiLibrary`.
Portions of this software are copyright © 2000-2014 The FreeType Project (www.freetype.org). All rights reserved.
It links the FreeType library and the Enhanced Input plugin that ship with Unreal Engine.
Native Web UI for CommonUI links the CommonUI plugin, which also ships with Unreal Engine.
Built scripts contain [Preact](https://github.com/preactjs/preact) (MIT). The build tools, esbuild (MIT) and TypeScript
(Apache 2.0), are not shipped.
