# 4. How it works

Previous: [3. A first screen](03-first-screen.md) · [Getting started](README.md) · Next: [5. Project structure](05-project-structure.md)

You can build screens without this chapter, but it explains why the advice in the later ones works: what costs time, when changes
appear, and what survives a reload. The [architecture notes](../architecture.md) go further, into the plugin's own code.

## The pieces

```mermaid
flowchart LR
    Game([Game code: Blueprint or C++]) -->|Set UI Value| Values[(Values)]
    Game -->|Send UI Event, Set Element ...| Document
    Values --> Document
    subgraph Widget[Native Web UI widget]
        Document[Document: elements, styles, layout - RmlUi]
        Scripts[Scripts and components - QuickJS]
        Document <--> Scripts
    end
    Document -->|On Element Clicked| Game
    Scripts -->|sendEvent, then On UI Event| Game
    Widget -->|texture| Slate[Slate and the screen]
```

### The widget

`UNativeWebUIWidget` is the UMG widget; inside it is `SNativeWebUI`, the Slate widget that does the work. Each widget:

- shows **one document** at a time, chosen by **Document Path** or **Load Document**;
- keeps **its own values**, which the game sets;
- has **its own JavaScript engine**, if the document has scripts;
- draws into **its own texture**, as large as the widget.

Widgets are independent. Two widgets showing the same file are two documents, with two sets of values.

### The document

RmlUi reads the markup into a tree of elements, applies the stylesheets, and lays the tree out to the widget's size. RmlUi owns
this tree: React components and scripts change RmlUi's elements directly, rather than keeping a second tree in JavaScript that
would have to be copied across.

The widget has no size of its own. Like a web page in a window, the document is laid out to whatever size the widget's slot gives
it: the screen for a full-screen widget, a box in a layout, or a Widget Component's **Draw Size**.

### Values

Values are named JSON data: numbers, text, true or false, objects and lists. **Set UI Value** turns any Blueprint variable into
JSON, so one node accepts every type. The document reads them in three ways:

- **Markup data binding** (`{{health}}`, `data-if`, `data-for` ...) is RmlUi's own data binding. It runs in C++, with no script.
- **React** reads them with `useValue`, which renders the component again when its value changes.
- **Plain scripts** read them with `ui.getValue` and hear about changes through a `valuechange` event.

Fields with `data-value` and `data-checked` write values back as the player edits them, and scripts write values by sending
events. [Chapter 7](07-data-and-events.md) covers all of this.

### Scripts and components

Each document with scripts gets its own QuickJS engine. Its scripts share one global scope, run once in order after the document
loads, and then respond to events, timers and value changes. Documents cannot see each other's scripts, and closing a document
frees everything its scripts made.

React components are not run from source. When you save a `.tsx` file, a Node.js tool checks its types and bundles it with
Preact and the plugin's `native-web-ui` package into one `.js` file beside it. The game only runs that `.js` file. The bundle
contains a small layer that gives Preact the parts of a browser's DOM it uses, over RmlUi's elements.

### Rendering

RmlUi does not draw by itself; it tells a renderer what to draw. The plugin's renderer **records** those draw calls on the game
thread, then the **render thread** draws them on the GPU into the widget's texture, with shaders for gradients, shadows, blur,
filters, masks and smooth curved edges. Slate then shows the texture like an image, so Slate's clipping, opacity, transforms and
Z order apply to the widget as to any other.

## One frame

Everything except the GPU work happens on the game thread, inside Slate's tick and paint:

```mermaid
flowchart TD
    Input["1. Input: Slate sends mouse, keys and gamepad to the widget.<br/>Script and React handlers run now."]
    Tick["2. Tick: deliver sendEvent events to On UI Event,<br/>apply changed values, run timers,<br/>update styles and lay out if anything changed"]
    Paint["3. Paint: if anything may have changed the picture,<br/>record what the document draws.<br/>A recording identical to the last draws nothing"]
    Render["4. Render thread: draw a changed recording<br/>into the widget's texture on the GPU"]
    Slate["5. Slate draws the texture with the rest of the UI"]
    Input --> Tick --> Paint --> Render --> Slate
```

### Doing nothing when nothing changes

