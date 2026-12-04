# Native Web UI

Build Unreal Engine interfaces with web-style markup and stylesheets. Slate draws them directly: there is no embedded
browser. React and TypeScript support is the next milestone.

**Status:** early experiment. Unreal Engine 5.8, tested on Windows only.

## Try the demo

1. Open `NativeWebUI.uproject` with Unreal Engine 5.8 and let it compile the modules.
2. Press Play. The panel comes from `Content/UI/Demo.rml` and `Demo.rcss`; the counter lives in C++.

## Use it in a project

1. Copy `Plugins/NativeWebUI` into your project's `Plugins` folder.
2. In the Content Browser, right-click in a folder and create a **UI Markup** file, such as the one below.
3. Right-click the file and choose **Create Widget Blueprint**.
4. Show it like any other widget, with **Create Widget** and **Add to Viewport**.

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

Double-click a markup or stylesheet file to open it in your text editor. Saved changes show the next time you press Play.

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

## What differs from a browser

Markup and styles follow RmlUi's [RML and RCSS](https://mikke89.github.io/RmlUiDoc/), which resemble HTML and CSS but are
not the same:

- Markup must be valid XML, so close every tag.
- Use `dp` for sizes that follow Unreal's DPI scaling. `px` means physical pixels.
- Link `Base.rcss` for familiar defaults; elements have no built-in styles.
- A `body` that fills the screen blocks game clicks unless it has `pointer-events: none`.

Not supported yet: CSS grid, box shadows, filters, `linear-gradient`, rounded clipping,
input methods (IME), and Unreal localisation.

## Licence

MIT, see [LICENSE](LICENSE). The plugin includes [RmlUi](https://github.com/mikke89/RmlUi) (MIT) and links the FreeType
library that ships with Unreal Engine.
