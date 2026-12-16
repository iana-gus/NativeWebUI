// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT
//
// Builds the React components of a project: node Build.mjs <project folder> [setup | benchmark]
// Runs before each compile (see NativeWebUI.uplugin) and when a component is saved, on Windows, macOS and Linux.
// "setup" first installs the tools with npm. "benchmark" builds the plugin's own benchmark scene instead, with the project's tools;
// see docs/performance.md.

import { spawnSync } from "node:child_process";
import { existsSync, readdirSync, writeFileSync } from "node:fs";
import { createRequire } from "node:module";
import { dirname, isAbsolute, join, relative, resolve, sep } from "node:path";
import { fileURLToPath } from "node:url";

const project = resolve(process.argv[2] ?? ".");
const setUp = process.argv[3] === "setup";
const benchmark = process.argv[3] === "benchmark";
const reactFolder = dirname(fileURLToPath(import.meta.url));

/** Runs npm with Node's own copy when it can be found, as npm on Windows is a batch file that needs a shell. */
function runNpm(args) {
	const node = process.execPath;
	const scripts = [
		process.env.npm_execpath,
		join(dirname(node), "node_modules", "npm", "bin", "npm-cli.js"),
		join(dirname(node), "..", "lib", "node_modules", "npm", "bin", "npm-cli.js"),
	];
	const script = scripts.find(path => path && path.endsWith(".js") && existsSync(path));
	const result = script
		? spawnSync(node, [script, ...args], { cwd: project, encoding: "utf8" })
		: spawnSync("npm", args, { cwd: project, encoding: "utf8", shell: true });
	if (result.status !== 0) {
		process.stdout.write(result.stdout ?? "");
		process.stdout.write(result.stderr ?? "");
		process.stdout.write(result.error ? `${result.error.message}\n` : "");
	}
	return result.status === 0;
}

function findComponents(folder) {
	if (!existsSync(folder)) {
		return [];
	}
	return readdirSync(folder, { withFileTypes: true, recursive: true })
		.filter(entry => entry.isFile() && entry.name.endsWith(".tsx"))
		.map(entry => join(entry.parentPath, entry.name));
}

if (setUp) {
	// Without a package.json, npm would install into a parent folder that has one.
	if (!existsSync(join(project, "package.json"))) {
		writeFileSync(join(project, "package.json"), '{ "private": true }\n');
	}
	if (!existsSync(join(project, "tsconfig.json"))) {
		writeFileSync(join(project, "tsconfig.json"), '{ "extends": "native-web-ui/tsconfig.json", "include": ["Content"] }\n');
	}
	// A relative path keeps package.json the same on every computer. Another drive has none.
	const path = relative(project, reactFolder);
	const from = isAbsolute(path) ? reactFolder : `./${path.split(sep).join("/")}`;
	// npm links a folder instead of copying it. It installs the tools that a linked folder depends on only when the folder is inside the
	// project, as a project plugin is, and Node finds them only there. An engine plugin, as Fab installs, is copied instead.
	const outside = isAbsolute(path) || path === ".." || path.startsWith(`..${sep}`);
	if (!runNpm(["install", "--save-dev", "--loglevel=error", ...(outside ? ["--install-links"] : []), from])) {
		process.exit(1);
	}
}

const content = benchmark ? join(reactFolder, "..", "Content", "Benchmark") : join(project, "Content");
const components = findComponents(content);
if (!existsSync(join(project, "node_modules", "native-web-ui")) || components.length === 0) {
	process.exit(0);
}

// Mistakes in components are shown as warnings, so that they do not stop the C++ build.
const report = text => {
	for (const line of text.split(/\r?\n/)) {
		if (line.trim()) {
			console.log(line.replace("error TS", "warning TS"));
		}
	}
};

// The tools are dependencies of native-web-ui, so npm may have installed them next to it rather than in the project.
const requireTool = createRequire(join(project, "node_modules", "native-web-ui", "package.json"));
// Projects set up before the plugin moved from React to Preact have React's packages instead.
let preact;
try {
	preact = dirname(requireTool.resolve("preact/package.json"));
} catch {
	console.log(`warning: Components now use Preact, which is not installed. Set up again: node "${join(reactFolder, "Build.mjs")}" . setup`);
	process.exit(0);
}
const typeScript = join(dirname(requireTool.resolve("typescript/package.json")), "bin", "tsc");
const check = spawnSync(process.execPath, benchmark ? [typeScript, "-p", join(reactFolder, "tsconfig_benchmark.json")] : [typeScript],
	{ cwd: project, encoding: "utf8" });
report(`${check.stdout ?? ""}${check.stderr ?? ""}`);
if (check.status !== 0) {
	process.exit(0);
}

const esbuild = requireTool("esbuild");
try {
	const result = await esbuild.build({
		entryPoints: components,
		bundle: true,
		minify: true,
		target: "es2023",
		outdir: content,
		outbase: content,
		absWorkingDir: project,
		logLevel: "silent",
		// Components import from "react"; Preact's compatibility layer stands in for it.
		jsx: "automatic",
		jsxImportSource: "preact",
		alias: { react: join(preact, "compat"), "react-dom": join(preact, "compat"), preact },
	});
	report(esbuild.formatMessagesSync(result.warnings, { kind: "warning", color: false }).join(""));
} catch (failure) {
	if (failure.errors) {
		report(esbuild.formatMessagesSync(failure.errors, { kind: "error", color: false }).join(""));
		report(esbuild.formatMessagesSync(failure.warnings ?? [], { kind: "warning", color: false }).join(""));
	} else {
		report(String(failure));
	}
}
process.exit(0);