The widget notes everything that can change the picture: input that reaches the document, values, scripts, element changes,
a new size or DPI scale, a new font or language, and the moments RmlUi asks to be updated for animations, transitions, the text
caret and scrolling. If none of these happened, the widget skips recording, and Slate shows the texture from before. A screen that
does not change therefore costs about 0.02 ms per frame, whatever its size.

When something did happen, the widget records again, then compares a hash of the recording with the last one. If the picture came
out the same, for example a value changed to what it already was, nothing is drawn.

So there are three levels of cost for a frame:

| The frame | Costs |
|---|---|
| Nothing changed | Almost nothing |
| Something changed | Styles, **layout of the whole document**, any scripts, and recording, on the game thread; then GPU work on the render thread if the picture changed |
| Something moves every frame | The above, every frame |

RmlUi has no partial layout: a change anywhere lays out the whole document again. That is why [chapter 10](10-performance.md)
suggests a small widget of its own for anything that changes every frame.

## When things take effect

| Action | Takes effect |
|---|---|
| **Set UI Value** | Stored at once. The document shows it on the widget's next tick |
| **Get UI Value** | Reads the stored value at once, including changes a field made this frame |
| The player clicks an element with an id | **On Element Clicked** is called during the click, the same frame |
| A script calls `sendEvent` | Its value is stored, and **On UI Event** is called on the widget's next tick, when no script is running |
| **Send UI Event** | Script handlers run at once, before the function returns, which returns whether one received it |
| **Set Element Text**, **Class**, **Style**, material parameters | The element changes at once; it is laid out on the next tick |
| **Load Document** | The new document loads at once; values are kept |

**On UI Event** waits for the next tick on purpose. When it runs, no script is running, so the handler can safely remove the
widget, load another document or change anything else.

## Threads

- **Game thread:** input, values, scripts, styles, layout and recording. Scripts therefore delay the frame; heavy work belongs in
  the game.
- **Render thread:** preparing and issuing the GPU work for recordings that changed.
- **GPU:** drawing into the texture, and blurring the game behind `backdrop-filter`.

RmlUi keeps global state, so every document shares the game thread. There is no separate UI thread.

## Memory

| What | Size |
|---|---|
| A widget's texture | Its size in pixels × 4 bytes: about 8 MB for full HD, 33 MB at 4K |
| A JavaScript engine with React components | About 1 MB, limited by **Script Memory Limit** (64 MB by default) |
| A document of markup only | No JavaScript engine |
| Fonts | Loaded once and shared by all documents |
| SVG images and materials | A texture per element, as large as the element |

## Lifetime

Knowing what survives what saves surprises:

| Event | Document and script state | Values | Element changes from Blueprint |
|---|---|---|---|
| **Remove from Parent**, then **Add to Viewport** again with the same widget object | Kept | Kept | Kept |
| The widget object is destroyed or garbage-collected | Freed | Freed | Freed |
| **Load Document** | Replaced: scripts start over | Kept | Lost |
| Live reload, when you save a file in the editor | Reloaded: scripts start over, React loses its state | Kept | Lost |
| A language change, for a document whose markup contains `NSLOCTEXT` | Reloaded | Kept | Lost |
| A language change, for other documents | Kept: scripts receive `languagechange`, React renders again | Kept | Kept |

Values belong to the widget, not to the document, so they survive every reload. That is why values and classes driven by values
are better than **Set Element Text** and **Set Element Style** for anything that must last.

In C++, an `SNativeWebUI` keeps its own values unless you give it an `FNativeWebUIData` that you keep, which lets values exist
before the widget does and survive it.

## Safety limits for scripts

Scripts cannot freeze or exhaust the game:

- **Script Time Limit**, 1 second by default: JavaScript that runs longer at once, such as an endless loop, is stopped with an
  error. The game loses one long frame. The document's other handlers and timers keep working.
- **Script Memory Limit**, 64 MB by default, per document. A script that needs more stops with `out of memory`.
- Recursion that goes too deep throws a `RangeError`, which scripts can catch.

Both limits are in **Project Settings > Plugins > Native Web UI**; 0 removes one.

Previous: [3. A first screen](03-first-screen.md) · [Getting started](README.md) · Next: [5. Project structure](05-project-structure.md)
