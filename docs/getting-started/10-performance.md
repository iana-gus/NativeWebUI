# 10. Performance

Previous: [9. Styling](09-styling.md) · [Getting started](README.md) · Next: [11. Best practices](11-best-practices.md)

The short version: **a screen that does not change is almost free, and the cost of a screen is the cost of its changes.** Show
values that change every frame with markup, set values only when they change, keep components small, and keep screens loaded.
This chapter explains why, with numbers, and how to measure your own screens. [Performance](../performance.md) has the full
benchmark.

## Where the time goes

[Chapter 4](04-how-it-works.md#one-frame) described the frame. Its costs, on the game thread unless noted:

| Step | Runs when | Grows with |
|---|---|---|
| Applying values | A value was set | The number of bindings and components that read it |
| Scripts and components | An event, a timer, or a value a component reads | The JavaScript that runs; components that render again |
| Styles | Anything changed | Elements whose classes or states changed |
| **Layout** | Anything changed | **The size of the whole document**: RmlUi has no partial layout |
| Recording | Anything may have changed the picture | Elements drawn |
| Render thread | The recording differs from the last | Elements drawn |
| GPU | The recording differs; `backdrop-filter` every frame | The area of blurs, shadows and filters; the widget's size |
| Slate | Every frame | One textured quad per widget, plus a blur per `backdrop-filter` |

In the benchmark, layout is about two thirds of the update when values change. That is why the size of a document that changes
every frame matters, and why something that changes every frame is best in a small widget of its own.

## The numbers

The built-in benchmark, in a packaged Development game on a desktop PC (AMD Ryzen 9 9900X, NVIDIA GeForce RTX 5060), with a
widget of 1920 by 1080 pixels. Milliseconds of the game thread per frame, median:

| Scene | Per frame | Start |
|---|---|---|
| A HUD of 20 panels, about 750 elements, that does not change | 0.022 | 5.1 |
| A list of 1,000 rows made with `data-for`, not changing | 0.061 | 19.6 |
| 24 cards with shadows and gradients under a blurred glass panel, a glow moving every frame | 0.056 | 0.5 |
| 50 rows of a number and a bar in markup, 2 values changing every frame | 0.23 | 1.3 |
| The same, all 50 values changing every frame | 0.34 | 1.3 |
| The same 50 rows as React components with `useValue`, 2 values changing every frame | 0.39 | 5.8 |
| The same as components, all 50 values changing every frame | 2.3 | 6.8 |

The render thread adds about 0.15 ms in frames where the picture changed. The GPU time depends on the widget's size and the area of
its effects, which the benchmark does not measure.

How to read them:

- **Static screens cost nothing worth counting**, even large ones. A full HUD that does not change is a fiftieth of a millisecond.
- **Markup changes cost a few tenths of a millisecond**, and grow slowly with how many values change, because the layout is the
  same whichever values change.
- **Components cost little when few change** and the most of any approach when many change every frame, because each one renders
  in an interpreter.
- **Start-up** is 1 to 3 ms for markup and about 6 to 7 ms for a document with components, which needs 1 MB for its JavaScript
  engine. A long `data-for` list starts slower, since every row is created.

A typical game at 60 frames per second has 16.7 ms per frame. A HUD that changes every frame in markup costs about 2% of that; the
same HUD as 50 components all changing every frame, about 14%.

## The approaches, ranked

From cheapest to most expensive for a screen that changes:

1. **Nothing changes.** Slate shows the texture from before.
2. **Markup data binding and Blueprint element functions.** No script. A change costs styles, layout and recording.
3. **Plain JavaScript.** The same, plus the script's own work in an interpreter.
4. **React components.** The same, plus rendering each component that reads a changed value.

And for starting:

1. **Markup**: 1 to 3 ms, no JavaScript engine.
2. **Plain JavaScript**: a JavaScript engine, without Preact.
3. **Components**: about 6 to 7 ms and 1 MB.

## Rules of thumb

### Values

- **Set a value only when it changes.** Setting a value always marks it changed, even to the same value. Compare with the last
  value you sent.
- **Round to what the player can see.** The demo sends the compass heading to a tenth of a degree and the distance in whole metres.
- **Set values on gameplay events** rather than on Tick, where the game has an event.
- **One value per thing that changes on its own.** A structure that holds ammo and the weapon's name changes, and re-renders, as a
  whole whenever the ammo does.

### Documents

- **Show values that change every frame with markup**, not components: timers, speedometers, ammo during automatic fire,
  positions of markers.
- **Put them in a small widget of their own** if the rest of the screen is large, so that only the small document is laid out
  every frame. A Widget Blueprint can hold several Native Web UI widgets.
- **Hide parts with `data-if`** rather than `data-visible` or `visibility: hidden` when they are hidden for long: elements removed
  by `data-if` are not laid out.
- **Long lists:** a `data-for` over 1,000 rows costs little once built, but takes about 20 ms to start. Page or filter very long
  lists.

### Components

- **Read each value in the component that shows it.** An `Ammo` component that reads `ammo` renders alone; a `HUD` component that
  reads every value renders everything on every change.
- **Keep components that read often-changing values small**, and pass them nothing that changes with every render of their
  parent.
- **`memo`** stops a component from rendering again when its parent does and its props are the same. Do not wrap components that
  show translated text in it; they would keep the old language.
- **Do work once.** `useMemo` for sorting and filtering; keep constants outside components.
- **Several components on one screen belong in one script**: import them into one file that calls `render`, so that the document
  has one copy of Preact.

### Movement and effects

- **Anything that moves is drawn every frame**: animations, transitions while they play, a blinking text caret, and a value that
  changes every frame. Recording costs about 0.1 ms for a few hundred elements, and the render thread about 0.15 ms.
- **Avoid endless animations on screens that are always visible.** Animate warnings while they matter, then remove the class.
- **Animate `transform` and `opacity`** rather than sizes and positions, and SVG images with `transform: scale()` rather than their
  width and height, which draws them again on the CPU.
- **Large blurs cost the most GPU time.** `backdrop-filter` blurs the game behind it every frame, even when the document does not
  change. Keep blurred areas small, or use a darkened panel instead.
- **Animated materials** draw every frame; materials without `animated` are drawn once.

### Widgets

- **Each widget has a texture as large as itself**: about 8 MB at full HD and 33 MB at 4K for a full-screen widget. A small
  widget, such as a 400 by 100 dp counter, costs little; many full-screen widgets add up.
- **Keep screens that open often loaded**, such as the pause menu: keep the widget object and add it to the viewport again, or
  collapse it. Creating it again costs the start-up time each time.
- **Collapsed widgets cost nothing**: Slate neither ticks nor paints them.
- **Each document with scripts has its own JavaScript engine.** Many small widgets with components, such as name plates, each pay
  6 to 7 ms and 1 MB; use markup for them.

## Measuring your own screens

### The benchmark

Run `NativeWebUI.Benchmark` in the console of the editor or a Development game to see the scenes above on your own hardware. It
writes results to the log and to `Saved/NativeWebUI/Benchmarks`. See [Benchmark](../performance.md#benchmark).

### Unreal Insights

1. Start the game with `-trace=cpu,frame`, or run `Trace.Start` in its console.
2. Use the screens as a player would, then stop the trace (`Trace.Stop`) or quit.
3. Open the `.utrace` file in Unreal Insights. In **Timing Insights**, type `NativeWebUI` in the **Timers** filter.

| Timer | What it measures |
|---|---|
| `NativeWebUI.Tick` | All of one widget's work in Slate's tick, including the three below |
| `NativeWebUI.OnUIEvent` | Your **On UI Event** handlers |
| `NativeWebUI.DataBinding` | Applying values to the document |
| `NativeWebUI.Update` | Styles, layout, scripts and timers |
| `NativeWebUI.Script.Update`, `.Call`, `.Run` | JavaScript: timers and value changes, event handlers, running a script |
| `NativeWebUI.Native.setStyle` and the like | A script's calls into the document |
| `NativeWebUI.Paint`, `NativeWebUI.Record` | Painting, and recording what the document draws |
| `NativeWebUI.RenderThread` | Preparing the GPU work, on the render thread |
| `NativeWebUI.LoadDocument` | Loading a document and running its scripts the first time |

What to look for:

- **`Record` in every frame of a screen that should be still** means something keeps changing: an endless animation, a value set
  every frame, or a caret blinking in a focused text field.
- **`Update` much larger than `DataBinding`** in a frame with a change is layout; the document is large for what changes.
- **`Script.Update` large** means components rendering; check which values they read.

For the GPU, run `ProfileGPU` in a frame where the document changes and look for the `NativeWebUI` passes. See
[Measuring your own screens](../performance.md#measuring-your-own-screens).

### Budgets

Decide a budget per screen early, and check it with Insights on your lowest target hardware. As a starting point for a 60 fps
game: a HUD under 0.5 ms of the game thread in a busy frame, a menu under 1 ms while the player navigates, and no recording at all
while nothing on screen moves.

Previous: [9. Styling](09-styling.md) · [Getting started](README.md) · Next: [11. Best practices](11-best-practices.md)
