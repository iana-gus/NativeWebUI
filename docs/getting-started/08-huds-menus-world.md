# 8. HUDs, menus and screens in the world

Previous: [7. Data and events](07-data-and-events.md) · [Getting started](README.md) · Next: [9. Styling](09-styling.md)

The three kinds of screen differ mostly in input: a HUD lets input pass to the game, a menu takes it, and a screen in the world is
pointed at. This chapter gives a recipe for each and explains the input system behind them. [Input](../input.md) is the full
reference, with every Blueprint node and a complete C++ example.

## How input reaches a document

The widget takes part in Unreal's input like any other widget:

- **The mouse** goes to the widget under the cursor. Hover, press, click, double click, drag and the wheel reach the element under
  the pointer.
- **Keys and gamepad buttons** go to the widget with Unreal's keyboard focus. The document receives the arrows, Tab, Enter, Space,
  Escape and the editing keys, and text fields receive typed text, including from input methods for Chinese, Japanese and Korean.
- **Navigation, Accept and Back** are Slate's, as for every widget. The plugin makes Slate's navigation config from **Enhanced
  Input**: the keys mapped to the [input asset's](#the-input-asset) actions, for each player.
- **Anything the document does not use** continues to the widgets around it, their **On Key Down**, and then the game.

What the document does with them:

| Input | Default keys | In the document |
|---|---|---|
| Navigation | Arrow keys, D-pad, left stick | Selects the nearest element with `nav: auto` in that direction. A selected slider moves instead |
| Accept | Enter, Space, the gamepad's accept button | Clicks the selected element |
| Back | Escape, the gamepad's back button | Sends `cancel` to the selected element; `onCancel` in React |
| Events | None by default | Input actions listed in the input asset's **Events** send named events |

### Focus and input modes

Keys reach the widget with focus, and the player controller's input mode decides whether the game's input actions run too:

| Input mode | Keys and buttons reach | Use for |
|---|---|---|
| **Game Only** | The game only | A HUD that is only looked at |
| **Game and UI** | The focused widget first; what it does not use goes to the game | A HUD with buttons; a menu over a running game |
| **UI Only** | The focused widget and the widgets around it. Input actions do not run, but the input asset's **Events** still reach the document | Menus |

**Focus the Native Web UI widget itself**, not the Widget Blueprint around it. In **Set Input Mode UI Only**, connect the `WebUI`
widget to **In Widget to Focus**. This is the most common reason a menu ignores the keyboard and gamepad.

### Selection

Inside a document, the keyboard and gamepad move a **selection** between elements, as Tab does in a browser:

- `Base.rcss` makes buttons and form fields selectable, with `tab-index: auto; nav: auto`. Give the same to other elements that
  should be.
- `autofocus` in markup, or `autoFocus` in React, selects an element when it appears. **Give every menu page a starting point**;
  otherwise the gamepad does nothing until the mouse is used.
- Style the selection with `:focus-visible`, which applies when the keyboard or gamepad selected the element, not the mouse.
- `nav-up: #id` and the like choose a direction's target yourself, for layouts where "nearest" is not what you want.
- `nav-adjust: horizontal` keeps left and right on an element for the game, for a setting such as *Difficulty: < Normal >*. See
  [Left and right](07-data-and-events.md#left-and-right).

At the edge of the document, the widget's **Navigation** rules decide: **Stop** keeps the selection where it is; **Escape**, the
default, moves Unreal's focus to the next widget in that direction, so a document can sit beside UMG widgets in one menu.

## A HUD

1. Create a Widget Blueprint from the HUD's markup, and show it with **Create Widget** and **Add to Viewport**, for example in your
   HUD class's or player controller's **Begin Play**.
2. Leave the input mode as **Game Only**.
3. Let clicks reach the game:

   ```css
   body { pointer-events: none; }
   button, input, select { pointer-events: auto; }
   ```

4. Keep the HUD loaded for the whole game, and change it with values.

If the player should click the HUD's buttons, switch to **Game and UI** and show the cursor while they do, for example while a
key is held.

Things that are part of a HUD but change every frame, such as a timer, can be a second, small Native Web UI widget in the same
Widget Blueprint; see [chapter 10](10-performance.md).

## A menu

### The steps

1. **The widget:** in the Widget Blueprint, set the `WebUI` widget's **Navigation** to **Stop** in every direction, so that the
   selection stays in the menu.
2. **The markup:** give the first button `autofocus`. Style `:focus-visible`.
3. **Opening:** map a key, such as Escape and the gamepad's menu button, to an input action such as `IA_Menu` in one of your game's
   mapping contexts, and from its **Started** event:
   1. **Create Widget**, or reuse the one you kept, and **Add to Viewport** with a **Z Order** above the HUD.
   2. **Set Input Mode UI Only**, with the `WebUI` widget as **In Widget to Focus**.
   3. **Set Show Mouse Cursor** to true, and **Set Game Paused** to true if the game should stop.
4. **Reacting:** add **On UI Event** for `WebUI`, and switch on the event name: `resume`, `quit`, and so on.
5. **Closing:** **Remove from Parent**, **Set Input Mode Game Only**, hide the cursor, and unpause.

### Closing with Back and with the menu button

While a menu is open in **UI Only** mode, the game's input actions do not run, so `IA_Menu` cannot close it. Two things can:

- **Back** (Escape, the gamepad's back button) sends `cancel`. Handle it on the menu: go back a page, or close on the first page.
- **The menu button**: add `IA_Menu` to your input asset's **Events** with a name such as `toggleMenu`, and close on it. Input
  asset events reach the document in any input mode.

The demo's pause menu does both:

```tsx
<div id="menu" onCancel={() => isInSettings ? close() : sendEvent("resume")} onTogglePause={() => sendEvent("resume")}>
```

In Play in Editor, Escape is the editor's **Stop** key. Test with Shift+Escape, map a second key such as P to the action, or play
in a standalone game. See [Escape in Play in Editor](../input.md#escape-in-play-in-editor).

### Pages, tabs and dialogs

- **Pages** within one menu are best as React state, as in the demo: one document, one focus, and Back handled in one place.
- **Tabs** can switch with the shoulder buttons: map them to two actions, add them to the input asset's **Events** as `nextTab`
  and `previousTab`, and handle `onNextTab` and `onPreviousTab`. RmlUi's own `<tabset>` element also works for simple cases.
- **Dialogs** inside the menu should take the selection when they open, with `autoFocus` on their default button, and handle
  `onCancel` themselves; only the innermost `cancel` handler runs, so the dialog's handler wins over the page's.

### Button prompts

To show "A Select · B Back" with the right glyphs, let the game decide which device is in use and set a value such as
`inputDevice` to `gamepad` or `keyboard`; the markup or component switches images with it. The plugin does not detect the
device itself.

### In C++

[Setting up with C++ only](../input.md#setting-up-with-c-only) has a complete menu: a User Widget that creates the Native Web UI
widget in `RebuildWidget`, sets navigation to **Stop**, focuses it in `NativeConstruct`, restores the game in `NativeDestruct`, and
handles events. The demo's `Source/NativeWebUIDemo/NativeWebUIPauseMenu.cpp` works the same way.

## The input asset

A **Native Web UI Input** data asset names the input actions for **Accept**, **Back**, the four directions, and **Events**, and a
mapping context that maps keys to them. The plugin comes with `/NativeWebUI/Input/DA_NativeWebUIInput`, whose mapping context has
Unreal's usual keys, and uses it until you choose another.

Because the keys come from Enhanced Input:

- The player's own key remapping applies to menus, with no remapping system of the plugin's.
- The game's own actions, such as `IA_Pause`, can be listed in **Events**.
- Keys follow the platform's convention: **Virtual Gamepad Accept** and **Virtual Gamepad Back** are the bottom and right face
  buttons on most platforms, swapped where that is the custom.

Make your own asset when you want other keys, or **Events**:

1. Copy `IMC_NativeWebUI`, or make a mapping context, and map keys to the plugin's actions or your own. Turn off **Consume Input**
   on the UI actions, so they never hide a game mapping of the same key.
2. Create a data asset of type **Native Web UI Input** and fill in the actions, the mapping context, and **Events**.
3. Choose it for the whole game in **Project Settings > Plugins > Native Web UI > Default Input**, or for one widget with its
   **Input** property or **Set UI Input**.

Only the keys of the actions count, not their triggers and modifiers, because Slate delivers keys to focused widgets even in **UI
Only** mode, where Enhanced Input does not run. [Choosing the keys and buttons](../input.md#choosing-the-keys-and-buttons) has every
setting.

## Games that use CommonUI

Install **Native Web UI for CommonUI** (see [chapter 2](02-installation.md#games-that-use-commonui)). Without it, CommonUI turns the
gamepad's accept button into a click at the middle of the focused widget, which for a document is rarely the selected button. With
it, a focused document clicks its selected element, and other widgets keep CommonUI's behaviour.

A Native Web UI widget can live inside a CommonUI activatable widget like any other widget. Focus the Native Web UI widget when the
screen activates, for example by returning it from `NativeGetDesiredFocusTarget`.

## Touch and on-screen keyboards

- A tap clicks; dragging scrolls the element under the finger, with a flick; `:hover` applies while the finger is down. The
  document follows one finger; pinching does nothing.
- On platforms with an on-screen keyboard, selecting a text field shows it. `type="password"` and `inputmode="numeric"`,
  `decimal`, `tel`, `email` or `url` choose its keys, and `placeholder` is shown in it.

These are untested on real devices so far; see [Touch](../guide.md#touch) and [On-screen keyboard](../guide.md#on-screen-keyboard).

## Screens in the world

A terminal, a shop sign, a name plate or a cockpit display uses Unreal's **Widget Component**:

1. Make a Widget Blueprint that holds the Native Web UI widget. A Widget Component needs a Widget Blueprint; it cannot take the
   Native Web UI widget alone.
2. Add a **Widget Component** to the actor, set **Widget Class** to that Blueprint, and set **Draw Size**, such as 800 by 450. The
   document is laid out at that size: `1dp` is one pixel of it. Scale the component to set its size in the world.
3. For the player to point and click, add a **Widget Interaction Component** to the pawn or camera, and call **Press Pointer Key**
   and **Release Pointer Key** with the left mouse button from an input action. Hover, clicks, scripts and **On Element Clicked**
   then work as on screen.

Things to know:

- Each component is a widget with its own document and texture. For many of them, such as name plates over a crowd, keep the
  markup small and avoid scripts.
- Materials and SVG images work. `backdrop-filter` cannot blur the level behind a widget component, which draws into its own
  texture before the level.
- Colours go through the camera's exposure and tone mapping, like other unlit surfaces. If they look washed out in a dark level,
  use a fixed exposure or lower the component's **Tint Color and Opacity**.
- Keyboard and gamepad input through the interaction component is not tested yet.

Previous: [7. Data and events](07-data-and-events.md) · [Getting started](README.md) · Next: [9. Styling](09-styling.md)
