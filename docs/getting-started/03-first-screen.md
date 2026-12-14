# 3. A first screen

Previous: [2. Installation](02-installation.md) · [Getting started](README.md) · Next: [4. How it works](04-how-it-works.md)

This chapter builds a small status panel twice: first in markup only, then as a React component. The panel shows the player's
health as a number and a bar that turns red when low, and has a **Heal** button that the game answers.

## Part 1: markup only

### Create the files

1. In the Content Browser, create the folder `Content/UI/Status`.
2. Right-click in it and choose **Web UI > UI Markup**. Name it `Status`. The file starts as an empty document that links
   `Base.rcss`.
3. Right-click again and choose **Web UI > UI Stylesheet**. Name it `Status`.

### Write the markup

Double-click `Status` (the markup) to open it, and replace its contents:

```html
<rml>
<head>
	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
	<link type="text/rcss" href="Status.rcss"/>
</head>
<body>
	<div id="panel" data-class-low="health < 25">
		<div class="row">
			<span class="label">Health</span>
			<span class="value">{{health | round}}</span>
		</div>
		<div class="bar"><div class="fill" data-style-width="health + '%'"/></div>
		<button id="heal">Heal</button>
	</div>
</body>
</rml>
```

What each part does:

- `<link href="/NativeWebUI/Base.rcss"/>` loads the plugin's default styles. RmlUi gives elements no styles of its own; this file
  makes `div` a block, `span` inline, and buttons selectable with the keyboard and gamepad. Always link it first.
- `<link href="Status.rcss"/>` loads the stylesheet beside the markup. Paths without a leading slash are relative to the document.
- `{{health | round}}` shows the value `health`, rounded. The game sets it; the text changes whenever it does.
- `data-class-low="health < 25"` adds the class `low` to the panel while the expression is true.
- `data-style-width="health + '%'"` sets the fill's width from the value. Text in expressions uses single quotes.
- `id="heal"` lets the game know when the button is clicked.
- Markup is XML: every tag is closed, as in `<div class="fill" .../>`.

### Write the stylesheet

Open `Status.rcss` and write:

```css
/* Let clicks through to the game, except on the button. */
body { pointer-events: none; font-size: 18dp; color: #e8e8e8; }

#panel {
	position: absolute; left: 32dp; bottom: 32dp; width: 280dp; padding: 16dp;
	border-radius: 8dp; background-color: #141a26e0; box-shadow: 0dp 4dp 16dp #00000080;
}
.row { display: flex; justify-content: space-between; }
.label { text-transform: uppercase; letter-spacing: 2dp; color: #9aa4b8; }

.bar { height: 8dp; margin: 10dp 0 14dp 0; border-radius: 4dp; background-color: #2a3244; }
.fill { height: 100%; border-radius: 4dp; background-color: #4caf50; transition: width background-color 0.25s cubic-out; }
#panel.low .fill { background-color: #e53935; }

button {
	pointer-events: auto; padding: 6dp 14dp; border-radius: 4dp; background-color: #2f6fed;
	transition: background-color 0.1s cubic-out;
}
button:hover, button:focus-visible { background-color: #4a85ff; }
button:active { background-color: #2459c4; }
```

Notes for people who know CSS:

- `dp` follows Unreal's DPI scaling, so the panel is the same size on a 1080p and a 4K screen.
- `#141a26e0`: the last two digits are the transparency.
- Transitions name the properties, then the time in seconds and an easing such as `cubic-out`. `ease` does not exist here.
- `:focus-visible` styles the button when the keyboard or gamepad selects it.

### Make a widget

Right-click `Status` (the markup) and choose **Create Widget Blueprint**. This makes `WBP_Status` beside it, with a Native Web UI
widget named `WebUI` that fills the screen and shows the file. The designer shows a preview: the panel appears with an empty
number and no bar, because no value is set yet.

### Set the value

In `WBP_Status`'s **Graph**:

1. Add a float variable `Health`, with a default of 80.
2. From **Event On Initialized**, call **Set UI Value** on `WebUI`, with **Name** `health` and `Health` connected to **Value**.

Values used in styles, like the bar's width, are best set in **On Initialized**, which runs before the document loads. Otherwise
RmlUi logs a warning about a missing value for the first frame.

### Answer the button

