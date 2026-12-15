# QuickJS-ng 0.18.0

`Include/` and `Source/` are copies from https://github.com/quickjs-ng/quickjs at tag `v0.18.0`
(commit `d7215b0ad3fc2c562e8317fd9bca058fd4863804`), engine only, without its command line tools and OS library.

The only change is in file names: Fab allows only letters, digits and underscores, so `Build/RenameThirdParty.mjs` replaces
the hyphens in them with underscores, and the `#include` lines that name those files to match.

To upgrade, replace the files in both folders with those from the new tag, then run `node Build/RenameThirdParty.mjs`. Licence: `LICENSE.txt` (MIT).
