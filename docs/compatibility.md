# Compatibility

This page says what version 1.0 will promise to keep working, and how versions are numbered.

## Before 1.0

Releases before 1.0 are beta. Any of them may change or remove anything on this page; the release notes say what changed and how
to update. 1.0 comes once people outside the project have used the plugin and the API has stayed the same for a while.

## From 1.0

The version number follows [semantic versioning](https://semver.org): `major.minor.patch`.

- A **patch** release fixes bugs.
- A **minor** release adds features. Games and documents that worked with the previous minor release keep working.
- A **major** release may remove or change what this page lists as stable. Its release notes say what changed and how to update.

## What stays stable

Within a major version, these keep their names, meaning and behaviour. New members, parameters with default values, settings and
script functions may be added in minor releases.

### Blueprints and assets

- The **Native Web UI** widget: **Document Path**, **Input**, **On Element Clicked**, **On UI Event**, **Load Document**,
  **Set UI Value**, **Get UI Value**, **Set Element Text**, **Set Element Class**, **Set Element Style**, **Send UI Event** and
  **Set UI Input**.
- The **Native Web UI Input** data asset and its properties, and the plugin's own asset,
  `/NativeWebUI/Input/DA_NativeWebUIInput`.
- The settings in **Project Settings > Plugins > Native Web UI**: **Default Input**, **Script Time Limit** and **Script Memory
  Limit**.
- The **Web UI** file types in the Content Browser, and **Create Widget Blueprint**.

### C++

- The public members of `UNativeWebUIWidget`, `SNativeWebUI` (its Slate arguments and its own functions), `FNativeWebUIData`,
  `UNativeWebUIInputConfig` and `UNativeWebUISettings`, in the `NativeWebUI` module's `Public` folder.
- Not stable: `SNativeWebUI`'s overrides of Slate's event functions, which may be added or removed, and everything in `Private`
  folders and in the other modules.

### Scripts

- The React package `native-web-ui`: `render`, `useValue` and `sendEvent`, and the element properties and events the
  [guide](guide.md#react-components) lists.
- What `native.d.ts` declares for plain JavaScript: the `ui` object, `NSLOCTEXT`, `console`, the timer functions and
  `queueMicrotask`.
- The events the plugin sends: `cancel`, `valuechange`, `languagechange`, and the names in an input asset's **Events** list.
- Values passed between the game and scripts as JSON, and how structure member names are written.

### Markup and stylesheets

- The path `/NativeWebUI/Base.rcss`. New rules may be added to it in minor releases, for elements or properties it did not style.
  Its existing rules only change in major releases, since a change alters how documents look.
- Paths that start with `/Game/`, `/Engine/` or a plugin's name, as the [guide](guide.md#paths) describes.
- The properties and values that the [style guide](styles.md) lists as working. The plugin promises these, not everything RmlUi
  can do. Layout that the style guide does not describe may change when RmlUi is updated, in any release.
- `NSLOCTEXT` in markup, and data binding with `{{ }}` and `data-` attributes, as the guide describes them.

### Console

- The command `NativeWebUI.Inspector` and the console variable `NativeWebUI.VirtualKeyboard`.

## What may change in any release

- How documents look to the pixel: anti-aliasing, text rendering, and fixes to layout or drawing that make documents match the
  style guide or browsers more closely.
- The inspector's window and what it shows.
- The versions of RmlUi, QuickJS-ng, Preact and the build tools that the plugin includes. A new version that changes something
  on this page counts as that kind of change.
- Log messages and their wording.
- Defaults, such as the script limits, as long as a project's own settings keep their values.

## Deprecation

Something stable is removed in two steps. First, a minor release marks it as deprecated: C++ with `UE_DEPRECATED`, Blueprint
nodes with the **DeprecatedFunction** flag, and the rest in the docs and the release notes, each naming what to use instead.
The next major release can then remove it.

## Unreal Engine versions

Each release supports the newest Unreal Engine version: 5.8 for now. Supporting a new engine version is a minor release, and
the release notes of the release before say when support for an older one ends. Older versions may be added later if people
need them; each one needs its own builds and test runs.

## Platforms

Releases are built and tested on Windows, and the plugin's modules build only for Win64: `PlatformAllowList` in
`NativeWebUI.uplugin` lists it alone. The code is written for every platform Unreal supports, but macOS, Linux, consoles and
mobile devices are untested. To try another platform, add it to each module's `PlatformAllowList`. A platform becomes supported
once its tests run for each release.

## Upgrading from 0.1

Version 0.2 renamed these, so that 1.0 starts with consistent names:

| 0.1 | 0.2 | What to do |
|---|---|---|
| Project setting **Input Config** | **Default Input** | Nothing: the old setting is still read until the settings are saved again |
| Widget property **Input** (C++ `InputConfig`) | C++ `Input` | Nothing in Blueprints and assets. In C++, use `Input` |
| `UNativeWebUISettings` in `NativeWebUIInputConfig.h` | In `NativeWebUISettings.h` | Include `NativeWebUISettings.h` |
| `SNativeWebUI::SetElementText(Id, FString)` | Takes `FText`, as the Blueprint node does | Pass `FText`, for example `FText::FromString(Text)` |
| `SNativeWebUI::LoadFont` | `NativeWebUI::LoadFont` in `NativeWebUIFonts.h` | Include `NativeWebUIFonts.h` and call the new name |
