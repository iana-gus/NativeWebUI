# 11. Best practices

Previous: [10. Performance](10-performance.md) · [Getting started](README.md) · Next: [12. Debugging and shipping](12-debugging-and-shipping.md)

A checklist of what the earlier chapters recommend, with the reason for each. Use it when starting a project, and when reviewing a
screen.

## Project and structure

| Do | Why |
|---|---|
| Keep one folder per screen: markup, stylesheet, component, built script, Widget Blueprint | A screen moves, is reviewed and is deleted as one |
| Keep a shared theme stylesheet with variables for colours, fonts and common classes | One change restyles every screen |
| Decide the folder layout early | Moving a file does not update the paths that refer to it |
| Commit the built `.js` beside each component, and `package.json`, `package-lock.json` and `tsconfig.json`; never `node_modules` | The game and the packaged build run the `.js`; others can set up React from the rest |
| Never edit a built `.js` by hand | Saving the component replaces it |
| Fix type errors at once | While any component has a type error, none is built |
| Compile before committing and before packaging | Compiling builds every component |

## Choosing the approach

| Do | Why |
|---|---|
| Start with markup and data binding | It is the cheapest to run and to start, and needs no build step |
| Move a screen to React when it has pages, tabs, dialogs, sorting or state of its own | Components keep such screens readable |
| Show values that change every frame with markup, in a small widget if the screen is large | Markup changes cost no script, and a small document lays out quickly |
| Use markup for widgets that appear many times, such as name plates | Each document with scripts has its own JavaScript engine |
| Keep pop-ups and pages of one menu in the menu's own document | Focus and the Back key stay in one place |

## Data and events

| Do | Why |
|---|---|
| Write each screen's values and events down in one place | Gameplay and UI work can proceed at the same time, against the same names |
| Set a value only when it changes, rounded to what the player can see | Every change costs a layout; setting the same value still counts as a change |
| Prefer one value per thing that changes on its own | A structure changes, and re-renders, as a whole |
| Set values used in styles in **On Initialized** | They then exist when the document loads, with no warning |
| Use values and `data-class-*` rather than **Set Element Text** and **Set Element Style** for anything lasting | Values survive reloads and language changes; element changes do not |
| Name events by what happened: `buy`, `resume` | Clear handlers; no clash with values |
| Never name an event after a value the game sets, unless it is meant to change it | Sending an event stores its value under its name |
| Close or replace a widget from **On UI Event**, not from inside a script | **On UI Event** runs when no script is running |
| Give list items a stable id, and use it as React's `key` and in events | Indexes change when lists are sorted or filtered |

## Markup and styles

| Do | Why |
|---|---|
| Link `Base.rcss` first in every document | RmlUi has no default styles; without it, layout and gamepad selection break |
| Use `dp` for sizes | It follows DPI scaling |
| Give `font-family` one name, and load fonts with `@font-face` in the theme | A list of names makes text disappear |
| Change looks with classes, and keep `style` for real data such as widths | The stylesheet stays the one place that decides looks, and transitions play |
| Animate in stylesheets, with `transform` and `opacity` where possible | No script runs, and no layout is needed |
| Avoid endless animations on screens that are always visible | They draw the document every frame |
| Use large blurs sparingly | `backdrop-filter` blurs the game every frame |
| Close every tag, and write `&lt;` and `&amp;` | Markup is XML |
| Give an element an `id` only if the game or a script needs it, and make ids meaningful | Ids are the game's handles on the screen |
| Give `body` `pointer-events: none` in HUDs, and `auto` to what is clickable | Clicks on empty screen reach the game |

## Components and scripts

| Do | Why |
|---|---|
| Read each value in the component that shows it | Only components that read a changed value render again |
| Keep components that read often-changing values small | Each render runs in an interpreter |
| Use `useMemo` for sorting and filtering, and keep constants outside components | Work is not repeated on every render |
| Call `NSLOCTEXT` inside components, not in constants or `memo` components | Text then changes with the language |
| Import a screen's components into one file that calls `render` | One copy of Preact per document |
| Use only packages that do not need a browser | There is no `window`, `document`, `fetch` or `localStorage` |
| Keep heavy work in the game | Scripts run on the game thread, and are stopped after the time limit |
| Give every menu page an element with `autoFocus` | The gamepad needs a starting point |

## Input

| Do | Why |
|---|---|
| Focus the Native Web UI widget itself, not the Widget Blueprint | Keys and gamepad buttons go to the focused widget |
| Set a menu's **Navigation** to **Stop** | Otherwise the arrows and D-pad leave the menu at its edges |
| Style `:focus-visible` on everything selectable | Players with a gamepad must see the selection |
| Use the input asset for menu keys, and its **Events** for extra buttons | Key remapping applies, and events work in **UI Only** mode |
| Turn off **Consume Input** on UI actions in your own mapping context | They then never hide a game mapping of the same key |
| Handle `cancel` on every page and dialog | Back must always work |
| Test with a mouse, a keyboard and a gamepad, and Escape outside Play in Editor | In Play in Editor, Escape stops the session |

## Translation

| Do | Why |
|---|---|
| Write text as `NSLOCTEXT("Namespace", "Key", "Text")`, with three plain strings | Unreal's gatherer reads the files without running them |
| Add the UI folder and `rml` and `tsx` to the Localization Dashboard's **Gather from Text Files** | Otherwise the text is not gathered |
| Keep text out of attributes in markup | `NSLOCTEXT` works between tags, not in attributes such as `placeholder` |
| Allow for longer text | Translations are often a third longer than English |
| Plan for right-to-left languages separately | They are not supported yet |

## Shipping

| Do | Why |
|---|---|
| Add the UI folder to **Additional Non-Asset Directories to Package** | The cooker does not find plain files |
| Add folders of textures and materials named by path to **Additional Asset Directories to Cook** | Nothing else refers to them |
| Test the packaged game, not only the editor | Missing files only show there |
| Measure on your lowest target hardware with Unreal Insights | The benchmark numbers are from a fast desktop PC |

Previous: [10. Performance](10-performance.md) · [Getting started](README.md) · Next: [12. Debugging and shipping](12-debugging-and-shipping.md)
