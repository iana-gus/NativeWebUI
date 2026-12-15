# Third-party software

Native Web UI is MIT-licensed. It includes, uses or depends on the software below, none of it from the publisher or Epic Games.
Each bundled library is a copy of its source, with its licence beside it in `Source/ThirdParty`. The only change is that hyphens
in PlutoVG's and QuickJS-ng's file names are underscores, with the `#include` lines that name those files changed to match, as
Fab allows only letters, digits and underscores in file names.

## Included in the plugin

| Software | Version | Licence | Where |
|---|---|---|---|
| [RmlUi](https://github.com/mikke89/RmlUi) | 6.3 | MIT | `Source/ThirdParty/RmlUiLibrary` (`LICENSE.txt`, `Include/RmlUi/Core/Containers/LICENSE.txt`) |
| [LunaSVG](https://github.com/sammycage/lunasvg) | 3.5.0 | MIT | `Source/ThirdParty/RmlUiLibrary/LunaSVG` (`LICENSE`) |
| [PlutoVG](https://github.com/sammycage/plutovg) | 1.3.1 | MIT | `Source/ThirdParty/RmlUiLibrary/LunaSVG/plutovg` (`LICENSE`) |
| Parts of [FreeType](https://freetype.org)'s rasterizer and stroker, in PlutoVG | | FreeType License | `Source/ThirdParty/RmlUiLibrary/LunaSVG/plutovg/source/FTL.TXT` |
| [stb_image, stb_image_write, stb_truetype](https://github.com/nothings/stb), in PlutoVG | | Public domain or MIT | The end of each `plutovg_stb_*.h` file |
| [QuickJS-ng](https://github.com/quickjs-ng/quickjs) | 0.18.0 | MIT | `Source/ThirdParty/QuickJSLibrary` (`LICENSE.txt`) |

Portions of this software are copyright © 2000-2014 The FreeType Project (www.freetype.org). All rights reserved.

The source and version of each library are in the `README.md` beside it.

## Downloaded only for React components

These are not included. When a project sets up React components, npm downloads them into that project's `node_modules`, from
the versions that `React/package.json` names. They build components in the editor and are not part of a packaged game, except
for the parts of Preact that each built component contains.

| Software | Version | Licence |
|---|---|---|
| [Preact](https://github.com/preactjs/preact) | 11.3.0 | MIT |
| [TypeScript](https://github.com/microsoft/TypeScript) | 7.0.2 | Apache 2.0 |
| [esbuild](https://github.com/evanw/esbuild) | 0.28.2 | MIT |

Setting up React components also needs [Node.js](https://nodejs.org), which the plugin does not include.

## From Unreal Engine

The plugin links the FreeType library and uses the Enhanced Input and Content Browser File Data Source plugins, all of which ship
with Unreal Engine.
