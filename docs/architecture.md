# Architecture

```
React -> QuickJS -> RmlUi elements, layout and styles -> Slate -> screen
```

| Part | Location | Job |
|---|---|---|
| `SNativeWebUI` | `Plugins/NativeWebUI/Source/NativeWebUI` | Slate widget: one document, its input and its element API |
| `UNativeWebUIWidget` | same | UMG and Blueprint wrapper |
| `FNativeWebUIRenderer` | same, private | Turns RmlUi triangles into Slate custom vertices |
| `FNativeWebUIMesh` | same, private | Smooths curved outlines, since Slate draws without multisampling |
| `FNativeWebUIData` | same, private | Named values shown by markup, kept as JSON |
| `FNativeWebUIRuntime` | same, private | Starts and stops RmlUi; files, fonts, clipboard, logging |
| `FNativeWebUIDocument` | same, private | Runs the scripts linked from a document |
| `FNativeWebUIScript` | same, private | JavaScript for one document: elements, events, timers and logging |
| `native-web-ui` | `Plugins/NativeWebUI/React` | TypeScript package that lets React create and change RmlUi elements |
| `QuickJSLibrary` | `Plugins/NativeWebUI/Source/QuickJSLibrary` | Unmodified QuickJS-ng source |
| `RmlUiLibrary` | `Plugins/NativeWebUI/Source/RmlUiLibrary` | Unmodified RmlUi source, compiled by Unreal's build tool |
| `NativeWebUIContentBrowser` | `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: lists markup and stylesheets in the Content Browser, and creates Widget Blueprints from markup |
| `NativeWebUIDemo` | `Source/NativeWebUIDemo` | Demo game and its end-to-end test |

## Decisions

- **RmlUi owns the document tree.** React updates RmlUi elements directly. A second tree would only need syncing.
- **RmlUi is compiled from source.** No prebuilt libraries to maintain for each platform.
- **RmlUi types stay out of public headers.** It can be upgraded or replaced without breaking users.
- **Gameplay data reaches markup as named JSON values.** One Blueprint node accepts any type, RmlUi's data binding shows it,
  and React reads the same values with `useValue`.
- **Script events wait for the widget's next tick.** No script is running by then, so a handler can safely close the widget.
- **Slate custom vertices come first.** They clip, layer and fade like any other widget. Their cost is that geometry is
  copied every frame, and effects that need render targets are not possible. An RHI renderer can replace
  `FNativeWebUIRenderer` later.
- **Colours are converted to straight alpha.** RmlUi outputs premultiplied sRGB; Slate expects straight sRGB.
- **QuickJS-ng is the JavaScript engine.** It is small and needs no JIT, which consoles and iOS forbid. Animations
  should therefore run in stylesheets rather than JavaScript.
- **Each document has its own JavaScript engine.** Documents cannot affect each other, and closing one frees everything. The
  cost is about 8 ms and 1.4 MB for each document that uses React (desktop PC, Development build). Sharing an engine is
  possible if games need many at once.
- **Scripts are built ahead of time.** Node.js is only a development tool. The built files are committed, so the project runs
  without it.

## Roadmap

1. Native panel, layout, input and UMG widget. Done.
2. React proof of concept: QuickJS-ng, `react-reconciler`, and one component with state. Done, including gameplay data and events.
3. Gradients, shadows and rounded clipping through an RHI renderer.
4. Text: Unreal localisation, IME, right-to-left and fallback fonts.
5. Live reload, TypeScript types and a documented CSS subset.
