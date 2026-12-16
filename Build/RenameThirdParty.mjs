// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT
//
// Renames the third-party files whose names have hyphens, as Fab allows only letters, digits and underscores in file names:
// node Build/RenameThirdParty.mjs
// Each hyphen becomes an underscore, and the #include lines that name a renamed file change to match. Nothing else changes.
// Run it after copying a new version of a library into Plugins/NativeWebUI/Source/ThirdParty. Running it again changes nothing.

import { readdirSync, readFileSync, renameSync, writeFileSync } from "node:fs";
import { basename, dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

const thirdParty = join(dirname(fileURLToPath(import.meta.url)), "..", "Plugins", "NativeWebUI", "Source", "ThirdParty");
const files = readdirSync(thirdParty, { withFileTypes: true, recursive: true })
	.filter(entry => entry.isFile())
	.map(entry => join(entry.parentPath, entry.name));

const renamed = new Map();
for (const file of files) {
	const name = basename(file);
	if (name.includes("-")) {
		const newName = name.replaceAll("-", "_");
		renameSync(file, join(dirname(file), newName));
		renamed.set(name, newName);
		console.log(`${name} -> ${newName}`);
	}
}

// Only quoted includes name the libraries' own files; <...> includes are system headers. Latin-1 keeps every byte as it was.
const finalFiles = files.map(file => join(dirname(file), basename(file).replaceAll("-", "_")));
const finalNames = new Set(finalFiles.map(file => basename(file)));
const sources = /\.(c|cc|cpp|h|hpp|inl)$/i;
let changedFiles = 0;
for (const file of finalFiles.filter(file => sources.test(file))) {
	const text = readFileSync(file, "latin1");
	const changed = text.replace(/(#\s*include\s*")([^"]*)(")/g, (line, start, path, end) => {
		const name = basename(path);
		const newName = name.replaceAll("-", "_");
		return name !== newName && finalNames.has(newName) ? `${start}${path.slice(0, path.length - name.length)}${newName}${end}` : line;
	});
	if (changed !== text) {
		writeFileSync(file, changed, "latin1");
		changedFiles++;
	}
}
console.log(`Renamed ${renamed.size} files and changed the includes in ${changedFiles}.`);
