# Native Web UI guide

This guide covers everything the plugin can do, from showing a first screen to translating it and shipping it in a game. For
the properties that stylesheets support, see the [style guide](styles.md). For how the plugin works inside, see the
[architecture notes](architecture.md).

1. [How it fits together](#how-it-fits-together)
2. [Installing](#installing)
3. [Files in the editor](#files-in-the-editor)
4. [Showing a screen](#showing-a-screen)
5. [Writing markup](#writing-markup)
6. [Styling](#styling)
7. [Showing game data](#showing-game-data)
8. [Responding to the player](#responding-to-the-player)
9. [Mouse, keyboard and gamepad](#mouse-keyboard-and-gamepad)
10. [React components](#react-components)
11. [Plain JavaScript](#plain-javascript)
12. [Translation](#translation)
13. [Fonts and images](#fonts-and-images)
14. [Packaging a game](#packaging-a-game)
15. [Performance](#performance)
16. [Inspecting a widget](#inspecting-a-widget)
17. [Troubleshooting](#troubleshooting)
18. [Reference](#reference)
19. [Limitations](#limitations)

## How it fits together

A screen, such as a HUD or a menu, is made of up to three kinds of file:

| File | Like | Holds |
|---|---|---|
| Markup, `.rml` | HTML | The structure: panels, text, buttons, fields |
| Stylesheet, `.rcss` | CSS | The look: layout, colours, fonts, animation |
| Script, `.js`, often built from a React component, `.tsx` | JavaScript | Behaviour that the markup alone cannot express |

The **Native Web UI** widget shows one markup file. You place it in a Widget Blueprint like any other widget. The game talks to
the screen in two directions:

- **Game to screen:** the game sets named **values**, such as `health` or a list of inventory items. Markup and scripts show
  them, and update when they change.
- **Screen to game:** the widget reports **clicks** on elements that have an id, and **events** that scripts send. Form fields
  can also change values, which the game then reads.

There is no browser inside. [RmlUi](https://github.com/mikke89/RmlUi) lays out and draws the markup, QuickJS-ng runs the
scripts, and the result is drawn on the GPU into a texture that Slate shows. Markup and stylesheets are close to HTML and CSS,
but they are not the same; the differences are listed where they matter.

## Installing

You need:

- Unreal Engine 5.8. The plugin is tested on Windows only.
- Visual Studio with the C++ tools to package a game, even a Blueprint-only one, and to use the plugin's source instead of the
  release zip.
- [Node.js](https://nodejs.org) only if you write React components.

Then:

1. Unpack the release zip into your project's `Plugins` folder, or copy `Plugins/NativeWebUI` from the source repository there.
2. Open the project, turn on **Native Web UI** in **Edit > Plugins**, and restart the editor. This also turns on **Enhanced
   Input**, which decides the UI's keys.

The plugin must live in the project's own `Plugins` folder, not the engine's.

## Files in the editor

### Finding and creating files

Markup, stylesheets, components and scripts are plain text files, not assets. The Content Browser lists them next to your assets,
in the project's `Content` folder and in the content of the project's plugins.

To create one, right-click in a folder and open **Web UI**:

| Entry | Creates | Starts with |
|---|---|---|
| **UI Markup** | `.rml` | An empty document that links `Base.rcss` |
| **UI Stylesheet** | `.rcss` | Nothing |
| **React Component** | `.tsx` | A component that shows "Hello from React", with a comment on how to show it |
| **UI Script** | `.js` | A line that writes to the Output Log |

Double-click a file to open it in the program that Windows uses for its type. Set that up once, for example by opening a `.rml`
file from Explorer with **Open with** and choosing Visual Studio Code. Markup is XML, so an XML or HTML mode works well.

Because these files are not assets, moving or renaming one does not update the paths that refer to it.

### Turning markup into a widget

Right-click a markup file and choose **Create Widget Blueprint**. This creates `WBP_<name>` next to the file, with a Native Web UI
widget named `WebUI` that fills the screen and shows the file. The new Widget Blueprint opens, and the designer shows a preview.

### Live reload

Saving a file in the editor updates every screen that uses it, including the designer's preview and a game started with Play:

- Markup, stylesheets and scripts load again. Values that the game has set are kept. Scripts start over, so React components lose
  their state.
- Saving a React component first builds the script beside it, then reloads.

Packaged games do not watch files.

## Showing a screen

### In a Widget Blueprint

The **Native Web UI** widget is in the designer's palette, in the **Native Web UI** category. Its **Document Path** lists the
markup files of the project and its plugins.

The widget has no size of its own: it fills the space its slot gives it, as a web page fills its window. In a **Canvas Panel**,
anchor it to fill the screen or give it a size. In a box, set its slot to **Fill**.

To handle what the player does, select the widget, make sure **Is Variable** is on, and add **On Element Clicked** or
**On UI Event** from the **Events** section of its details.

To show another file later, call **Load Document** on the widget.

### A HUD

1. Create the Widget Blueprint as above.
2. Show it with **Create Widget** and **Add to Viewport**, for example in your HUD's or player controller's **Begin Play**.
3. In its stylesheet, let clicks through to the game:

   ```css
   body { pointer-events: none; }
   button, input, select { pointer-events: auto; }
   ```

The demo's HUD is `Content/UI/HUD`. `BP_HUD` shows it, and `BP_WebGameMode` uses `BP_HUD`.

### A menu

A menu needs the mouse cursor and the keyboard or gamepad, and should usually pause the game:

1. Open it from an input action: map a key such as Escape to an action in one of your game's mapping contexts, and create the menu
   from that action's **Started** event.
2. After **Add to Viewport**, call **Set Input Mode UI Only** with the Native Web UI widget as the widget to focus, and **Set Show
   Mouse Cursor** to true. Call **Set Game Paused** if the game should stop.
3. In the widget's **Navigation** settings, set every direction to **Stop**. Otherwise, at the edge of the document, the arrow
   keys and D-pad move Unreal's focus to whatever widget lies in that direction.
4. Input actions stop while the menu is open in **UI Only** mode. To close it with Back, handle [`cancel`](#going-back) on its
   first page. To close it with the key that opened it, add that action to the
   [input asset](input.md#choosing-the-keys-and-buttons)'s **Events**, which reach the document in any mode.
5. When the menu closes, call **Remove from Parent**, **Set Input Mode Game Only**, hide the cursor and unpause.

`Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` does all of this in C++. [A menu in Input](input.md#a-menu) has each
Blueprint node.

### In C++

Add `NativeWebUI` to your module's dependencies, `Json` if you set values, and `EnhancedInput` if you use the input asset's
actions. These classes are public:

- `UNativeWebUIWidget`, the UMG widget, in `NativeWebUIWidget.h`.
- `SNativeWebUI`, the Slate widget it wraps, in `SNativeWebUI.h`, for Slate code and editor tools.
- `FNativeWebUIData`, in `NativeWebUIData.h`: values that a Slate widget shows, kept apart from it.
- `UNativeWebUIInputConfig`, in `NativeWebUIInputConfig.h`: the [input asset](input.md#choosing-the-keys-and-buttons).
- `UNativeWebUISettings`, in `NativeWebUISettings.h`: the project settings, including **Default Input**, which chooses an input
  asset for the whole game.
- `NativeWebUI::LoadFont`, in `NativeWebUIFonts.h`: loads a font for every document.

```cpp
#include "SNativeWebUI.h"

TSharedRef<SNativeWebUI> Screen = SNew(SNativeWebUI)
	.DocumentPath(TEXT("/Game/UI/Shop/Shop.rml"))
	.OnElementClicked_Lambda([](const FString& ElementId) { UE_LOG(LogTemp, Log, TEXT("Clicked %s"), *ElementId); })
	.OnUIEvent_Lambda([](const FString& EventName) { UE_LOG(LogTemp, Log, TEXT("Event %s"), *EventName); });
```

`LoadMarkup` shows markup from a string instead of a file. See the [reference](#c) for every function.

### Paths

| Path | Means |
|---|---|
| `/Game/UI/HUD.rml` | `Content/UI/HUD.rml` in the project |
| `/MyPlugin/HUD.rml` | `HUD.rml` in the `Content` folder of the plugin `MyPlugin` |
| `/NativeWebUI/Base.rcss` | The default styles that come with this plugin |
| `UI/HUD.rml` | Also `Content/UI/HUD.rml`: a path without a leading slash starts in the project's `Content` folder |

Inside a document, a path without a leading slash is relative to that document's folder. So `<link href="HUD.rcss"/>` in
`/Game/UI/HUD/HUD.rml` reads `/Game/UI/HUD/HUD.rcss`.

## Writing markup

### A document

```html
<rml>
<head>
	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
	<link type="text/rcss" href="Shop.rcss"/>
	<style>
		.price { color: #ffd166; }
	</style>
	<script src="Shop.js"/>
</head>
<body>
	<h1>Shop</h1>
	<div class="item">Sword <span class="price">120</span></div>
	<button id="buy">Buy</button>
</body>
</rml>
```

- `<link type="text/rcss">` loads a stylesheet; `<style>` holds styles for this document only. Later rules win, as in CSS.
- `<script>` loads a script. See [Plain JavaScript](#plain-javascript).
- Markup is XML: close every tag (`<br/>`, `<img src="a.png"/>`), quote every attribute, and write `&lt;` and `&amp;` for `<` and `&`.
- Give an element an `id` if the game needs to know when it is clicked or needs to change it.

### Elements

RmlUi does not know HTML's elements. A tag such as `<h1>` or `<nav>` only looks and behaves as you expect because of the styles
it gets, so **link `Base.rcss` first**. It makes `body` fill the widget with 16dp Roboto text, makes `div`, `p`, headings, lists
and similar tags blocks, makes `b`, `i`, `span` and `a` inline, gives headings their sizes, gives scrolling elements thin grey
scrollbars, and lets the keyboard and gamepad select buttons and form fields. You can invent your own tags, such as `<card>` or `<stat>`, and style them.

These elements do more than show their contents:

| Element | Does |
|---|---|
| `<button>` | Is clicked by the mouse, or by Enter, Space or the gamepad's accept button when selected |
| `<input type="text"/>`, `<input type="password"/>` | A one-line text field. `maxlength`, `size` and `placeholder` work |
| `<textarea>` | A text field with several lines. `rows`, `cols`, `maxlength` and `placeholder` work |
| `<input type="checkbox"/>`, `<input type="radio"/>` | Ticked with `checked`. Radio buttons with the same `name` exclude each other |
| `<input type="range" min="0" max="100" step="5"/>` | A slider |
| `<input type="submit"/>`, `<input type="button"/>` | Buttons that belong to a form |
| `<select>` with `<option value="...">` | A drop-down list |
| `<progress value="0.5"/>` | A bar from `0` to `1`, or to its `max` |
| `<img src="icon.png"/>` | An image. See [Images](#images) |
| `<form>` | Sends `submit` with its fields' values when a submit button is pressed |
| `<label for="id">` | Clicking it clicks the field with that id |
| `<tabset>` | Tabs: `<tab>` titles and `<panel>` contents. Sends `tabchange` |
| `<handle move_target="#id"/>` | Dragging it moves the element with that id. `size_target` resizes it instead |

Form controls are invisible until styled; the [style guide](styles.md#form-controls-and-scrolling) shows how.

`autofocus` on a button or field selects it when the document opens, so that the keyboard and gamepad start there.

## Styling

Stylesheets work like CSS for most layout, colour and text, including flexbox, absolute positions, gradients, shadows, rounded
corners, filters, masks, transforms, transitions and animations. The [style guide](styles.md) lists what works, with examples. The
differences that catch most people out:

- Use `dp` for sizes. It follows Unreal's DPI scaling, so a 1080p and a 4K screen look the same. `px` is a physical pixel.
- Gradients and images are decorators: `decorator: linear-gradient(...)`, `decorator: image(icon.png)`.
- `rgba()` takes alpha from 0 to 255. `#rrggbbaa` is clearer.
- There is no CSS grid; use flexbox.

## Showing game data

### Setting values

Call **Set UI Value** on the Native Web UI widget with a name and a value. Connect any variable to **Value**:

| Unreal type | Arrives as |
|---|---|
| Integer, float | A number |
| Boolean | `true` or `false` |
| String, Name, Text | Text |
| Enumeration | Its name, as text |
| Structure | An object with the structure's members |
| Array or set | A list, which `data-for` repeats over |
| Map | An object whose member names are the keys |

The rules:

- Names are case-sensitive: `health` and `Health` are two values.
- Values can be set before the widget is on screen, and they survive **Remove from Parent**. Values used in styles, such as a bar's
  width, are best set in **On Initialized**, before the document loads; otherwise RmlUi logs a warning about a missing value.
- Setting a value again updates everything that shows it on the next frame.
- If the node warns that it could not read its value, store the value in a variable and connect that.

In C++, values are JSON values: `Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(75));`.

### Showing values in markup

Write a value's name between double braces:

```html
<p>Health: {{health}}</p>
<p>{{player.name}} has {{items.size}} items. The first is {{items[0].name}}.</p>
```

Inside the braces you can write expressions:

| Expression | Gives |
|---|---|
| `{{health + 10}}`, `-`, `*`, `/` | Arithmetic |
| `{{'HP: ' + health}}` | Text, joined. Text in expressions uses single quotes |
| `{{health < 25}}`, `>`, `<=`, `>=`, `==`, `!=` | Comparisons |
| `{{alive && !paused}}`, `\|\|` | Logic |
| `{{alive ? 'Alive' : 'Down'}}` | A choice |
| `{{health \| round}}` | Rounded to a whole number |
| `{{price \| format(2)}}` | Two decimals: `3.50` |
| `{{price \| format(2, true)}}` | Up to two decimals, without trailing zeros |
| `{{name \| to_upper}}`, `to_lower` | Changed case |

Structure members are written without their spaces: a Blueprint structure's `Item Name` is `item.itemName`. In markup, the case
of member names does not matter.

### Data attributes

These attributes tie an element to values:

| Attribute | Does |
|---|---|
| `data-if="alive"` | Shows the element only while the expression is true |
| `data-visible="alive"` | The same, but the element keeps its space |
| `data-class-low="health < 25"` | Adds the class `low` while true |
| `data-style-width="health + '%'"` | Sets a style property |
| `data-attr-src="icon"` | Sets an attribute. `data-attrif-disabled="locked"` adds or removes one |
| `data-rml="description"` | Replaces the contents with the value as markup |
| `data-for="item : items"` | Repeats the element for each item of a list. `data-for="item, i : items"` also numbers them from 0 |
| `data-value="player"` | Ties a field's text, slider or selection to a value, in both directions |
| `data-checked="ready"` | Ties a checkbox to a true or false value. For radio buttons, the value is the `value` of the one that is ticked |
| `data-event-click="count = count + 1"` | Changes values when an event happens. Separate several changes with `;` |

A list of structures:

```html
<div data-for="item : inventory" class="slot" data-class-empty="item.count == 0">
	<img data-attr-src="item.icon"/>
	<span>{{item.name}}</span> x{{item.count}}
</div>
```

### Reading values back

Fields with `data-value` or `data-checked` change their values as the player edits them. A value that a field uses but the game
has not set is created from what the field contains when the document loads.

Read a value with **Get UI Value**. Connect a variable of the right type to its **Value** output; the node returns false if the
value does not exist or cannot become that type. In C++, `GetValue` returns the JSON value, or null.

To learn *when* something changed, send an event from a script, or handle a click on a button such as **Apply**.

## Responding to the player

### Clicks

**On Element Clicked** gives the id of the clicked element. If that element has no id, it gives the id of the nearest element
around it that has one, so a click on the text inside `<button id="buy"><span>Buy</span></button>` reports `buy`. Buttons are also
clicked with Enter, Space, or the gamepad's accept button when selected.

### Events from scripts

Scripts call `sendEvent("name", value)`, and the widget calls **On UI Event** with the name on its next tick. If the event carried a
value, read it with **Get UI Value** and the event's name: sending stores the value under that name. Do not name an event after a
value the game sets, or the event will overwrite it.

The handler runs when no script is running, so it may safely remove the widget.

### Events from the game

**Send UI Event** goes the other way: it tells the document that something happened, such as the player pressing a button that
the document should know about. Any key, gamepad button or input action can become an event this way, without C++. Movement,
accepting and going back need no events: the widget handles them, as described in [Gamepad](#gamepad). For input actions, the
input asset's **Events** need no call at all; see below.

- The event goes to the selected element, or to the document if nothing is selected, and travels up through its ancestors.
- The innermost script listener receives it; the ones around it do not. **Send UI Event** then returns true. It returns false if
  no script listened, so the game can act on the button itself.
- Names are not case-sensitive. React's `onNextTab` and a script's `addEventListener("nextTab", ...)` both receive `nextTab`.
- Events carry no value. To send one, set it with **Set UI Value** first and read it with `useValue` or `ui.getValue`.
- Use names of your own. A name such as `click` would look like the player's click to the document.

For an input action, the [input asset](input.md#choosing-the-keys-and-buttons)'s **Events** list does this with no Blueprint or
C++, whichever key the player has mapped to the action, and also in **UI Only** mode. For example, to switch tabs with the
gamepad's shoulder buttons, map **Gamepad Right Shoulder** and **Gamepad Left Shoulder** to two input actions in a mapping context,
and add the actions to **Events** with `nextTab` and `previousTab`. Then:

```tsx
<div className="tabs" onNextTab={() => setTab((tab + 1) % tabs.length)} onPreviousTab={() => setTab((tab + tabs.length - 1) % tabs.length)}>
```

### Changing elements

These functions change one element, found by its id. Each returns false if there is no such element.

| Node | Does |
|---|---|
| **Set Element Text** | Replaces the contents with plain text. `{{` and `<` are shown as they are |
| **Set Element Class** | Adds or removes a class |
| **Set Element Style** | Sets one style property, such as `width` to `50%` |

Values and classes are usually the better choice, because they survive reloads: these changes are lost when the document
loads again, for example after a [language change](#translation) or a live reload.

C++ has two more: `GetElementMarkup` returns an element's contents as markup, and `GetElementBounds` returns its position and size
in physical pixels relative to the widget.

## Mouse, keyboard and gamepad

[Input](input.md) covers this section in more depth: setting up menus with Blueprints only or C++ only, changing which buttons
do what, and the full path from the player's button to your game code.

### Mouse

- Hovering, pressing and clicking work as in a browser, with the `:hover` and `:active` states. Left, right and middle buttons are
  reported, and double clicks send `dblclick`.
- The wheel scrolls elements with `overflow: auto`.
- `cursor: pointer` shows a hand and `cursor: text` a text cursor; other cursors are not supported.
- Clicks on parts of the screen without UI reach the game. With `pointer-events: none` on an element, clicks pass through it.
- Elements with `drag: drag` or `drag: drag-drop` can be dragged; see RmlUi's [drag documentation](https://mikke89.github.io/RmlUiDoc/pages/rcss/user_interface.html#drag).

### Keyboard

The widget only receives keys while it has Unreal's keyboard focus: see [A menu](#a-menu).

- Text fields receive typed characters, including from input methods for Chinese, Japanese and Korean.
- These keys reach the document: arrows, Tab, Enter, Space, Escape, Backspace, Delete, Insert, Home, End, Page Up and Page Down.
  With Ctrl, A, C, V, X, Y and Z select, copy, paste, cut, redo and undo in text fields, using the system clipboard.
- Other keys, such as letters outside text fields, F-keys and number keys, go to the game, as does any other key the document does
  not use. An arrow key with nothing in its direction follows the widget's **Navigation** rules, as the [gamepad](#gamepad) does.

### Gamepad

The widget answers the gamepad as Unreal's own widgets do. Slate's navigation config turns buttons into navigation and actions,
and the widget responds to them. While the game runs, the plugin makes that config from Enhanced Input: the keys mapped to the
input asset's actions, for each player, so the player's own key remapping applies. The plugin's own asset maps these:

| Slate gives the widget | From, in the plugin's asset | Document does |
|---|---|---|
| Navigation up, down, left and right | Arrow keys, D-pad, left stick | Selects the nearest element in that direction. A selected slider moves instead. A selected text field is left, since a gamepad has no use for its cursor |
| **Accept** | Enter, Space, and the platform's accept button: the bottom face button (A, Cross) on most platforms | Clicks the selected element, as Enter does |
| **Back** | The platform's back button, and Escape | Sends a [`cancel` event](#going-back) to the selected element |

Slate handles the stick's dead zone and repeats a direction while it is held. When the document has nothing in that direction, the
widget's **Navigation** rules decide, as for any widget: **Stop** keeps the selection where it is, and **Escape**, the default,
moves Unreal's focus to the next widget in that direction. Buttons the document does not use, such as the shoulder buttons, go on
to the Widget Blueprint's **On Key Down** and then to the game.

To change which keys and buttons do what, map them to the actions in a mapping context of your own, and make a **Native Web UI
Input** data asset that names it. Choose the asset in **Project Settings > Plugins > Native Web UI**, or on one widget. Its
**Events** list makes other input actions send named events to the document. See
[Choosing the keys and buttons](input.md#choosing-the-keys-and-buttons).

In games that use CommonUI, the accept button reaches documents only with the **Native Web UI for CommonUI** plugin. See
[Games that use CommonUI](input.md#games-that-use-commonui).

### On-screen keyboard

On platforms that type with an on-screen keyboard, such as consoles, phones and tablets, the widget shows it, as Unreal's own text
boxes do:

- Clicking or touching a text field shows the keyboard, and so does the gamepad's accept button on a selected text field. Enter on
  a real keyboard still acts as Enter.
- What the player types replaces the field's text, as typing would: the field's length limit applies, and scripts and the game see
  the change. Accepting a one-line field presses Enter for it. Cancelling the keyboard leaves the text as it was.
- The keyboard shows the field's `placeholder`. As in HTML, `type="password"` and the `inputmode` attribute choose its keys:
  `numeric`, `decimal` or `tel` for numbers, `email` and `url`. A `textarea` takes several lines.
- The keyboard closes when the field or the widget loses focus.

To see which calls the plugin makes on Windows, which has no such keyboard, set the console variable
`NativeWebUI.VirtualKeyboard 1`. Unreal's keyboard does nothing on Windows, so this only helps when debugging.

### Selection and navigation

- Buttons can be selected with Tab and moved between with the arrow keys, D-pad and left stick, because `Base.rcss` gives them
  `tab-index: auto; nav: auto`. Form fields have it too. Give the same to other elements that should be selectable.
- `nav: auto` moves to the nearest element in that direction. To choose the target yourself, use `nav-up: #id` and the like.
- Style the selected element with `:focus-visible`, which only applies when the keyboard or gamepad selected it, or with `:focus`.
- `autofocus` in markup, or `autoFocus` in React, selects an element when it appears.

### Going back

The **Back** keys, Escape and the gamepad's back button by default, send a `cancel` event to the selected element, which travels up to its ancestors. Only the
innermost handler receives it, and then the button goes no further. In React, use `onCancel`:

```tsx
<div onCancel={closeMenu}>...</div>
```

Without a handler, the button goes on to the Widget Blueprint's **On Key Down** and then to the game, which can close the menu
itself. **Send UI Event** with `cancel` has the same effect as the back button.

### Touch

On touch screens, the widget answers fingers much as a phone's browser does:

- A tap clicks, and a tap on a text field shows the [on-screen keyboard](#on-screen-keyboard).
- Dragging scrolls the scrollable element under the finger, one with `overflow: auto` or `scroll`. A quick flick keeps it scrolling
  for a moment. A drag that starts on a button scrolls instead of clicking it.
- Elements with `drag: drag` can be dragged with a finger, as with the mouse.
- `:hover` styles only apply while the finger is down.
- The document follows the first finger that touches it. Other fingers are ignored until it lifts, so pinching and other gestures
  with several fingers do nothing.
- As with the mouse, a touch on a part of the document that does not take pointer input, such as a HUD with
  `pointer-events: none`, goes to the game.

Scrollbars need a size, which `Base.rcss` gives them. In a document without it, a scrollbar covers the element it scrolls, and
taps and clicks reach the scrollbar instead of the content. See the [style guide](styles.md#form-controls-and-scrolling).

## React components

### Setting up

React needs [Node.js](https://nodejs.org). The first time you save a component, the editor offers to set up React for the project.
Choose **Set Up**: npm downloads React, TypeScript and esbuild into the project folder, then the component is built. The setup adds
`package.json`, `package-lock.json`, `tsconfig.json` and `node_modules` to the project folder. Commit the first three, but keep
`node_modules` out of version control. Anyone who clones the project gets the same offer.

To build by hand, run `node Plugins/NativeWebUI/React/Build.mjs .` in the project folder, or add `setup` to set up React too.
On Windows, `Plugins\NativeWebUI\React\Build.bat .` does the same and also finds Node.js when it was installed after the
terminal was opened.

The build is a Node.js script, so it is meant to work on Windows, macOS and Linux, but it has only been tested on Windows. The
editor and the compile look for Node.js in the `PATH` and where its installers put it: `Program Files\nodejs` on Windows,
`/opt/homebrew/bin` and `/usr/local/bin` on macOS, and `/usr/local/bin` and `/usr/bin` on Linux. Node.js installed by a version
manager such as nvm is only found when the editor is started from a terminal where it is in the `PATH`. Without Node.js, the
compile prints a warning and uses the last built scripts.

### A first component

1. In the Content Browser, choose **Web UI > React Component** and name it `Shop`.
2. Write the component, and end the file with `render`, naming the element to show it in:

   ```tsx
   import { render, sendEvent, useValue } from "native-web-ui";
   import { useState } from "react";

   interface Item {
   	name: string;
   	price: number;
   }

   function Shop() {
   	const items = useValue<Item[]>("items", []);
   	const gold = useValue("gold", 0);
   	const [selected, setSelected] = useState(0);
   	return (
   		<div className="shop">
   			<p>Gold: {gold}</p>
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

3. Save. The editor checks the types and writes `Shop.js` beside the component. Mistakes appear as warnings in the Output Log,
   and the last working version stays in use.
4. In a markup file, load the script in the head and add the element in the body:

   ```html
   <head>
   	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
   	<script src="Shop.js"/>
   </head>
   <body>
   	<div id="app"/>
   </body>
   ```

Compiling the project also builds every component. Commit the built `.js` files: the game runs them, and does not need Node.js.

A file can call `render` several times, for different elements. Each component file is built into its own script, which includes
React; several components that appear together are best imported into one file that calls `render`.

### Elements and properties

Components create RmlUi elements, so tag names and styles are those of [markup](#writing-markup) and the [style guide](styles.md).

| In JSX | Becomes |
|---|---|
| `className="a b"` | `class="a b"` |
| `maxLength={20}` and other properties | Attributes with lower-case names: `maxlength="20"` |
| `disabled={true}` | `disabled=""`. `false`, `null` and `undefined` remove the attribute |
| `style={{ backgroundColor: "#f00", width: "10dp" }}` | `background-color: #f00; width: 10dp`. Write sizes as text with a unit |
| `value`, `checked` | The field's value. Set by React, they do not cause `onChange` |
| `autoFocus` | Selects the element when it appears |
| `ref` | Gives the element's [script object](#elements), with `focus()`, `setStyle()` and the rest |

### Events

`onSomething` listens for the RmlUi event `something`, so a handler receives the events RmlUi sends:

| Handler | When |
|---|---|
| `onClick` | Clicked, or Enter, Space or the gamepad's accept button while selected |
| `onMouseDown`, `onMouseUp`, `onMouseMove` | The mouse button or pointer |
| `onMouseOver`, `onMouseOut` | The pointer enters or leaves |
| `onFocus`, `onBlur` | Selected or no longer selected |
| `onKeyDown`, `onKeyUp` | A [key that reaches the document](#keyboard) |
| `onChange` | A field changed. `event.target.value` and `event.target.checked` hold its value; numbers arrive as text |
| `onSubmit` | A form was sent |
| `onScroll` | An element scrolled |
| `onDragStart`, `onDrag`, `onDragEnd` | Dragging |
| `onCancel` | A **Back** key: Escape or the gamepad's back button by default. Only the innermost handler is called |
| `onNextTab`, or any other name | An input action in the input asset's **Events**, or the game's **Send UI Event**, sent that name, here `nextTab`. Only the innermost handler is called. See [Events from the game](#events-from-the-game) |

The event is a plain object: `type`, plus what RmlUi reports, such as `mouse_x`, `mouse_y`, `button`, `ctrl_key` and
`key_identifier` (a number from RmlUi's key list). It has no `preventDefault` or `stopPropagation`.

A few React names do not match RmlUi's: double clicks are `dblclick`, the wheel is `mousescroll`, and there is no `mouseenter`.
`onDoubleClick`, `onWheel` and `onMouseEnter` therefore never fire. Use `onMouseOver`, or a ref with
`addEventListener("dblclick", ...)`.

### Values and events

```tsx
import { sendEvent, useValue } from "native-web-ui";

const health = useValue("health", 100);
sendEvent("heal", 25);
```

- `useValue(name, fallback)` returns the value the game set with **Set UI Value**, or the fallback until it does, and renders the
  component again when the value changes. Only components that read a value render again, so read each value in the component that
  shows it: an `Ammo` component that reads `ammo`, rather than one component that reads every value. Structure members lose their
  spaces: `Item Name` is `itemName`.
- `sendEvent(name, value)` calls **On UI Event**. The value is optional and can be any JSON value: a number, text, true or false,
  a list or an object. Write structure members by their exact Unreal names: `sendEvent("buy", { "Item Name": "Sword" })`.

A setting that both the game and the player change, such as the volume, can use one name for both: the game sets `volume`, the
slider shows `useValue("volume", 100)`, and moving it sends `sendEvent("volume", value)`, which stores the new value. The pause
menu in `Content/UI/PauseMenu` works this way.

### What else works

- All of React: state, effects, context, memo, reducers and custom hooks.
- `setTimeout`, `setInterval`, promises and `async` functions.
- npm packages that do not need a browser. Install them with `npm install` in the project folder; they are built into the script.
- `NSLOCTEXT` for [translated text](#translation).
- `console.log` and the rest of `console`, which write to the Output Log.

There is no `window`, `document`, `fetch` or `localStorage`, and CSS cannot be imported into a component. Packages that use them
will fail. `Plugins/NativeWebUI/React/native.d.ts` lists everything scripts can use besides the JavaScript language.

## Plain JavaScript

For small behaviour, a script can work with elements directly. Create one with **Web UI > UI Script** and load it from a document's
head with `<script src="Clock.js"/>`. A script can also be written inside `<script>...</script>`, but then `<` and `&` must be
written `&lt;` and `&amp;`, so a file is easier.

```js
const clock = ui.getElementById("clock");
const text = ui.createText("");
clock.insertBefore(text, null);

let seconds = 0;
setInterval(() => {
	seconds += 1;
	text.setText(`${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`);
}, 1000);

ui.getElementById("reset").addEventListener("click", () => {
	seconds = 0;
	ui.sendEvent("timerReset", "[]");
});
```

### How scripts run

- Scripts run once, in order, after the document has loaded and before it first appears.
- Each document has its own JavaScript engine. Its scripts share one global scope; documents cannot see each other.
- Scripts are not modules: `import` and `export` only work in React components, which are built into one file.
- The language is modern JavaScript (ES2023), without a JIT compiler.
- Errors, with the line they happened on, go to the Output Log, as do promises rejected without a handler.
- **Limits** keep a mistake from freezing or exhausting the game. Set them in **Project Settings > Plugins > Native Web UI**;
  0 removes one.
  - **Script Time Limit**, 1 second by default: the longest a document's JavaScript may run at once, counting a script file, an
    event handler or a timer together with the promise callbacks after it. A script that runs longer, such as one stuck in an
    endless loop, is stopped where it is and an error is logged. It cannot catch this. The document's other scripts, handlers
    and timers keep working, but a React render that was stopped may leave the screen half updated.
  - **Script Memory Limit**, 64 MB by default: the most memory one document's JavaScript may use. A document with React needs about
    1.5 MB. The script that asks for more stops with an `out of memory` error, which it cannot reliably catch, and its memory is
    freed. The limit applies to documents loaded after it changes.
  - Recursion that goes too deep throws a `RangeError`, which scripts can catch.

### What scripts can use

| Name | Does |
|---|---|
| `ui.getElementById(id)` | Returns the element, or `null` |
| `ui.createElement(tag)` | Creates an element, which appears once it is inserted |
| `ui.createText(text)` | Creates text, which `setText` can change |
| `ui.document` | The document's `body` |
| `ui.getValue(name)` | Returns a value as a JSON list with one item, such as `"[75]"`, or `null` if it is not set |
| `ui.sendEvent(name, json)` | Sends an event. `json` is a JSON list holding the value, or `"[]"` for none |
| `NSLOCTEXT(namespace, key, text)` | Returns the text in the player's language |
| `console.log`, `info`, `debug`, `warn`, `error` | Write to the Output Log |
| `setTimeout`, `setInterval`, `clearTimeout`, `clearInterval`, `queueMicrotask` | Timers, measured in real time |

Elements have these functions:

| Function | Does |
|---|---|
| `setAttribute(name, value)` | Sets an attribute; `null` removes it |
| `setStyle(property, value)` | Sets a style property by its stylesheet name, such as `"background-color"`; `null` removes it |
| `setText(text)` | Changes text made with `createText` |
| `insertBefore(child, next)` | Adds or moves `child` before `next`, or at the end if `next` is `null` |
| `remove()` | Removes the element. It cannot be added again |
| `focus()` | Selects the element |
| `addEventListener(type, listener)` | Calls `listener` with each event of that type |

### Events

Besides those listed for [React](#events), scripts can listen for:

| Event | Sent to | When |
|---|---|---|
| `valuechange` | `ui.document` | The game or a field changed values. `event.names` is a JSON array of their names, such as `["ammo"]`, or missing when any value may have changed |
| `languagechange` | `ui.document` | The player's language changed |
| `cancel` | The selected element | A **Back** key: Escape or the gamepad's back button by default. Only the innermost listener receives it |
| Any name | The selected element, or the document | An input action in the input asset's **Events**, or the game's **Send UI Event**. Only the innermost listener receives it. Names are not case-sensitive |
| `animationend`, `transitionend` | The element | A stylesheet animation or transition finished |
| `textinput` | A text field | The player typed |
| `tabchange` | A `tabset` | Another tab was chosen |
| `show`, `hide`, `resize`, `load`, `unload` | The element or document | As named |

## Translation

Write text that needs translating as Unreal's C++ does, with a namespace, a key and the text:

```html
<p>NSLOCTEXT("HUD", "Ammo", "Bullets: {{ammo}}")</p>
```

```tsx
<button>{NSLOCTEXT("Menu", "Resume", "Resume")}</button>
```

Write all three as plain text in double quotes: Unreal finds them by reading the files, without running them.

1. Open **Tools > Localization Dashboard** and select the **Game** target.
2. Under **Gather from Text Files**, add your UI folder, such as `Content/UI`, to the search directories, and `rml` and `tsx` to the
   file extensions. Add `js` too if plain scripts use `NSLOCTEXT`.
3. Add your languages, then gather, translate and compile as usual.
4. For packaged games, open **Project Settings > Packaging** and set **Languages to Package** and **Internationalization Support**.

To switch language while playing, use the **Set Current Language** node. Then:

- Markup that contains `NSLOCTEXT` loads again. This restarts its scripts and undoes **Set Element Text** and similar changes. Values
  are kept.
- React in other documents keeps its state and renders again in the new language. Call `NSLOCTEXT` inside components: text stored
  outside one, or in a component wrapped in `memo`, keeps the old language.
- Text that the game set, for example with **Set Element Text**, must be set again.

In markup, `NSLOCTEXT` works between tags, not in attributes such as `placeholder`.

Chinese and Japanese text wraps between any two characters. Characters that a font lacks, such as Chinese, Japanese, Korean and
Thai, come from Unreal's fallback fonts.

## Fonts and images

### Fonts

Roboto is built in, as regular, bold, italic and bold italic, also under the name `sans-serif`. To use another TrueType or
OpenType font, load it from a stylesheet:

```css
@font-face { font-family: Title; src: /Game/UI/Fonts/Title.ttf; }
@font-face { font-family: Title; src: /Game/UI/Fonts/Title-Bold.ttf; font-weight: bold; }
h1 { font-family: Title; }
```

Give `font-family` one name. A list such as `Title, sans-serif` makes the text disappear. In C++, `NativeWebUI::LoadFont` in
`NativeWebUIFonts.h` loads a font for every document.

Font files are plain files, so include their folder when [packaging](#packaging-a-game).

### Images

```css
.icon { width: 64dp; height: 64dp; decorator: image(icon.png contain); }
.portrait { width: 64dp; height: 64dp; decorator: image(/Game/UI/T_Portrait cover); }
```

```html
<img src="icon.png"/>
```

- A path with an extension, such as `icon.png`, is an image file: PNG, JPEG, BMP, TGA and other formats that Unreal can read.
- A path without an extension, such as `/Game/UI/T_Portrait`, is a texture asset. Textures keep their compression and mipmaps,
  and their pixels can be shown sharp with **Filter** set to **Nearest**.
- `image-color` tints an image.
- Sprite sheets and nine-slice frames are in the [style guide](styles.md#images).

## Packaging a game

Markup, stylesheets, scripts, fonts and image files are not assets, so the cooker does not find them by itself:

1. Open **Project Settings > Packaging** and add your UI folder, such as `UI`, to **Additional Non-Asset Directories to Package**.
   The path is relative to `Content`.
2. If stylesheets or markup name textures by path, add their folder to **Additional Asset Directories to Cook**, because nothing
   else refers to them.
3. Make sure the built `.js` files of your React components exist and are up to date. Compiling the project builds them.

The input asset chosen in Project Settings, and the actions and mapping context it uses, are cooked automatically.

The plugin's own `Base.rcss` and the built-in fonts are included automatically. Packaging needs Visual Studio, because Unreal
compiles the plugin into the game; the plugin must be turned on in **Edit > Plugins** for that to happen.

Packaged games read files through Unreal's file system, so they work from `.pak` and IoStore containers. Live reload is not
available in them, and neither is the [inspector](#inspecting-a-widget) in Shipping games.

The folder you add is packaged whole, including React sources such as `.tsx` files. To leave them out, keep sources outside the
packaged folder, or exclude them in your packaging settings.

## Performance

- **A screen that does not change costs almost nothing.** The widget only records what the document draws after something that
  may change it: a value, input, a script, an element changed from Blueprint, a new size, or an animation. Otherwise Slate shows
  the finished texture again. For the demo's HUD, painting then takes about 1 to 5 microseconds on the game thread of a desktop PC,
  and recording 15 to 40 microseconds in the frames that need it. Moving the mouse only counts when it moves onto another element.
- **Anything that moves is drawn every frame**: animations, transitions, a value that changes every frame, or a blinking text
  cursor. Avoid endless animations on screens that are always visible.
- **Each widget has a texture as large as itself.** A full-screen widget at 4K holds about 33 MB.
- **Blur, shadows and filters** add GPU passes for the area they cover. A large blur, such as `backdrop-filter: blur(20dp)` over
  the whole screen, costs most.
- **Each document with React** takes about 8 ms and 1.4 MB to start on a desktop PC. Plain markup needs no JavaScript engine at
  all. Keep long-lived screens loaded rather than creating them again.
- **Scripts run on the game thread.** Heavy work in a script delays the frame. One that runs longer than the script time limit, 1
  second by default, is stopped; see [How scripts run](#how-scripts-run).
- **React renders in an interpreter**, as QuickJS has no JIT. In the demo's HUD, changing two values every frame costs the widget
  about 0.47 ms of the game thread per frame, most of it React rendering the components that show them. The same HUD written in
  markup with `{{value}}` and `data-style-width` costs about 0.11 ms, since it runs no script. Set values only when they change, keep
  the components that read often-changing values small, and show values that change every frame, such as a timer or ammo, with
  markup.

### Measuring

Record a trace with [Unreal Insights](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-insights-in-unreal-engine):
start the game with `-trace=cpu,frame`, or run `Trace.Start` in its console, then open the `.utrace` file in Unreal Insights. In
**Timing Insights**, type `NativeWebUI` in the **Timers** filter. The plugin's work appears under these names:

| Timer | Thread | What it measures |
|---|---|---|
| `NativeWebUI.LoadDocument` | Game | Loading markup and stylesheets, and running its scripts for the first time |
| `NativeWebUI.Tick` | Game | All of one widget's work in Slate's tick, including the three below |
| `NativeWebUI.OnUIEvent` | Game | Your **On UI Event** handler |
| `NativeWebUI.DataBinding` | Game | Applying values set with **Set UI Value** to the document |
| `NativeWebUI.Update` | Game | Styles, layout, and the document's scripts and timers |
| `NativeWebUI.Script.Update`, `NativeWebUI.Script.Call`, `NativeWebUI.Script.Run` | Game | JavaScript: timers and value changes, event handlers, and running a script file |
| `NativeWebUI.Native.setStyle`, `NativeWebUI.Native.setText` and the like | Game | A script's calls into the document. A script timer's own time, without these, is JavaScript running in QuickJS |
| `NativeWebUI.Paint` | Game | Painting the widget, including `NativeWebUI.Record` |
| `NativeWebUI.Record` | Game | Recording what the document draws, which only runs after something may have changed it |
| `NativeWebUI.RenderThread` | Render | Preparing the GPU work, which only runs when the drawing changed |

For the GPU, run `ProfileGPU` in the console in a frame where the document changes, and look for the passes named `NativeWebUI`.
A [RenderDoc](https://renderdoc.org) capture shows each draw: start the game with `-AttachRenderDoc` and run
`renderdoc.CaptureFrame`. The capture only contains the document's drawing if the document changed in that frame.

## Inspecting a widget

The inspector shows what is in a widget and why it looks the way it does, as a browser's developer tools do. In the editor, choose
**Tools > Instrumentation > Debug > Native Web UI Inspector**. In a Development game, open the console and run `NativeWebUI.Inspector`. It is left out of
Shipping builds.

- **The list at the top** has every Native Web UI widget that exists, by document and size. Widgets that are not on screen say so.
- **Pick an element**, then point at the game: the element under the mouse is highlighted, even in a HUD whose `body` has
  `pointer-events: none`. Click to select it; the click does not reach the game. Escape stops. In Play in Editor, press Shift+F1
  first to free the mouse.
- **The tree** shows the document's elements as selectors, such as `div#ammo.panel`, and text in quotes. Hidden elements are
  dimmed. The selected element is highlighted in the game: content blue, padding green, border yellow and margin orange, with
  its name and size.
- **Element** shows the selected element's box in pixels, its attributes and active pseudo-classes such as `:hover`, and its
  styles. Each style names the stylesheet, line and selector it comes from. Below them are the styles it inherits from each
  ancestor; those it overrides are marked.
- **Change a style** by editing its value and pressing Enter, or add one in the empty field as `color: red`. The change applies to
  that element as its own style, as a `style` attribute would, until the document loads again; emptying it removes it. It does
  not change the file. React may set its own styles again when it renders.
- **Values** lists the widget's values as JSON. Edit one and press Enter to set it, as **Set UI Value** does.
- **Log** shows the messages of this widget only: its scripts' `console` output and errors, and RmlUi's warnings. It keeps the
  last 500.

Positions ignore `transform` when picking, and where elements overlap through `z-index`, the one later in the document is picked.

## Troubleshooting

| Problem | Look at |
|---|---|
| An element is in the wrong place or the wrong size | The [inspector](#inspecting-a-widget): its box and where each of its styles comes from |
| Nothing appears | The Output Log, category `LogNativeWebUI`, for a file that could not be loaded. Check that the widget has a size: in a Canvas Panel, anchor it to fill |
| Escape ends Play in Editor instead of reaching the menu | Escape is the editor's **Stop** key. See [Escape in Play in Editor](input.md#escape-in-play-in-editor) |
| A style has no effect | A `LogNativeWebUI` warning names the line. An invalid line is skipped. Check the [style guide](styles.md#if-you-know-css) |
| Text disappears | `font-family` with a list of fonts. Use one name |
| Elements are missing their layout | `Base.rcss` is not linked, so `div` and the like are inline |
| `{{name}}` shows nothing | The name's case, and whether the game set it. Member names of structures lose their spaces |
| A warning about `width: px` or a missing value when the document loads | A value used in a style was not set yet. Set it in **On Initialized** |
| Clicks do not reach the game | An element covers the screen. Give `body` `pointer-events: none` |
| The screen shows an old picture until the mouse moves or a value changes | A change the plugin does not notice. Run `NativeWebUI.RecordEveryFrame 1` in the console: if that fixes it, please report it |
| The arrow keys leave the menu | Set the widget's navigation to **Stop** |
| No keyboard input | The widget does not have Unreal's focus. Use **Set Input Mode UI Only** with the widget |
| The gamepad does nothing | The widget does not have Unreal's focus. Use **Set Input Mode UI Only** with the widget |
| The D-pad leaves the menu | Set the widget's navigation to **Stop** |
| A script does not react to a key | Only the keys listed under [Keyboard](#keyboard) reach the document. Add an input action for the others to the input asset's **Events**, or send them with **Send UI Event** |
| A key mapped in Enhanced Input does nothing in the UI | See [Troubleshooting in Input](input.md#troubleshooting) |
| A React component does not update | A warning in the Output Log from the build. The last working version stays in use until it builds |
| The game works in the editor but the UI is empty when packaged | The UI folder is not in **Additional Non-Asset Directories to Package** |
| A packaged Blueprint game does not start: module not found | The plugin was not turned on in **Edit > Plugins**, so it was left out of the game |

Scripts' `console.log` output and their errors also appear under `LogNativeWebUI`.

## Reference

### Blueprint

All of these belong to the Native Web UI widget.

| Name | Kind | Does |
|---|---|---|
| **Document Path** | Property | The markup file shown when the widget is created |
| **Input** | Property | A Native Web UI Input asset for this widget, instead of the one in Project Settings |
| **Set UI Input** | Function | Changes **Input** at run time. None uses the one in Project Settings |
| **Load Document** | Function | Shows another markup file. Returns false if it cannot be loaded |
| **Set UI Value** | Function | Sets a value by name. Takes any variable |
| **Get UI Value** | Pure function | Reads a value into a variable of the right type. Returns false if it does not exist or cannot become that type |
| **Set Element Text** | Function | Replaces an element's contents with plain text |
| **Set Element Class** | Function | Adds or removes a class |
| **Set Element Style** | Function | Sets one style property |
| **Send UI Event** | Function | Sends a named event to the selected element, for scripts to receive. Returns true if one did |
| **On Element Clicked** | Event | Gives the id of the clicked element, or of its nearest ancestor with an id |
| **On UI Event** | Event | Gives the name of an event that a script sent |

### C++

`UNativeWebUIWidget` (`NativeWebUIWidget.h`) has the Blueprint functions above, plus:

| Function | Does |
|---|---|
| `void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)` | Sets a value |
| `TSharedPtr<FJsonValue> GetValue(const FString& Name) const` | Returns a value, or null |

`SNativeWebUI` (`SNativeWebUI.h`) is the Slate widget:

| Member | Does |
|---|---|
| `DocumentPath`, `OnElementClicked`, `OnUIEvent` | Arguments, as for the UMG widget |
| `Data` | Optional values to show, kept by you. See below |
| `bool LoadDocument(const FString& Path)` | Shows a markup file |
| `bool LoadMarkup(const FString& Markup)` | Shows markup from a string. Relative paths in it start at `Content` |
| `SetValue`, `GetValue` | As above |
| `bool SetElementText(Id, Text)`, `SetElementClass(Id, Class, bEnabled)`, `SetElementStyle(Id, Property, Value)` | As in Blueprint. `Text` is an `FText` |
| `bool SendEvent(const FString& Name)` | As **Send UI Event** |
| `void SetInputConfig(const UNativeWebUIInputConfig* Config)` | As **Set UI Input** |
| `FString GetElementMarkup(const FString& ElementId) const` | An element's contents as markup, or an empty string |
| `TOptional<FBox2f> GetElementBounds(const FString& ElementId) const` | An element's border box in physical pixels, relative to the widget |
| `static void ReloadDocuments()` | Editor only: loads every document again, as live reload does |

`FNativeWebUIData` (`NativeWebUIData.h`) holds the values a widget shows. Without one, an `SNativeWebUI` keeps its own, which are
lost with it. Keep one yourself when values should be set before the widget exists, or should survive when it is created again:

```cpp
#include "NativeWebUIData.h"

TSharedRef<FNativeWebUIData> Values = MakeShared<FNativeWebUIData>();
Values->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(75));

TSharedRef<SNativeWebUI> Screen = SNew(SNativeWebUI).DocumentPath(TEXT("/Game/UI/HUD.rml")).Data(Values);
```

| Function | Does |
|---|---|
| `void SetValue(const FString& Name, const TSharedPtr<FJsonValue>& Value)` | Sets a value |
| `TSharedPtr<FJsonValue> GetValue(const FString& Name) const` | Returns a value, or null |

Give it to one widget at a time. If two widgets on screen share it, only one of them updates.

### React package

`native-web-ui` exports:

| Name | Does |
|---|---|
| `render(node, id)` | Shows React content inside the element with this id |
| `useValue<T>(name, fallback): T` | Reads a value, and renders again when it changes |
| `sendEvent(name, value?)` | Sends an event to the game |

## Limitations

These are known and not yet supported:

- CSS grid, `calc()`, `::before` and `::after`, and the other omissions listed in the [style guide](styles.md#if-you-know-css).
- Right-to-left languages such as Arabic and Hebrew, and line breaks inside Thai sentences.
- Elements with a shadow are limited to about 4,000 pixels in width and height.
- React setup and building only work on Windows, and Unreal 5.8 on Windows is the only tested platform. The on-screen keyboard
  has only been tested on Windows, with the platform's keyboard replaced. Consoles, phones and tablets are untested.
