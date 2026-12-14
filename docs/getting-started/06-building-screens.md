# 6. Ways to build a screen

Previous: [5. Project structure](05-project-structure.md) · [Getting started](README.md) · Next: [7. Data and events](07-data-and-events.md)

Every screen starts as markup and a stylesheet. What makes it change can be any of four things, and they combine freely:

1. [Markup with data binding](#1-markup-with-data-binding): the game sets values, the markup shows them. No script.
2. [Blueprint or C++ changing elements](#2-blueprint-or-c-changing-elements) by id.
3. [Plain JavaScript](#3-plain-javascript) that changes elements directly.
4. [React components](#4-react-components) written in TypeScript.

This chapter shows each with an example, says what it is good for, what it costs and where it stops, then how to combine and
choose them, and how to organise a game's screens into widgets.

## 1. Markup with data binding

The game sets values; attributes and `{{...}}` in the markup show them. RmlUi's data binding runs in C++, so no script is
involved.

```html
<body>
	<div id="ammo" data-class-low="ammo < magazineSize / 5">
		<span class="loaded">{{ammo}}</span> / <span class="reserve">{{reserveAmmo}}</span>
	</div>

	<div class="bar"><div class="fill" data-style-width="health + '%'"/></div>

	<div id="objective" data-if="objective != ''">{{objective}}</div>

	<div id="slots">
		<div data-for="item, i : items" class="slot" data-class-selected="i == selectedSlot" data-class-empty="item.count == 0">
			<img data-attr-src="item.icon"/>
			<span class="name">{{item.name}}</span>
			<span class="count">×{{item.count}}</span>
		</div>
	</div>

	<div id="settings">
		<input type="range" min="0" max="100" step="5" data-value="volume"/>
		<input type="checkbox" data-checked="subtitles"/>
		<button id="apply">Apply</button>
	</div>
</body>
```

### What it can do

| Need | How |
|---|---|
| Show a value | `{{name}}`, `{{player.name}}`, `{{items[0].name}}`, `{{items.size}}` |
| Calculate | `{{health + 10}}`, `{{'HP: ' + health}}`, `{{alive ? 'Alive' : 'Down'}}`, comparisons and `&&`, `\|\|`, `!` |
| Format | `{{health \| round}}`, `{{price \| format(2)}}`, `{{name \| to_upper}}` |
| Show or hide | `data-if` removes the element from layout; `data-visible` keeps its space |
| Change the look | `data-class-<class>`, `data-style-<property>`, `data-attr-<attribute>` |
| Repeat | `data-for="item : items"`, with an index: `data-for="item, i : items"` |
| Edit values | `data-value` on text fields, sliders and selects; `data-checked` on checkboxes and radio buttons |
| Change values on an event | `data-event-click="tab = 1"`, several separated by `;` |
| Insert markup | `data-rml="description"` |

`data-event-*` lets markup keep simple state of its own, such as which tab is open: `data-event-click="tab = 2"` on a tab and
`data-if="tab == 2"` on its page. The game can read `tab` with **Get UI Value** like any value.

The guide's [Showing game data](../guide.md#showing-game-data) has every attribute and expression.

### Good for

HUDs, scoreboards, lists, inventories that show what the game sends, settings screens, results screens. Anything that mostly
shows game data and sends clicks back.

### Cost

The cheapest way to show changing data. Nothing runs between changes. A change costs a style update, a layout of the document,
and recording. In the benchmark, 50 rows of a number and a bar cost about 0.23 ms per frame with 2 values changing every frame,
and 0.34 ms with all 50 changing. The document starts in 1 to 3 ms and needs no JavaScript engine.

### Where it stops

- Logic is limited to expressions. There are no functions of your own, no sorting or filtering, and no state beyond values.
- Many `data-if` pages and `data-event` assignments become hard to follow. That is the point to switch to a component.
- Data binding works in the markup file itself. Elements that scripts or components create later do not get it; they read values
  with `ui.getValue` or `useValue`.

## 2. Blueprint or C++ changing elements

The game changes elements by id:

| Node | Does |
|---|---|
| **Set Element Text** | Replaces an element's contents with plain text (an `FText`, so it can be translated) |
| **Set Element Class** | Adds or removes a class |
| **Set Element Style** | Sets one style property, such as `width` to `50%` |
| **Set Element Material Parameter**, **Set Element Material Color** | Set a parameter of an element's material |

In C++, `GetElementMarkup` returns an element's contents and `GetElementBounds` its position and size in the widget, for example to
place a tutorial arrow next to a button.

### Good for

One-off changes the game decides, such as flashing a panel or marking a button. Material parameters that follow gameplay, such as
a shield's glow.

### Cost

The same as data binding: no script, one layout.

### Where it stops

The changes belong to the elements, not to the widget, so they are **lost when the document loads again**: after a live reload, a
**Load Document**, or a language change in a document with `NSLOCTEXT`. They also do not reach elements that a component
re-creates when it renders.

Prefer values with `data-class-*`, `data-style-*` and `{{...}}` for anything lasting. Values survive reloads, and the markup shows
what depends on what. Material parameters can use values too: `data-attr-material-glow="shield / 100"`.

## 3. Plain JavaScript

A `.js` file, made with **Web UI > UI Script** and loaded from the document's head, works with elements directly. No Node.js, no
build step.

```html
<head>
	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
	<script src="RoundTimer.js"/>
</head>
<body>
	<div id="timer"/>
	<button id="reset">Reset</button>
</body>
```

```js
// RoundTimer.js
const timer = ui.getElementById("timer");
const text = ui.createText("0:00");
timer.insertBefore(text, null);

let seconds = 0;
const show = () => text.setText(`${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, "0")}`);
setInterval(() => { seconds += 1; show(); }, 1000);

// Values arrive as a JSON list with one item, such as "[90]".
const read = name => { const json = ui.getValue(name); return json === null ? undefined : JSON.parse(json)[0]; };
ui.document.addEventListener("valuechange", event => {
	if (!event.names || JSON.parse(event.names).includes("roundLength")) {
		seconds = 0;
		timer.setStyle("color", read("roundLength") > 60 ? "#ffffff" : "#ff5050");
		show();
	}
});

ui.getElementById("reset").addEventListener("click", () => {
	seconds = 0;
	show();
	ui.sendEvent("timerReset", "[]");
});
```

The whole API is small: `ui.getElementById`, `ui.createElement`, `ui.createText`, `ui.document`, `ui.getValue`, `ui.sendEvent`;
elements have `setAttribute`, `setStyle`, `setText`, `insertBefore`, `remove`, `focus` and `addEventListener`. Timers, promises
and `async` functions work. See [Plain JavaScript](../guide.md#plain-javascript).

### Good for

Small behaviour: a timer, a typewriter effect, a screen that reacts to a few events, a list that the script builds once. Teams
that do not want Node.js.

### Cost

A JavaScript engine for the document, which takes a little longer to start than markup alone, then only the work the script does.
A script that changes a few elements costs little; QuickJS is an interpreter, so loops over many elements every frame cost more
than in a browser.

### Where it stops

You create, update and remove elements by hand. As a screen grows, keeping the elements in step with the data becomes the hard
part, which is what React does for you.

## 4. React components

Components written in TypeScript with React's API, rendered by Preact. The document holds an empty element; `render` fills it.

```tsx
import { render, sendEvent, useValue } from "native-web-ui";
import { useMemo, useState } from "react";

interface Item {
	name: string;
	price: number;
	category: string;
}

function Shop() {
	const items = useValue<Item[]>("shopItems", []);
	const gold = useValue("gold", 0);
	const [category, setCategory] = useState("All");
	const [selected, setSelected] = useState<string | null>(null);

	const categories = useMemo(() => ["All", ...new Set(items.map(item => item.category))], [items]);
	const shown = useMemo(
		() => items.filter(item => category === "All" || item.category === category).sort((a, b) => a.price - b.price),
		[items, category]);
	const chosen = shown.find(item => item.name === selected);

	return (
		<div className="shop" onCancel={() => sendEvent("closeShop")}>
			<div className="tabs">
				{categories.map(name => (
					<button key={name} className={name === category ? "active" : ""} onClick={() => setCategory(name)}>{name}</button>
				))}
			</div>
			<div className="list">
				{shown.map((item, index) => (
					<button key={item.name} autoFocus={index === 0} className={item.name === selected ? "selected" : ""}
						onClick={() => setSelected(item.name)}>
						<span className="name">{item.name}</span>
						<span className={item.price > gold ? "price expensive" : "price"}>{item.price}</span>
					</button>
				))}
			</div>
			<button className="buy" disabled={!chosen || chosen.price > gold} onClick={() => chosen && sendEvent("buy", chosen.name)}>
				{NSLOCTEXT("Shop", "Buy", "Buy")}
			</button>
		</div>
	);
}

render(<Shop />, "app");
```

### What works

- React's API: state, effects, context, `memo`, reducers, refs and custom hooks, through Preact's compatibility layer. Effects run
  straight after a render.
- `useValue(name, fallback)` reads a value and renders again when it changes; `sendEvent(name, value)` tells the game.
- `onClick`, `onChange`, `onFocus`, `onKeyDown`, `onCancel` for the Back keys, and `on<Name>` for any event the game or the input
  asset sends.
- `autoFocus`, `value`, `checked`, `className`, `style` with sizes as text (`"10dp"`), and `ref` for an element's own functions.
- npm packages that do not need a browser, installed with `npm install` in the project folder.
- Types: the build checks them, and your editor shows mistakes as you type.

See [React components](../guide.md#react-components) for the element and event tables.

### Differences from React in a browser

- Elements are RmlUi's, so tag names, attributes and styles are those of markup and the [style guide](../styles.md).
- There is no `window`, `document`, `fetch` or `localStorage`, and CSS cannot be imported; link stylesheets from the markup.
- Events are plain objects without `preventDefault` or `stopPropagation`. `onWheel` and `onMouseEnter` never fire; use
  `onMouseOver`, or a ref with `addEventListener("mousescroll", ...)`.
- `onChange` fires as the player edits; values arrive as text (`Number(event.target.value)` for sliders).
- Libraries that rely on React's internals, rather than its API, may not work.

### Good for

Screens with state and structure of their own: menus with pages, tabs, dialogs, confirmation pop-ups, inventories that sort and
filter, forms that validate, skill trees, anything that would otherwise be many `data-if`s and values. Components can be shared
between screens.

### Cost

A JavaScript engine for the document: about 6 to 7 ms and 1 MB to start. Each component that reads a changed value renders again,
in an interpreter. In the benchmark, 50 rows as components cost about 0.39 ms per frame with 2 values changing every frame, and
2.3 ms with all 50 changing, against 0.23 and 0.34 ms in markup. Menus, which change when the player acts, cost nothing between
actions.

### Where it stops

- Values that change every frame across many components cost noticeably more than markup.
- Node.js is needed on machines that change components, and before packaging.

## Combining them

**In one document:** markup data binding, a script or component, and Blueprint functions all work on the same document.

- The markup can bind values in its static parts, such as a header, while a component renders the body into `<div id="app"/>`.
- A file can call `render` several times, for different elements; for example a component for a list beside markup for a
  per-frame counter.
- The game can set values, change elements by id, and send events to the same document.

**In one project:** choose per screen. A common split:

| Screen | Approach | Why |
|---|---|---|
| HUD | Markup data binding, or small components | Values change often; little state of its own |
| Per-frame counters: timer, speed, ammo during automatic fire | Markup data binding, in a small widget of its own | Cheapest per change, and only a small document is laid out |
| Pause menu, settings | React components | Pages, focus, state; changes only when the player acts |
| Inventory, shop, crafting | React components | Sorting, filtering, selection, confirmation |
| Notifications, subtitles | Markup with `data-for` over a list the game keeps | The game owns the list |
| Loading screen | Markup, with an animation in the stylesheet | Must start fast and run while the game is busy |
| Name plates in the world | Markup | Many widgets; each must be cheap to start |

## Choosing

| If the screen ... | Use |
|---|---|
| Shows game data, with little logic of its own | Markup with data binding |
| Shows values that change every frame | Markup with data binding, in a small widget of its own if the rest is large |
| Needs a few changes the game decides | Values with `data-class-*`; element functions for one-off effects |
| Needs a little behaviour, and you do not want a build step | Plain JavaScript |
| Has pages, tabs, dialogs, sorting, validation, or state of its own | React components |
| Appears many times at once, such as name plates | Markup, kept small |

When unsure, start with markup. Moving a screen to a component later is straightforward: the stylesheet stays, the values keep
their names, and `{{...}}` becomes `useValue`.

## Organising a game's screens

### One widget or several

Each Native Web UI widget is one document with its own texture and, with scripts, its own JavaScript engine. So:

- **A HUD can be one widget** that fills the screen. Split off parts that change every frame into small widgets of their own, so
  that a change to them lays out only a small document.
- **Each menu is its own widget**, added above the HUD with a higher **Z Order**, and removed or hidden when it closes.
- **Pop-ups within a menu**, such as "Are you sure?", are best inside the menu's own document, as a component or a `data-if`
  section, so that focus and the Back key stay in one place.
- **Name plates and world screens** are one widget per actor, on Widget Components; keep them to markup.

### Keeping screens loaded

Starting a document costs 1 to 3 ms in markup and 6 to 7 ms with components. For screens the player opens often, such as the
pause menu, keep the widget object in a variable and add it to the viewport again, rather than creating a new one each time; the
document and its state are kept. Reset what should start fresh when it opens, for example with an event that returns a menu to
its first page. For screens that come and go, hide them with **Set Visibility** **Collapsed**: Slate does not tick or paint a
collapsed widget, so it costs nothing until shown again.

### A screen stack

Games with many menus often keep a stack: opening a screen pushes it, Back pops it. With Native Web UI, either:

- one widget per screen, managed by the game as with any UMG screens, or with CommonUI's activatable widgets; or
- one widget for the whole menu, with the pages as components inside it, as the demo's pause menu does with its settings page.
  Moving between pages is then a React state change, which is instant and keeps focus handling in one document.

The second suits menus whose pages share a look and frame; the first suits screens that are unrelated or owned by different
systems.

Previous: [5. Project structure](05-project-structure.md) · [Getting started](README.md) · Next: [7. Data and events](07-data-and-events.md)
