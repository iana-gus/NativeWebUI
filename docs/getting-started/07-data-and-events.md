# 7. Data and events

Previous: [6. Ways to build a screen](06-building-screens.md) · [Getting started](README.md) · Next: [8. HUDs, menus and screens in the world](08-huds-menus-world.md)

The game and a screen talk through a small, fixed interface:

| Direction | Way | Game side | Screen side |
|---|---|---|---|
| Game → screen | **Values** | **Set UI Value**, `SetValue` | `{{name}}`, `data-*`, `useValue`, `ui.getValue` |
| Game → screen | **Events** | **Send UI Event**, the input asset's **Events** | `on<Name>`, `addEventListener` |
| Screen → game | **Clicks** | **On Element Clicked** | An element with an `id` |
| Screen → game | **Selection** | **On Element Focused** | A button or field with an `id` |
| Screen → game | **Left and right** | **On Element Adjusted** | An element with an `id` and `nav-adjust: horizontal` |
| Screen → game | **Events** | **On UI Event**, then **Get UI Value** | `sendEvent`, `ui.sendEvent` |
| Screen → game | **Fields** | **Get UI Value** | `data-value`, `data-checked` |
| Game → screen | **Element functions** | **Set Element Text**, **Class**, **Style**, material parameters | An element with an `id` |

This chapter goes through each, then shows patterns that work.

## Values

### Setting values

**Set UI Value** takes a name and any variable. Connect it to **Value**, and it is converted to JSON:

| Unreal type | Arrives as | Example in markup |
|---|---|---|
| Integer, float, double | A number | `{{ammo}}`, `{{speed \| round}}` |
| Boolean | `true` or `false` | `data-if="isAiming"` |
| String, Name | Text | `{{playerName}}` |
| Text | Text, in the player's language when set | `{{objective}}` |
| Enumeration | Its name, as text | `data-class-stealth="stance == 'Crouched'"` |
| Structure | An object; member names lose their spaces and start in lower case, so `Item Name` is `itemName` | `{{weapon.itemName}}` |
| Array or set | A list | `data-for="item : items"`, `{{items.size}}` |
| Map | An object whose member names are the keys | `{{scores.red}}` |
| Nested structures and lists | Nested objects and lists | `{{party[0].stats.health}}` |

In C++, values are JSON values. Use `FJsonObjectConverter` for structures:

```cpp
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "JsonObjectConverter.h"

Widget->SetValue(TEXT("health"), MakeShared<FJsonValueNumber>(Health));
Widget->SetValue(TEXT("objective"), MakeShared<FJsonValueString>(Objective.ToString()));

// A USTRUCT, converted with the same member names as Set UI Value gives it.
if (const TSharedPtr<FJsonObject> Info = FJsonObjectConverter::UStructToJsonObject(WeaponInfo))
{
	Widget->SetValue(TEXT("weapon"), MakeShared<FJsonValueObject>(Info));
}

// Or build the object yourself.
TSharedRef<FJsonObject> Weapon = MakeShared<FJsonObject>();
Weapon->SetStringField(TEXT("name"), TEXT("Carbine"));
Weapon->SetNumberField(TEXT("ammo"), 30);
Widget->SetValue(TEXT("weapon"), MakeShared<FJsonValueObject>(Weapon));
```

### The rules

- **Names are case-sensitive.** `health` and `Health` are two values. In markup, the case of structure *member* names does not
  matter; in scripts and components it does.
- **Values belong to the widget**, not the document. They can be set before the widget is shown or even before its document loads,
  and survive **Remove from Parent**, **Load Document**, live reloads and language changes.
- **Setting a value stores it at once**; the document shows it on the widget's next tick. Setting several values in one frame
  costs one update.
