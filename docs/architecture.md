# Architecture

```
React -> QuickJS -> RmlUi elements, layout and styles -> GPU texture -> Slate -> screen
```

| Part | Location | Job |
|---|---|---|
| `SNativeWebUI` | `Plugins/NativeWebUI/Source/NativeWebUI` | Slate widget: one document, its input and its element API |
| `UNativeWebUIWidget` | same | UMG and Blueprint wrapper |
| `UNativeWebUIInputConfig`, `UNativeWebUISettings` | same | Data asset of the Enhanced Input actions for navigation, accept, back and named events, with a mapping context, and the project setting that chooses one. `UNativeWebUIInputSubsystem`, a private local player subsystem, adds the mapping context to each player and makes the actions' keys, as Enhanced Input maps them, the player's Slate navigation config. The editor module adds the project's asset to the cook |
| `FNativeWebUIRenderer` | same, private | Records what RmlUi draws and gives Slate the finished texture |
| `FNativeWebUIMesh` | same, private | Smooths curved outlines, since documents are drawn without multisampling |
| `FNativeWebUICanvas` | `Plugins/NativeWebUI/Source/NativeWebUIRendering` | Draws a recording on the render thread. Its shaders are in `Plugins/NativeWebUI/Shaders` |
| `FNativeWebUIData` | `Plugins/NativeWebUI/Source/NativeWebUI` | Named values shown by markup, kept as JSON. Its RmlUi side, `FNativeWebUIBinding`, is private |
| `FNativeWebUIRuntime` | same, private | Starts and stops RmlUi; files, fonts, translation, clipboard, logging |
| `FNativeWebUITextInput` | same, private | Connects the focused text field to Unreal's input method system (IME) |
| `FNativeWebUIDocument` | same, private | Runs the scripts linked from a document |
| `FNativeWebUIScript` | same, private | JavaScript for one document: elements, events, timers and logging |
| `native-web-ui` | `Plugins/NativeWebUI/React` | TypeScript package that lets React create and change RmlUi elements |
| `QuickJSLibrary` | `Plugins/NativeWebUI/Source/QuickJSLibrary` | Unmodified QuickJS-ng source |
| `RmlUiLibrary` | `Plugins/NativeWebUI/Source/RmlUiLibrary` | Unmodified RmlUi source, compiled by Unreal's build tool |
| `NativeWebUIContentBrowser` | `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: lists and creates markup, stylesheets, React components and scripts in the Content Browser, reloads them when saved, and creates Widget Blueprints from markup |
| `NativeWebUIDemo` | `Source/NativeWebUIDemo` | Demo game and its end-to-end test |

## Decisions

- **RmlUi owns the document tree.** React updates RmlUi elements directly. A second tree would only need syncing.
- **RmlUi is compiled from source.** No prebuilt libraries to maintain for each platform.
- **RmlUi types stay out of public headers.** It can be upgraded or replaced without breaking users.
- **Gameplay data reaches markup as named JSON values.** One Blueprint node accepts any type, RmlUi's data binding shows it,
  and React reads the same values with `useValue`.
- **Script events wait for the widget's next tick.** No script is running by then, so a handler can safely close the widget.
- **Each document is drawn to a texture, which Slate shows like any image.** Gradients, shadows and rounded clipping need
  shaders and layers of their own, while clipping, fading and rotating the widget stay Slate's job. The cost is a texture
  as large as the widget.
- **A document is only drawn again when something in it changes.** The renderer compares a hash of everything that would be drawn
  with the last one. Anything new that affects the picture must be added to that hash, or the screen will show an old picture.
- **Documents are drawn in premultiplied sRGB.** Browsers blend in sRGB. The finished texture has straight alpha, as Slate expects.
- **Shaders have their own module.** Unreal needs it before the engine starts, which is too early for the rest of the plugin.
- **Box shadows are corrected while recording.** RmlUi clips a shadow before blurring it, which leaves it too faint.
- **QuickJS-ng is the JavaScript engine.** It is small and needs no JIT, which consoles and iOS forbid. Animations
  should therefore run in stylesheets rather than JavaScript.
- **Each document has its own JavaScript engine.** Documents cannot affect each other, and closing one frees everything. The
  cost is about 8 ms and 1.4 MB for each document that uses React (desktop PC, Development build). Sharing an engine is
  possible if games need many at once.
- **Translated text is written as `NSLOCTEXT`.** Unreal's own tools find it in markup and components, so no custom ones are needed.
- **A language change only reloads markup that contains translated text.** Otherwise scripts receive `languagechange`, so React
  keeps its state.
- **Scripts are built ahead of time.** Node.js is only a development tool. The built files are committed, so the project runs
  without it.

## Roadmap

1. Native panel, layout, input and UMG widget. Done.
2. React proof of concept: QuickJS-ng, `react-reconciler`, and one component with state. Done, including gameplay data and events.
3. Gradients, shadows and rounded clipping through an RHI renderer. Done.
4. Text: Unreal localisation, IME and fallback fonts are done. Right-to-left languages need text shaping, which RmlUi's font engine lacks.
5. A [documented CSS subset](styles.md), live reload and TypeScript types. Done.
