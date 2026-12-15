# RmlUi 6.3

`Include/` and `Source/` are unmodified copies from https://github.com/mikke89/RmlUi at tag `6.3`
(commit `ba95ffe8bfb6370efb2cdcca927eaad4710c5413`): the core library and the SVG plugin, without CMake files.

To upgrade, replace both folders with the new tag and update `RMLUI_VERSION` in `RmlUiLibrary.Build.cs`.
Licences: `LICENSE.txt` and `Include/RmlUi/Core/Containers/LICENSE.txt`.

# LunaSVG 3.5.0 and PlutoVG 1.3.1

`LunaSVG/` holds copies of `include/` and `source/` from https://github.com/sammycage/lunasvg at tag `v3.5.0`
(commit `83c58df8103dc7dca423dfd824992af94d49bed6`), and of `include/` and `source/` from the PlutoVG it bundles in `plutovg/`,
version 1.3.1, without build files, examples and tests. The SVG plugin draws SVG with them.

The only change is in PlutoVG's file names: Fab allows only letters, digits and underscores, so `Build/RenameThirdParty.mjs`
replaces the hyphens in them with underscores, and the `#include` lines that name those files to match.

To upgrade, replace the files with the new tag's, run `node Build/RenameThirdParty.mjs`, and check that RmlUi's SVG plugin
supports that version.
Licences: `LunaSVG/LICENSE` (MIT) and `LunaSVG/plutovg/LICENSE` (MIT). PlutoVG includes parts of FreeType's rasterizer and
stroker, under the FreeType License (`LunaSVG/plutovg/source/FTL.TXT`), and stb_image, stb_image_write and stb_truetype, in
the public domain or under the MIT licence, as each file says at its end.
