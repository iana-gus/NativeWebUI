# Architecture

```
React components (rendered by Preact) -> QuickJS -> RmlUi elements, layout and styles -> GPU texture -> Slate -> screen
```

| Part | Location | Job |
|---|---|---|
| `SNativeWebUI` | `Plugins/NativeWebUI/Source/NativeWebUI` | Slate widget: one document, its input and its element API. Touch goes to RmlUi's touch input, which clicks on a tap and scrolls on a drag |
| `UNativeWebUIWidget` | same | UMG and Blueprint wrapper |
| `UNativeWebUIInputConfig`, `UNativeWebUISettings` | same | Data asset of the Enhanced Input actions for navigation, accept, back and named events, with a mapping context, and the project settings (`NativeWebUISettings.h`), whose **Default Input** chooses one for the game. `UNativeWebUIInputSubsystem`, a private local player subsystem, adds the mapping context to each player and makes the actions' keys, as Enhanced Input maps them, the player's Slate navigation config, and updates it when Enhanced Input rebuilds the player's mappings |
| Input assets | `Plugins/NativeWebUI/Content/Input` | The default input asset `DA_NativeWebUIInput`, its actions `IA_UI*` and its mapping context `IMC_NativeWebUI` |
| `FNativeWebUIRenderer` | same, private | Records what RmlUi draws and gives Slate the finished texture |
| `FNativeWebUIMesh` | same, private | Smooths curved and diagonal outlines, so that most documents need no multisampling |
| `FNativeWebUICanvas` | `Plugins/NativeWebUI/Source/NativeWebUIRendering` | Draws a recording on the render thread, with multisampled layers and clip masks for a document with slanted edges. Its shaders are in `Plugins/NativeWebUI/Shaders` |
| `FNativeWebUIData` | `Plugins/NativeWebUI/Source/NativeWebUI` | Named values shown by markup, kept as JSON. Its RmlUi side, `FNativeWebUIBinding`, is private |
| `FNativeWebUIRuntime` | same, private | Starts and stops RmlUi; files, fonts, translation, clipboard, logging |
| `FNativeWebUITextInput` | same, private | Connects the focused text field to Unreal's input method system (IME) and to the platform's on-screen keyboard |
| `FNativeWebUIDocument` | same, private | Runs the scripts linked from a document |
| `FNativeWebUIScript` | same, private | JavaScript for one document: elements, events, timers and logging |
| `FNativeWebUIInspector`, `SNativeWebUIInspector` | same, private | The element inspector, left out of Shipping builds: a list of every widget's view, the highlight drawn over the selected element, picking, and the Slate panel that shows elements, styles, values and each view's log. Its tab is listed in the editor's Tools > Instrumentation > Debug, and the console command `NativeWebUI.Inspector` opens it in games too |
| `native-web-ui` | `Plugins/NativeWebUI/React` | TypeScript package that lets React components, rendered by Preact, create and change RmlUi elements |
| `QuickJSLibrary` | `Plugins/NativeWebUI/Source/ThirdParty/QuickJSLibrary` | QuickJS-ng source, unchanged but for file names without hyphens (see its `README.md`) |
| `RmlUiLibrary` | `Plugins/NativeWebUI/Source/ThirdParty/RmlUiLibrary` | Unmodified RmlUi source with its SVG plugin, and LunaSVG and PlutoVG, which draw SVG; compiled by Unreal's build tool. PlutoVG's file names have no hyphens (see its `README.md`) |
| `NativeWebUIContentBrowser` | `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: lists and creates markup, stylesheets, React components and scripts in the Content Browser, reloads them when saved, and creates Widget Blueprints from markup. Also adds the input asset chosen in Project Settings to the cook, which runs as a commandlet |
| `UNativeWebUIActionRouter`, `TNativeWebUIAnalogCursor` | `Plugins/NativeWebUICommonUI` | Optional plugin for games that use CommonUI. CommonUI makes its action router in place of its own; the router's analog cursor leaves the gamepad's accept button to a focused document, instead of clicking the middle of the widget. The router steps aside for a game's own router, which can make the cursor itself |
| `NativeWebUIDemo` | `Source/NativeWebUIDemo` | Demo game and its end-to-end test. Its pause key is the Enhanced Input action `Content/Input/IA_Pause` |

## Decisions

- **RmlUi owns the document tree.** React updates RmlUi elements directly. A second tree would only need syncing.
- **RmlUi is compiled from source.** No prebuilt libraries to maintain for each platform.
- **RmlUi types stay out of public headers.** It can be upgraded or replaced without breaking users.
- **Gameplay data reaches markup as named JSON values.** One Blueprint node accepts any type, RmlUi's data binding shows it,
  and React reads the same values with `useValue`.
- **Script events wait for the widget's next tick.** No script is running by then, so a handler can safely close the widget.
- **The selection is reported at the widget's next tick too.** A listener notes RmlUi's `focus` and `blur` events and what caused
  them, and the widget reads the selection once the call into RmlUi that changed it returns, so a change made in several steps is
  one report. Waiting also reaches handlers bound after the widget is created, with the selection that its document makes as it
  loads. The mouse is reported only for real moves, compared with its last position, since Slate also sends moves while the mouse
  rests.
- **`nav-adjust` is a style property, not an attribute.** It sits beside RmlUi's `nav-left` and `nav-right`, works from classes,
  and is not inherited. The widget's listener on the document takes left and right before RmlUi's own navigation, which runs after
  every listener, and reports them at once, as clicks are. Every way of navigating, keys, D-pad and stick, reaches the document as an
  arrow key, so it repeats as navigation does. Text fields are skipped, and sliders take the keys before the document's listeners.
- **Each document is drawn to a texture, which Slate shows like any image.** Gradients, shadows and rounded clipping need
  shaders and layers of their own, while clipping, fading and rotating the widget stay Slate's job. The cost is a texture
  as large as the widget.
- **A document is only recorded and drawn again when something in it changes.** Recording costs time on the game thread, so the
  view notes what may change the picture: input, loading, scripts, element changes, values, a new size or density, a new font, a
  language change, the text input method, and the times RmlUi asks to be updated for animations, transitions, the caret and
  scrolling. A change is also recorded on the next frame, as a script that changes the document during an update is laid out by the
  next one. The renderer also records again when the size or a texture changes, and then compares a hash of everything that would
  be drawn with the last one, so a recording that comes out the same draws nothing. Anything new that can change the picture must
  mark the view changed (`FNativeWebUIRuntime::MarkChanged` or `FNativeWebUIOutput::bChanged`) and, if it is not in the
  vertices, be added to the hash. `NativeWebUI.RecordEveryFrame 1` turns the skipping off to check for a missed change.
- **Documents are drawn in premultiplied sRGB.** Browsers blend in sRGB. The finished texture has straight alpha, as Slate expects.
- **Only documents with slanted edges are multisampled.** RmlUi does not smooth edges. `FNativeWebUIMesh` fades curved and
  diagonal outlines over a pixel in each mesh's own space, which is enough for most documents and costs nothing. A transform that
  turns edges away from the axes (a rotation, skew or perspective other than by right angles) is applied after that, so the
  renderer then draws the whole recording with multisampled layers and clip masks, set by **Slanted Edge Anti-Aliasing**. Each is
  resolved when it is read, by a filter, a mask, a saved layer or the finished texture, and its RDG memory is reused afterwards.
  Fading such outlines in screen space instead would leave seams where two meshes meet, such as a background and its border.
- **The font engine loads each font file once.** RmlUi 6.3 reads freed memory when a variable font with named instances is
  declared again (fixed upstream in RmlUi `821cbd2`, not yet released), so `FNativeWebUIRuntime` gives RmlUi's own font engine the
  font's bytes, kept for as long as RmlUi runs, and skips declarations it has already loaded.
- **Shaders have their own module.** Unreal needs it before the engine starts, which is too early for the rest of the plugin.
- **`backdrop-filter: blur()` also blurs the game, with Slate's own background blur.** RmlUi only sees the document, so when the
  renderer records, it lists the elements whose backdrop filter blurs, and every paint adds a Slate post-process blur for each
  one below the document's texture. The blur reads whatever Slate drew before the widget, so it needs no access to the game's
  scene. Slate rounds its corners in the downsampled texture, so the radius is divided by the downsampling.
- **`decorator: material()` draws Unreal materials with Slate.** A user-interface material needs Slate's shaders, so for each
  element Slate draws an image of a dynamic material instance into a render target with `FWidgetRenderer`, which the document
  then shows as a texture. Slate cannot draw while it paints another widget, as it does in a widget component, so a core ticker
  draws the materials once a frame, outside painting: animated ones every frame, others when new or when their `material-`
  attributes change, and only for documents painted in the last frames. The renderer counts each drawing in the texture, so
  that the next paint records again. A new material therefore appears one frame after its element. In the editor, Slate compiles
  some shaders when it first draws a material, so a material is drawn every frame until its shaders are complete.
- **Box shadows are corrected while recording.** RmlUi clips a shadow before blurring it, which leaves it too faint.
- **QuickJS-ng is the JavaScript engine.** It is small and needs no JIT, which consoles and iOS forbid. Animations
  should therefore run in stylesheets rather than JavaScript.
- **Components are written for React and rendered by Preact.** Components import from `react` as usual; the build and the
  TypeScript settings point that at Preact's compatibility layer. In the packaged benchmark, Preact took a fifth to a quarter less
  game-thread time than React per frame (`react-50` 2.3 ms instead of 2.8, `react-2` 0.39 instead of 0.51), half as long to start
  (6 to 7 ms instead of 12 to 13) and 0.95 MB of script memory instead of 1.6, since an interpreter runs all of React's larger
  code. `native-web-ui` gives Preact the few parts of a
  browser's DOM it uses, over RmlUi's elements, and keeps a copy of the tree so that Preact can walk siblings. The compatibility
  layer's hook that rewrites every element's properties on every render cost a further 0.5 ms in `react-50`; the package
  replaces it with one that only does the work for components, and makes those changes in its elements instead. React was used
  until version 0.2. Values that change every frame are still better shown with markup data binding, which costs no script.
- **Scripts have a time and a memory limit.** QuickJS's interrupt handler stops JavaScript that runs longer than the time limit
  since the game last called into it, so an endless loop costs one long frame instead of the game. Each document's engine has its
  own memory limit. The engine measures its stack from where each call enters JavaScript, since that depth differs between calls.
  The limits are project settings, in `UNativeWebUISettings`.
- **Each document has its own JavaScript engine.** Documents cannot affect each other, and closing one frees everything. The
  cost is about 6 ms and 1 MB for each document that uses components (desktop PC, Development build). Sharing an engine is
  possible if games need many at once.
- **Translated text is written as `NSLOCTEXT`.** Unreal's own tools find it in markup and components, so no custom ones are needed.
- **A language change only reloads markup that contains translated text.** Otherwise scripts receive `languagechange`, so React
  keeps its state.
- **Menu keys come from Enhanced Input.** The input asset names actions, not keys, and the plugin asks Enhanced Input which keys
  each player has mapped to them. Players' key remapping and the game's own mapping contexts then apply to menus, with no remapping
  system of the plugin's own. The keys become Slate's navigation config, because Slate, not Enhanced Input, delivers keys to
  focused widgets, including in **UI Only** mode where input actions do not run. The actions' triggers and modifiers are therefore
  ignored. The UI's actions do not consume input, so they never hide a game mapping of the same key.
- **CommonUI support is a separate plugin.** A module of the main plugin would make every game load CommonUI, and Unreal does
  not look for a plugin inside another plugin's folder. The demo turns it on, so it is built and tested, but keeps Unreal's own game
  viewport client; the tests run a second time with CommonUI's.
- **The inspector is a Slate window, not RmlUi's debugger.** RmlUi's debugger draws inside the inspected context, so it would be
  confined to the widget's texture, cover the UI, and could not be clicked in a HUD that ignores the mouse. The Slate window works
  for widgets of any size, in the editor and in Development games. Its highlight is drawn by Slate over the widget, so the
  document is not recorded again. Picking ignores `pointer-events` and finds the innermost visible element itself.
- **Packaged games are tested.** `Build/TestPackaged.bat` packages a Shipping game and runs every test in a packaged Development
  game, reading files from `.pak` and IoStore containers. The Shipping game cannot run tests, so it is only built and cooked.
- **Scripts are built ahead of time.** Node.js is only a development tool. The built files are committed, so the project runs
  without it.

## Roadmap

1. Native panel, layout, input and UMG widget. Done.
2. React proof of concept: QuickJS-ng, `react-reconciler`, and one component with state. Done, including gameplay data and events.
3. Gradients, shadows and rounded clipping through an RHI renderer. Done.
4. Text: Unreal localisation, IME and fallback fonts are done. Right-to-left languages need text shaping, which RmlUi's font engine lacks.
5. A [documented CSS subset](styles.md), live reload and TypeScript types. Done.
