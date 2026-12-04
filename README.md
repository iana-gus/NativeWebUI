# Native Web UI

Build Unreal Engine interfaces with web-style markup and stylesheets. Slate draws them directly: there is no embedded
browser. React and TypeScript support is the next milestone.

**Status:** early experiment. Unreal Engine 5.8, tested on Windows only.

## Try the demo

1. Open `NativeWebUI.uproject` with Unreal Engine 5.8 and let it compile the modules.
2. Press Play. The panel comes from `Content/UI/Demo.rml` and `Demo.rcss`; the counter lives in C++.

## Use it in a project

Copy `Plugins/NativeWebUI` into your project's `Plugins` folder, then add a **Native Web UI** widget to a UMG widget and
set its Document Path, for example `UI/Hud.rml` for `Content/UI/Hud.rml`.

```html
<rml>
<head>
	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
	<style>
		#panel { display: flex; gap: 12dp; padding: 24dp; background-color: #141a26; color: white; }
	</style>
</head>
<body><div id="panel">Health <b id="health">100</b></div></body>
</rml>
```

Markup and stylesheets appear in the Content Browser. Double-click one to open it in your text editor, or right-click in a
folder to create one. Saved changes show the next time you press Play.

Update it from Blueprint or C++ with `SetElementText`, `SetElementClass` and `SetElementStyle`, and handle clicks with
`OnElementClicked`.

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
