# Performance

What the plugin costs, how to measure it, and how to keep screens cheap. The numbers come from the built-in benchmark, which
anyone can run again on their own computer.

1. [What costs what](#what-costs-what)
2. [Benchmark](#benchmark)
3. [Measuring your own screens](#measuring-your-own-screens)

## What costs what

- **A screen that does not change costs almost nothing.** The widget only records what the document draws after something that
  may change it: a value, input, a script, an element changed from Blueprint, a new size, or an animation. Otherwise Slate shows
  the finished texture again. In the benchmark, a HUD of about 750 elements that does not change costs about 0.02 ms of the game
  thread per frame, and a list of 1,000 rows about 0.06 ms. Moving the mouse only counts when it moves onto another element.
- **A change lays out the whole document again.** RmlUi, which lays out documents, has no way to lay out only the part that
  changed, and fixed sizes do not help: in the benchmark, layout is about two thirds of the update when values change. A number
  that changes every frame therefore costs more in a large document than in a small one. Something that changes every frame, such
  as a timer, can be shown in a small widget of its own, so that the rest of the HUD is only laid out when it changes.
- **Anything that moves is drawn every frame**: animations, transitions, a value that changes every frame, or a blinking text
  cursor. Recording takes about 0.1 ms of the game thread for a few hundred elements, and preparing the GPU work about 0.15 ms of
  the render thread. Avoid endless animations on screens that are always visible.
- **Each widget has a texture as large as itself.** A full-screen widget at 4K holds about 33 MB.
- **Rotated, skewed and 3D-turned elements** make their document draw with multisampling, set by **Slanted Edge Anti-Aliasing**
  in the project settings. Only frames that draw the document again pay. At 1920 by 1080 pixels, on the computer in
  [Results](#results), a HUD with a turning icon took no measurable extra GPU time at 4x and 0.05 ms at 8x, and the `effects`
  scene with a turning element 0.12 ms more at 4x and 0.22 ms at 8x. While it draws, the document needs about 32 MB more GPU
  memory at 4x and 64 MB at 8x, and more for filters and masks; Unreal reuses that memory afterwards. It is four times as much
  at 4K.
- **Blur, shadows and filters** add GPU passes for the area they cover. A large blur, such as `backdrop-filter: blur(20dp)` over
  the whole screen, costs most. The blur of the game behind a `backdrop-filter` runs every frame, even when the document does not
  change, since the game does. The benchmark does not measure GPU time; see [Measuring your own screens](#measuring-your-own-screens).
- **SVG images** are drawn on the game thread's CPU when they appear or their element changes size. Avoid animating the width or
  height of an SVG image; animate `transform: scale()` instead, which reuses the drawn texture.
- **An animated material** (`decorator: material(... animated)`) makes Slate draw the material into its texture every frame, and
  the document be recorded and drawn again, as an animation does. A material that is not animated costs nothing after it is
  drawn once.
- **Each document with React components** takes about 6 to 7 ms and 1 MB to start on a desktop PC. Plain markup needs no
  JavaScript engine at all, and starts in 1 to 3 ms. Keep long-lived screens loaded rather than creating them again.
- **Scripts run on the game thread.** Heavy work in a script delays the frame. One that runs longer than the script time limit, 1
  second by default, is stopped; see [How scripts run](guide.md#how-scripts-run).
- **Components render in an interpreter**, as QuickJS has no JIT. Each component that reads a changed value renders again. In the
  benchmark, 50 rows that each show a number and a bar cost about 0.4 ms per frame as components when 2 values change every frame,
  and about 2.3 ms when all 50 do. The same rows written in markup with `{{value}}` and `data-style-width` cost about 0.23 and 0.34 ms,
  since they run no script. Set values only when they change, keep the components that read often-changing values small, and show
  values that change every frame, such as a timer or ammo, with markup.

## Benchmark

`NativeWebUI.Benchmark` draws fixed scenes in a widget of 1920 by 1080 pixels and measures each frame. It is available in the
editor and in Development games, and is left out of Shipping. Open the console and run:

```
NativeWebUI.Benchmark            Every scene, 300 frames each
NativeWebUI.Benchmark react-50   One scene
NativeWebUI.Benchmark all 1000   Every scene, 1000 frames each
```

The game stops while it runs, for a few seconds. To run it when a game starts, separate commands with commas:
`-ExecCmds="NativeWebUI.Benchmark, Quit"`. Each run writes the results to the log and to
`Saved/NativeWebUI/Benchmarks/Benchmark-<date>.json`, with the engine version, build, processor, graphics card and graphics API.

| Scene | What it shows |
|---|---|
| `static` | A HUD of 20 panels and about 750 elements that does not change |
| `markup-2` | 50 rows of a number and a bar in markup with `{{value}}`; 2 values change every frame |
| `markup-50` | The same rows; all 50 values change every frame |
| `react-2` | The same 50 rows in React with `useValue`; 2 values change every frame |
| `react-50` | The same rows in React; all 50 values change every frame |
| `list` | A scrolling list of 1,000 rows made with `data-for` that does not change |
| `effects` | 24 cards with shadows and gradients under a blurred glass panel; a glow moves under the glass every frame |

For each scene it reports:

- **Game**: the game thread's time per frame, as the median and the 99th percentile. It is the time to set the scene's values,
  update the document (styles, layout and scripts) and paint it, and is shown again split into **update** and **paint**.
- **Render thread**: the average time per frame to prepare the GPU work, which only happens when the drawing changed.
- **Recorded**: how many frames recorded the document again. A scene that does not change records none.
- **Start**: the game thread's time to load the document, run its scripts and draw it for the first time.

It does not measure memory, since the rest of the game allocates and frees memory at the same time; use Unreal Insights' memory
trace or `memreport` for that.

The widget is drawn offscreen, and each frame waits for the render thread so its work is counted in the frame that caused it. The
times leave out the GPU and Slate's own drawing, which are the same for any texture of that size.

### Results

A packaged Development game made with Unreal Engine 5.8.4, on Windows with D3D12. AMD Ryzen 9 9900X, NVIDIA GeForce RTX 5060.
300 frames per scene. Times are in milliseconds; running with `-game` from the editor gives the same within a few percent.

| Scene | Game (median) | Game (99th percentile) | Update | Paint | Render thread | Start |
|---|---|---|---|---|---|---|
| `static` | 0.022 | 0.058 | 0.020 | 0.002 | 0 | 5.1 |
| `markup-2` | 0.23 | 0.32 | 0.14 | 0.092 | 0.17 | 1.3 |
| `markup-50` | 0.34 | 0.49 | 0.22 | 0.12 | 0.15 | 1.3 |
| `react-2` | 0.39 | 0.53 | 0.27 | 0.11 | 0.16 | 5.8 |
| `react-50` | 2.3 | 2.8 | 2.2 | 0.14 | 0.16 | 6.8 |
| `list` | 0.061 | 0.11 | 0.060 | 0.001 | 0 | 19.6 |
| `effects` | 0.056 | 0.10 | 0.014 | 0.042 | 0.16 | 0.5 |

### Changing the benchmark

The scenes are in `Plugins/NativeWebUI/Source/NativeWebUI/Private/NativeWebUIBenchmark.cpp`, with their styles in
`Plugins/NativeWebUI/Content/Benchmark/Benchmark.rcss`. The React scenes run `Content/Benchmark/Values.js`, built from
`Values.tsx` next to it. After changing `Values.tsx`, build it again from a project whose React tools are set up, such as this
repository, with:

```
node Plugins/NativeWebUI/React/Build.mjs . benchmark
```

The automation test `NativeWebUI.Benchmark` runs every scene for a few frames. It checks that each scene shows its values, that the
scenes that do not change are not recorded again, and that none takes longer than 50 ms per frame. That limit only catches large
regressions; compare the benchmark's results to find smaller ones.

## Measuring your own screens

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
