# Architecture

```
React (planned) -> QuickJS (planned) -> RmlUi elements, layout and styles -> Slate -> screen
```

| Part | Location | Job |
|---|---|---|
| `SNativeWebUI` | `Plugins/NativeWebUI/Source/NativeWebUI` | Slate widget: one document, its input and its element API |
| `UNativeWebUIWidget` | same | UMG and Blueprint wrapper |
| `FNativeWebUIRenderer` | same, private | Turns RmlUi triangles into Slate custom vertices |
| `FNativeWebUIMesh` | same, private | Smooths curved outlines, since Slate draws without multisampling |
| `FNativeWebUIData` | same, private | Named values shown by markup, kept as JSON |
| `FNativeWebUIRuntime` | same, private | Starts and stops RmlUi; files, fonts, clipboard, logging |
| `RmlUiLibrary` | `Plugins/NativeWebUI/Source/RmlUiLibrary` | Unmodified RmlUi source, compiled by Unreal's build tool |
| `NativeWebUIContentBrowser` | `Plugins/NativeWebUI/Source/NativeWebUIContentBrowser` | Editor only: lists markup and stylesheets in the Content Browser, and creates Widget Blueprints from markup |
| `NativeWebUIDemo` | `Source/NativeWebUIDemo` | Demo game and its end-to-end test |

## Decisions

- **RmlUi owns the document tree.** React will update RmlUi elements directly. A second tree would only need syncing.
- **RmlUi is compiled from source.** No prebuilt libraries to maintain for each platform.
- **RmlUi types stay out of public headers.** It can be upgraded or replaced without breaking users.
- **Gameplay data reaches markup as named JSON values.** One Blueprint node accepts any type, RmlUi's data binding shows it,
  and React can receive the same values later.
- **Slate custom vertices come first.** They clip, layer and fade like any other widget. Their cost is that geometry is
  copied every frame, and effects that need render targets are not possible. An RHI renderer can replace
  `FNativeWebUIRenderer` later.
- **Colours are converted to straight alpha.** RmlUi outputs premultiplied sRGB; Slate expects straight sRGB.
- **QuickJS-ng is the planned JavaScript engine.** It is small and needs no JIT, which consoles and iOS forbid. Animations
  should therefore run in stylesheets rather than JavaScript.

## Roadmap

1. Native panel, layout, input and UMG widget. Done.
2. React proof of concept: QuickJS-ng, `react-reconciler`, and one component with state.
3. Gradients, shadows and rounded clipping through an RHI renderer.
4. Text: Unreal localisation, IME, right-to-left and fallback fonts.
5. Live reload, TypeScript types and a documented CSS subset.
