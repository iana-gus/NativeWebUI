# 12. Debugging and shipping

Previous: [11. Best practices](11-best-practices.md) · [Getting started](README.md)

## Live reload

Saving a markup file, stylesheet, script or component in the editor updates every widget that uses it, in the UMG designer and in
a game started with Play:

- Markup, stylesheets and scripts load again. Values the game set are kept.
- Scripts start over, so React components lose their state, such as the open page. Set the values the screen needs in the
  inspector's **Values** panel, or keep the state you are working on as a value the game sets, to get back quickly.
- Saving a component first builds its script. If the build fails, the Output Log shows why as a warning, and the last working
  version stays.
- Changes made with **Set Element Text**, **Class** and **Style** are lost; values are not.

Packaged games do not watch files.

## The inspector

The inspector shows what is in a widget and why it looks the way it does, as a browser's developer tools do. Open it from **Tools >
Instrumentation > Debug > Native Web UI Inspector** in the editor, or run `NativeWebUI.Inspector` in a Development game's console.
It is left out of Shipping builds.

| Part | Use it to |
|---|---|
| **The widget list** | Find every Native Web UI widget that exists, by document and size, including ones not on screen |
| **Pick an element** | Point at the game to highlight the element under the mouse, even in a HUD with `pointer-events: none`, and click to select it. In Play in Editor, press Shift+F1 first to free the mouse |
| **The tree** | See the document's elements as selectors, such as `div#ammo.panel`; hidden ones are dimmed |
| **Element** | See the box in pixels, the attributes, the active states such as `:hover`, and every style with the file, line and selector it comes from, and what it inherits |
| **Editing styles** | Change a value and press Enter, or add `color: red` in the empty field, to try a change. It lasts until the document loads again |
| **Values** | See every value as JSON, and edit one to set it as **Set UI Value** does |
| **Log** | See only this widget's messages: its scripts' `console` output and errors, and RmlUi's warnings |

The selected element is outlined in the game: content blue, padding green, border yellow, margin orange.

## Logs

Everything the plugin reports is in the Output Log under `LogNativeWebUI`:

- files that could not be loaded, with their path;
- style lines that were skipped, with the file and line;
- script errors with their line, and promises rejected without a handler;
- `console.log`, `info`, `debug`, `warn` and `error` from scripts;
- component build errors, as warnings.

Filter the Output Log by the category while working on UI. In a packaged game, the log is in `Saved/Logs`.

## Common problems

| Problem | Likely cause |
|---|---|
| Nothing appears | The document did not load: look for its path in the log. Or the widget has no size: in a Canvas Panel, anchor it to fill |
| Elements have no layout, text runs together | `Base.rcss` is not linked |
| A style has no effect | The line was skipped; the log names it. Check the [If you know CSS](../styles.md#if-you-know-css) table |
| Text disappears | `font-family` lists more than one name |
| `{{name}}` shows nothing | The value is not set, or its name's case differs; structure members lose their spaces |
| A warning about a missing value or `width: px` when the document loads | A value used in a style is set after the document loads; set it in **On Initialized** |
| Clicks do not reach the game | An element covers the screen; give `body` `pointer-events: none` |
| The keyboard or gamepad does nothing | The Native Web UI widget does not have focus; use it as **In Widget to Focus** |
| The gamepad does nothing until the mouse moves | Nothing is selected; add `autofocus` |
| The arrows or D-pad leave the menu | Set the widget's **Navigation** to **Stop** |
| Escape ends Play in Editor | Escape is the editor's **Stop** key; use Shift+Escape or a standalone game |
| A component does not update after saving | A build error in the log; while any component has a type error, none is built |
| The screen shows an old picture until the mouse moves | A change the plugin missed. Run `NativeWebUI.RecordEveryFrame 1`; if that fixes it, please report it |
| The UI is empty in a packaged game | The UI folder is not in **Additional Non-Asset Directories to Package** |
| A texture or material is missing in a packaged game | Its folder is not in **Additional Asset Directories to Cook** |
| A packaged Blueprint game does not start: module not found | The plugin was not turned on in **Edit > Plugins** |

The guide's [Troubleshooting](../guide.md#troubleshooting) and Input's [Troubleshooting](../input.md#troubleshooting) have more.

## Translation

1. **Write text for translation** as `NSLOCTEXT("Namespace", "Key", "Text")`, with three plain strings in double quotes:

   ```html
   <p>NSLOCTEXT("HUD", "Ammo", "Ammo: {{ammo}}")</p>
   ```

   ```tsx
   <button>{NSLOCTEXT("Menu", "Resume", "Resume")}</button>
   ```

2. **Gather it**: in **Tools > Localization Dashboard**, select the **Game** target. Under **Gather from Text Files**, add your UI
   folder, such as `Content/UI`, and the extensions `rml` and `tsx`, plus `js` if plain scripts use `NSLOCTEXT`.
3. **Translate and compile** as usual, then set **Languages to Package** and **Internationalization Support** in **Project Settings
   > Packaging**.
4. **Switch language** with **Set Current Language**. Documents whose markup contains `NSLOCTEXT` load again, keeping values;
   components in other documents render again in the new language and keep their state. Text the game set with **Set Element
   Text** must be set again; text set as a value from an `FText` must be set again too, since it was converted in the old
   language.

Chinese and Japanese text wraps between any two characters, and characters a font lacks come from Unreal's fallback fonts.
Right-to-left languages are not supported yet.

## Packaging

1. **Project Settings > Packaging > Additional Non-Asset Directories to Package**: add your UI folder, such as `UI`, relative to
   `Content`. This packages markup, stylesheets, scripts, fonts, images and SVG files.
2. **Additional Asset Directories to Cook**: add folders of textures and materials that stylesheets name by path.
3. **Compile the project**, which builds every component's `.js`. Without Node.js on the build machine, the committed `.js` files
   are used, so commit them.
4. **Visual Studio** is needed, even for Blueprint-only projects, since Unreal compiles the plugin into the game.

Included automatically: `Base.rcss`, the built-in fonts, and the input asset chosen in Project Settings with its actions and mapping
context. An input asset chosen only on a widget is cooked if the Widget Blueprint refers to it.

Packaged games read files through Unreal's file system, so `.pak` and IoStore containers work. Live reload is not available, and
the inspector only exists in Development builds.

The packaged folder includes `.tsx` sources unless you exclude them in the packaging settings.

### Testing the packaged game

Test a packaged Development build before release, and look at its log for `LogNativeWebUI` errors: a file that loads in the editor
but not in the package is almost always a folder missing from the packaging settings, or a path whose case differs from the file's
on a case-sensitive platform.

Use the packaged Development build, too, for performance: run `NativeWebUI.Benchmark` there, and record an Unreal Insights trace on
your target hardware ([chapter 10](10-performance.md#measuring-your-own-screens)).

## Where to go next

- The [guide](../guide.md) for every feature, with the full Blueprint, C++ and React reference.
- The [style guide](../styles.md) for every stylesheet property.
- [Input](../input.md) for menus, focus, keys and CommonUI in depth.
- [Performance](../performance.md) for the benchmark and profiling.
- [Compatibility](../compatibility.md) for what will stay stable, and how to upgrade.
- The demo in `Content/UI` and `Source/NativeWebUIDemo`.

Previous: [11. Best practices](11-best-practices.md) · [Getting started](README.md)