1. In the **Designer**, select `WebUI`. In its details, under **Events**, click **+** beside **On Element Clicked**.
2. In the new event, compare **Element Id** with `heal` (a **Switch on String** works well as buttons multiply). When it matches,
   add 10 to `Health`, clamp it to 100, and call **Set UI Value** with `health` again.

### Show it

In your player controller's **Begin Play**, or the level Blueprint's for a quick test:

1. **Create Widget** with class `WBP_Status`, and **Add to Viewport**.
2. For the button to be clickable, **Set Show Mouse Cursor** to true and **Set Input Mode Game and UI**.

Press Play. The panel shows 80 and a green bar. Set `Health` below 25 and the bar turns red, with a transition; **Heal** raises it.

### Change it while it runs

Leave the game running, change `#4caf50` in `Status.rcss` to another colour, and save. The panel updates at once, and keeps the
value the game set. This is live reload: it works for markup, stylesheets, scripts and components, in the designer and in Play.

### Look inside

Open **Tools > Instrumentation > Debug > Native Web UI Inspector**. Pick `WBP_Status`'s widget in the list, select `.fill` in the
tree, and you see its box, its `width` from data binding, and which stylesheet line each style comes from. Under **Values**, set
`health` to `10` and press Enter to try it without the game.

## Part 2: the same panel as a React component

The markup version is the right choice for this panel. This part shows how the same thing looks as a component, so that you can
compare. It needs Node.js and the [React setup](02-installation.md#setting-up-react-components).

1. In `Content/UI/Status`, choose **Web UI > React Component** and name it `StatusPanel`.
2. Open it and write:

   ```tsx
   import { render, sendEvent, useValue } from "native-web-ui";

   function StatusPanel() {
   	const health = useValue("health", 100);
   	const percent = Math.round(Math.min(Math.max(health, 0), 100));
   	return (
   		<div id="panel" className={percent < 25 ? "low" : ""}>
   			<div className="row">
   				<span className="label">Health</span>
   				<span className="value">{percent}</span>
   			</div>
   			<div className="bar"><div className="fill" style={{ width: `${percent}%` }} /></div>
   			<button onClick={() => sendEvent("heal")}>Heal</button>
   		</div>
   	);
   }

   render(<StatusPanel />, "app");
   ```

3. Save. The editor checks the types and writes `StatusPanel.js` beside it. Mistakes appear as warnings in the Output Log.
4. Change `Status.rml`'s body to an empty element for the component, and load the script in the head:

   ```html
   <head>
   	<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
   	<link type="text/rcss" href="Status.rcss"/>
   	<script src="StatusPanel.js"/>
   </head>
   <body>
   	<div id="app"/>
   </body>
   ```

5. In `WBP_Status`, select `WebUI` and add **On UI Event**. When **Event Name** is `heal`, raise `Health` and call **Set UI
   Value** as before. **On Element Clicked** still works too, since the button could keep its `id`.

The stylesheet stays the same. What changed:

| Markup | Component |
|---|---|
| `{{health \| round}}` | `useValue("health", 100)` and ordinary TypeScript |
| `data-class-low="health < 25"` | `className={percent < 25 ? "low" : ""}` |
| `data-style-width="health + '%'"` | ``style={{ width: `${percent}%` }}`` |
| A click on `id="heal"` reaches **On Element Clicked** | `sendEvent("heal")` reaches **On UI Event** on the next tick |
| No script, starts in 1 to 3 ms | A JavaScript engine for the document: about 6 to 7 ms and 1 MB to start |

The component is more code for this panel, and costs more each time `health` changes. It pays off when a screen has state and
structure of its own, such as pages, tabs and lists that sort; [chapter 6](06-building-screens.md) compares the approaches.

## What you have learned

- A screen is a markup file, a stylesheet, and optionally a script, shown by a Native Web UI widget in a Widget Blueprint.
- The game sets named values; markup shows them with `{{...}}` and `data-*` attributes, components with `useValue`.
- Clicks on elements with an id reach **On Element Clicked**; components send named events to **On UI Event**.
- Saving a file updates the running game, and the inspector shows why things look as they do.

Previous: [2. Installation](02-installation.md) · [Getting started](README.md) · Next: [4. How it works](04-how-it-works.md)
