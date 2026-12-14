# Getting started

These chapters take someone new to Native Web UI from installing the plugin to building and shipping screens with confidence.
They explain how the system works and why, compare the ways of building a screen and moving data, and say what performs best.

They explain and recommend. The reference pages have every detail:

- The [guide](../guide.md) covers every feature.
- The [style guide](../styles.md) lists the stylesheet properties that work.
- [Input](../input.md) covers the mouse, keyboard, gamepad and menus.
- [Performance](../performance.md) has the benchmark and how to measure your own screens.
- The [architecture notes](../architecture.md) explain the design decisions inside the plugin.

## Chapters

| Chapter | Covers |
|---|---|
| 1. [Introduction](01-introduction.md) | What the plugin is, what it suits, what it does not, and the words these chapters use |
| 2. [Installation](02-installation.md) | Requirements, installing, CommonUI, Node.js, setting up a text editor, and a tour of the demo |
| 3. [A first screen](03-first-screen.md) | A health panel in markup, step by step, and then the same panel as a React component |
| 4. [How it works](04-how-it-works.md) | The pieces, one frame from input to screen, when things take effect, threads, memory and lifetime |
| 5. [Project structure](05-project-structure.md) | Where files go, paths, what to commit, packaging, C++ modules, and the plugin's own layout |
| 6. [Ways to build a screen](06-building-screens.md) | Markup with data binding, element functions, plain JavaScript and React components, compared |
| 7. [Data and events](07-data-and-events.md) | Values, types, structures and lists, events both ways, forms, and patterns that work |
| 8. [HUDs, menus and screens in the world](08-huds-menus-world.md) | Focus, input modes, navigation, the input asset, CommonUI, and widget components |
| 9. [Styling](09-styling.md) | A theme, sizes, layout, states, movement, fonts, images, SVG and materials |
| 10. [Performance](10-performance.md) | What things cost, with numbers, the approaches ranked, and how to keep screens cheap |
| 11. [Best practices](11-best-practices.md) | A checklist for structure, data, markup, components, input, translation and shipping |
| 12. [Debugging and shipping](12-debugging-and-shipping.md) | Live reload, the inspector, logs, common problems, translation and packaging |

## Reading paths

- **Everyone:** chapters 1 to 4. They take about half an hour and explain what the rest builds on.
- **UI designers and front-end developers:** then 6, 9 and 11. If you know CSS, read the style guide's
  [If you know CSS](../styles.md#if-you-know-css) table early.
- **Gameplay programmers:** then 5, 7 and 8. Chapter 7 is the interface between your code and the screens.
- **Technical directors and leads:** then 5, 6, 10 and 11, to choose the approach for each kind of screen.
- **Before release:** chapter 12.