- **Setting a value to what it already is** still marks it changed. Avoid it: see
  [Setting values efficiently](#setting-values-efficiently).
- **Values used in styles**, such as a bar's width, are best set in **On Initialized**, before the document loads, or RmlUi warns
  about a missing value on the first frame.
- **If Set UI Value warns that it could not read its value**, store the value in a variable and connect the variable.

### Reading values

**Get UI Value** reads a value into a variable of the right type, and returns false if it does not exist or cannot become that
type. In C++, `GetValue` returns the JSON value, or null. Reading is cheap and has no effect on the document.

Values change from the screen's side in two ways: fields with `data-value` and `data-checked` change them as the player edits, and
`sendEvent` stores its value under the event's name.

### Showing values in components and scripts

```tsx
const health = useValue("health", 100);                       // a number
const items = useValue<Item[]>("items", []);                  // a list of structures
const weapon = useValue<{ itemName: string; ammo: number } | null>("weapon", null);
```

- The second argument is used until the game sets the value. Choose one that renders sensibly.
- The type in `<...>` is a promise you make; nothing checks it at run time. Keep the TypeScript interfaces next to the
  component, and match the member names to the structure's, in lower camel case.
- `useValue` renders the component again only when that value changes, so **read each value in the component that shows it**.
- In a plain script, `ui.getValue(name)` returns a JSON list with one item, such as `"[75]"`, or `null`; the document's
  `valuechange` event names the values that changed.

## Events from the screen to the game

### Clicks

**On Element Clicked** gives the id of the clicked element, or of its nearest ancestor with an id. A click on the `<span>` inside
`<button id="buy"><span>Buy</span></button>` reports `buy`. Enter, Space and the gamepad's accept button click the selected element
too. It runs during the click, the same frame.

Clicks suit markup-only screens. Give each button an id that says what it does, and handle them with **Switch on String**.

### The selection

**On Element Focused** tells the game which element the player is on: it runs when the selection moves to an element, or the mouse
moves onto one. It gives the id, as clicks do, and **Cause**, the reason:

| Cause | When |
|---|---|
| **Navigation** | The arrow keys, Tab, the D-pad or the stick moved the selection |
| **Mouse** | The mouse moved onto the element, or a click or a touch selected it |
| **Script** | A script selected it, as with `focus()` |
| **Load** | The screen selected it as it opened, as with `autofocus` |

Use it to play a focus sound, or to show the description of the item the player is on. Play the sound for **Navigation** and
**Mouse** only, so that a screen selecting its first button by itself is silent.

- Only elements that the selection can reach count: buttons and form fields, and other elements with `tab-index: auto`.
- The mouse counts when it really moves onto another element. A list scrolling under a resting mouse, moving onto a button's own
  text, and the cursor that a gamepad player cannot see report nothing. Clicking the element that the mouse is on reports it once.
- It runs on the widget's next tick, as **On UI Event** does. That way it also reaches handlers bound after the widget is created,
  with the element that a screen selects as it opens.

### Left and right

A setting such as *Difficulty: < Normal >* changes with left and right, instead of letting them move the selection. Give its
element `nav-adjust: horizontal`:

```html
<style>.option { nav-adjust: horizontal; }</style>
<button id="difficulty" class="option">Difficulty: {{difficulty}}</button>
```

Left and right on it then call **On Element Adjusted** with the id, as clicks give it, and **Direction**, **Left** or **Right**. The
selection stays. The game changes the setting and sets the value that the element shows:

```
On Element Adjusted (Element Id, Direction)
  Switch on String: Element Id
    "difficulty" → previous or next difficulty → Set UI Value "difficulty"
```

- The arrow keys, the D-pad and the stick adjust. Held, they repeat as often as they would move the selection.
- Up and down still move the selection. Elements without `nav-adjust` navigate as before.
- Text fields keep left and right for their cursor, and sliders (`<input type="range">`) for their value, with or without it.
- It runs during the key press, the same frame, as clicks do.
- The mouse does not adjust. For it, add arrows with ids of their own, which **On Element Clicked** reports.

### `sendEvent`

Components call `sendEvent(name, value)`; plain scripts call `ui.sendEvent(name, json)` with a JSON list, such as `"[25]"` or `"[]"`
for none. On the widget's next tick:

1. the value, if any, is stored as a value under the event's name;
2. **On UI Event** is called with the name.

So the handler reads the event's value with **Get UI Value** and the same name:

```
On UI Event (Event Name)
  Switch on String: Event Name
    "buy"    → Get UI Value "buy" into a String → buy that item
    "volume" → Get UI Value "volume" into a Float → set the volume
    "resume" → Remove from Parent
```

The value can be any JSON: a number, text, true or false, a list or an object. To read an object into a structure, write its
members with the structure's exact names: `sendEvent("equip", { "Item Name": "Sword", "Slot": 2 })`.

Rules for event names:

- **Name events by what happened**: `buy`, `equip`, `resume`, `confirmQuit`.
- **Never name an event after a value the game sets**, unless it is meant to change that value (see
  [the shared setting](#a-setting-the-game-and-the-player-both-change)): the event's value overwrites it.
- **On UI Event runs when no script is running**, so it can remove the widget, load another document or open another screen.

### Fields

A field with `data-value` or `data-checked` changes its value as the player edits it. The game reads it whenever it wants, with
**Get UI Value**, for example when **Apply** is clicked. A value that a field uses but the game has not set is created from the
field's contents when the document loads.

To know *when* a field changed, send an event from a component's `onChange`, or handle a click on an **Apply** button.

## Events from the game to the screen

**Send UI Event** tells the document that something happened. In C++ it is `SendEvent`.

- It goes to the selected element, or to the document if nothing is selected, and travels up through the ancestors. The innermost
  script handler receives it, and the call returns true. It returns false if no script listened, so the game can act itself.
- It runs at once, before the function returns.
- Names are not case-sensitive: `onNextTab` and `addEventListener("nextTab", ...)` both receive `nextTab`.
- Events carry no value. Set one with **Set UI Value** first, and read it in the handler.
- Use names of your own; `click` would look like the player's click.

For **input actions**, list them in the input asset's **Events** instead: each action's keys then send its event to the document
with no Blueprint at all, even in **UI Only** mode, and follow the player's key remapping. See
[More buttons](../input.md#more-buttons) and [chapter 8](08-huds-menus-world.md).

## Setting values efficiently

Each change costs a style update and a layout of the whole document, and, in components, a render of each component that reads the
value. The fewer changes, the cheaper the screen.

1. **Set a value only when it changes.** Keep the last value you sent and compare. This is the single most effective rule.
2. **Round to what the player can see.** A health bar 200 dp wide cannot show more than 200 steps; a speed shown as a whole number
   does not need decimals.
3. **Set values on gameplay events, not on Tick**, where you can: when the player takes damage, picks up an item, or changes
   weapon.
4. **Split values by how often they change.** `ammo` changes with every shot; `weaponName` rarely. Two values are cheaper than one
   structure that holds both, because a change to the structure re-renders everything that reads it.
5. **Keep lists that change often small**, or give the part that changes often a value of its own. When a list value changes,
   every binding inside its `data-for`, or every component that reads it, is evaluated again.

The demo's player controller sends the HUD's compass values this way, in
`Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp`:

```cpp
const auto Send = [&](const TCHAR* Name, double Value) {
	const double* Sent = SentValues.Find(Name);
	if (!Sent || *Sent != Value)
	{
		SentValues.Add(Name, Value);
		Document->SetValue(Name, MakeShared<FJsonValueNumber>(Value));
	}
};
// Rounded, so that the HUD changes only as much as can be seen.
Send(TEXT("heading"), FMath::RoundToDouble(Bearing(GetControlRotation().Yaw) * 10.0) / 10.0);
```

In Blueprint, the same is a variable for the last value sent and a **Branch** on **Not Equal**.

## Patterns

### The data contract

Treat each screen's values and events as an interface, like a function's parameters. Write them down in one place, such as a
comment at the top of the screen's component or markup:

```tsx
/*
 * Values (set by BP_PlayerController):
 *   health: number, 0 to 100
 *   ammo, reserveAmmo, magazineSize: number
 *   items: { name: string; count: number; icon: string }[]
 *   selectedSlot: number, 1 to 5
 * Events (to the game):
 *   useItem: the slot number
 */
```

With that, gameplay and UI programmers can work at the same time: the UI uses `useValue` fallbacks or the inspector's
**Values** panel to try data before the game sends it.

### A setting the game and the player both change

One name for both directions. The game sets `volume` when the menu opens; the slider shows it; moving the slider sends
`sendEvent("volume", value)`, which stores the new value, so the slider shows it, and tells the game to apply it:

```tsx
const volume = useValue("volume", 100);
<input type="range" min={0} max={100} step={5} value={volume}
	onChange={event => sendEvent("volume", Number(event.target.value))} />
```

```cpp
else if (EventName == TEXT("volume"))
{
	SetMasterVolume(Document->GetValue(EventName)->AsNumber() / 100);
}
```

The demo's pause menu does this for volume, subtitles and the player's name.

### Lists with selection

Send the list as a value, and keep the selection where it belongs:

- **In the screen**, if only the screen cares, as with a highlighted row: `useState` in a component, or a value changed by
  `data-event-click` in markup.
- **In the game**, if the game cares, as with the equipped weapon: a value such as `selectedSlot`, set by the game, and an event
  such as `selectSlot` from the screen.

Give list items something stable to identify them, such as a name or id, and use it as the React `key` and in events, rather than
the index, which changes when the list is sorted.

### Confirmation

Keep the question in the screen, and send only the decision:

```tsx
const [confirming, setConfirming] = useState(false);
return confirming
	? <Dialog question={NSLOCTEXT("Menu", "QuitQuestion", "Quit to the title screen?")}
		onYes={() => sendEvent("quit")} onNo={() => setConfirming(false)} />
	: <button onClick={() => setConfirming(true)}>{NSLOCTEXT("Menu", "Quit", "Quit")}</button>;
```

The game only ever sees `quit`, and never has to know about dialogs.

### Notifications

The game keeps a short list, such as the last five messages with a time each, and sets it as a value when it changes. The markup
or component shows it, with a transition or an animation on new items. Removing old messages is the game's job, so it stays
correct when the screen reloads.

### Values before the widget exists

In Blueprint, a widget's values can be set as soon as **Create Widget** returns, before **Add to Viewport**. In C++ with Slate,
create an `FNativeWebUIData`, set values on it, and pass it to `SNativeWebUI` with `.Data(...)`; keep it to keep the values when the
widget is created again. Give it to one widget at a time.

Previous: [6. Ways to build a screen](06-building-screens.md) · [Getting started](README.md) · Next: [8. HUDs, menus and screens in the world](08-huds-menus-world.md)
