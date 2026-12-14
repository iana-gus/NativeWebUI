# 9. Styling

Previous: [8. HUDs, menus and screens in the world](08-huds-menus-world.md) · [Getting started](README.md) · Next: [10. Performance](10-performance.md)

Stylesheets look like CSS and support most of what game interfaces need. This chapter is about using them well: how to organise
styles, the habits that avoid surprises, and how the visual features fit together. The [style guide](../styles.md) lists every
property, with examples.

## Before you start: the differences that matter

If you know CSS, read the style guide's [If you know CSS](../styles.md#if-you-know-css) table first. The ones that catch most
people out:

| In CSS | Here |
|---|---|
| `background: linear-gradient(...)` | `decorator: linear-gradient(...)` |
| `background-image: url(icon.png)` | `decorator: image(icon.png)` |
| `border: 1px solid #fff` | `border: 1dp #fff` (borders are always solid) |
| `rgba(0, 0, 0, 0.5)` | `#00000080`. A plain alpha number goes up to 255 |
| `transition: opacity 200ms ease` | `transition: opacity 0.2s cubic-out` |
| `font-family: Title, sans-serif` | `font-family: Title`. A list makes the text disappear |
| `text-shadow: ...` | `font-effect: shadow(1dp 1dp #000)` |
| `display: grid` | Not available; use flexbox |

An invalid line is skipped, and a `LogNativeWebUI` warning names it. When a style has no effect, look in the Output Log first.

## Organising styles

### Three layers

Link stylesheets in this order in every document:

```html
<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>      <!-- 1. Defaults: blocks, headings, selectable buttons -->
<link type="text/rcss" href="/Game/UI/Common/Theme.rcss"/>   <!-- 2. Your theme: colours, fonts, shared classes -->
<link type="text/rcss" href="Inventory.rcss"/>                 <!-- 3. This screen only -->
```

1. **`Base.rcss`** is required in practice. RmlUi gives elements no styles of their own; without it, `div` is inline, headings
   have no size, scrollbars cover their content, and buttons cannot be selected with the gamepad.
2. **A theme** holds what every screen shares. There is no `@import`, so each document links it.
3. **The screen's own stylesheet** holds its layout.

Later rules win, as in CSS, so a screen can override the theme.

### Variables

Keep colours and sizes in variables in the theme, so that one change restyles every screen:

```css
/* Theme.rcss */
body {
	--accent: #ffb547;
	--text: #ece6da;
	--text-dim: #8f887c;
	--panel: #10151fe0;
	--danger: #e53935;
	font-family: Body; font-size: 18dp; color: var(--text);
}
.panel { background-color: var(--panel); border-radius: 8dp; padding: 16dp; }
.label { font-family: Display; text-transform: uppercase; letter-spacing: 2dp; color: var(--text-dim); }
```

```css
/* Inventory.rcss */
.slot.selected { border: 2dp var(--accent); }
```

### Classes, not inline styles

Decide looks in stylesheets, and switch them with classes: `data-class-low` in markup, `className` in components, **Set Element
Class** from Blueprint. Then the stylesheet is the one place that says how things look, transitions play when the class changes,
and live reload shows changes at once. Keep `style` and `data-style-*` for values that really are data, such as a bar's width or
a marker's position.

## Sizes

| Unit | Use for |
|---|---|
| `dp` | Almost everything. Follows Unreal's DPI scaling, so 1080p and 4K look the same |
| `%` | Parts of the parent: bar fills, columns |
| `vw`, `vh` | Parts of the widget: full-screen overlays, safe-area margins |
| `em`, `rem` | Spacing that should follow the text size |
| `px` | Physical pixels. Rarely right; hairlines at a fixed size |

Every size except `0` needs a unit, also in components: `style={{ width: "10dp" }}`, not `width: 10`. `width` excludes padding
and borders unless you set `box-sizing: border-box`, which is easier for buttons and panels.

DPI scaling follows **Project Settings > Engine > User Interface > DPI Curve**, as UMG does. Design at the resolution your curve
treats as scale 1, often 1080p, and check the smallest and largest screens you support.

## Layout

Use **flexbox** for rows and columns, and **absolute positions** for the corners and edges of a HUD:

```css
/* A row of item slots, centred at the bottom. */
#items { position: absolute; bottom: 32dp; left: 0; right: 0; display: flex; justify-content: center; gap: 8dp; }

/* A two-column settings row. */
.setting { display: flex; align-items: center; gap: 16dp; }
.setting-label { flex: 1; }

/* Centred on the screen. */
.dialog { position: absolute; left: 50%; top: 50%; transform: translate(-50%, -50%); }
```

- `justify-content` and `align-items` take `flex-start` and `flex-end`, not `start` and `end`.
- `gap` works in flexbox.
- `@media (max-width: 1000px)` and `(orientation: portrait)` adapt a layout to the widget's size.
- Scrolling lists use `overflow: auto` and a fixed or flexible height; `Base.rcss` styles their scrollbars.

## States and interaction

| Selector | Use for |
|---|---|
| `:hover` | The mouse is over it |
| `:active` | It is being pressed |
| `:focus-visible` | The keyboard or gamepad selected it. **Style this for every selectable element** |
| `:focus` | Selected by any means, including a click |
| `:checked`, `:disabled` | Form controls and disabled buttons |
| `.selected`, `.low` and other classes | States the game or a component decides |

A common pattern styles hover and keyboard selection the same way:

```css
button { color: var(--text-dim); transition: color transform 0.12s cubic-out; }
button:hover, button:focus-visible { color: #ffffff; transform: translateX(10dp); }
button:active { color: var(--accent); }
button:disabled { opacity: 0.4; }
```

Form controls (`input type="range"`, `select`, checkboxes, `progress`) are invisible until styled, and are made of named parts
such as `sliderbar` and `selectbox`. The style guide's [Form controls and scrolling](../styles.md#form-controls-and-scrolling)
shows each, and `Content/UI/PauseMenu/PauseMenu.rcss` styles a slider, a checkbox and a text field.

## Movement

Animate in stylesheets, never with script timers: transitions and animations run inside RmlUi, in C++.

- **Transitions** play when a class or state changes a value. List the properties, then the time in seconds and an easing:
  `transition: background-color transform 0.15s cubic-out`.
- **Animations** play by themselves: `animation: pulse 0.6s sine-in-out infinite alternate`, with `@keyframes`.
- Easings are `linear`, `quadratic`, `cubic`, `quartic`, `quintic`, `sine`, `circular`, `exponential`, `back`, `bounce` or
  `elastic`, followed by `-in`, `-out` or `-in-out`. A wrong name, such as `ease`, gives no warning in an animation, and nothing
  moves.
- **Animate `transform` and `opacity`** where you can, rather than `width`, `height` or positions, which lay the document out
  again on every frame.
- **Endless animations cost every frame**, because the document must be drawn again. Use them for things that need attention, such
  as a low-health warning, and stop them when the state ends, by removing the class.

Components start a transition by changing a class. To act when it ends, listen through a ref:
`ref.current.addEventListener("transitionend", ...)`.

## Text and fonts

- **Roboto** is built in, as regular, bold, italic and bold italic, also as `sans-serif`.
- **Your own fonts** load with `@font-face`, one rule per weight and style, from TrueType or OpenType files:

  ```css
  @font-face { font-family: Display; src: /Game/UI/Common/Fonts/Display.ttf; }
  @font-face { font-family: Display; src: /Game/UI/Common/Fonts/Display-Bold.ttf; font-weight: bold; }
  ```

  Put them in the theme, so every screen has them. Unreal's own fonts are in `/Engine/Slate/Fonts/`.
- **One name per `font-family`.**
- **Effects:** `font-effect: shadow(...)`, `outline(...)` and `glow(...)` keep text readable over a busy scene. The demo's HUD gives
  `body` a soft shadow.
- **Long text:** `text-overflow: ellipsis` with `white-space: nowrap` and `overflow: hidden`.
- **Languages:** characters a font lacks, such as Chinese, Japanese, Korean and Thai, come from Unreal's fallback fonts.
  Right-to-left languages are not supported yet.

## Colour, depth and effects

| Feature | Write | Notes |
|---|---|---|
| Gradients | `decorator: linear-gradient(to right, #2f6fed, #8a3ffc)` | Also `radial-`, `conic-` and `repeating-`; up to 16 colours |
| Shadows | `box-shadow: 0dp 4dp 16dp #000000a0` | Elements with a shadow can be at most about 4,000 pixels wide or high |
| Rounded corners | `border-radius: 12dp` | With `overflow: hidden`, content is clipped to them. Blur and materials follow them |
| Filters | `filter: grayscale(1) brightness(0.6)` | `blur`, `brightness`, `contrast`, `drop-shadow`, `grayscale`, `hue-rotate`, `invert`, `opacity`, `saturate`, `sepia` |
| Masks | `mask-image: linear-gradient(to right, #000000 60%, #00000000)` | Fade an edge; hide where the mask is transparent |
| Glass | `background-color: #ffffff20; backdrop-filter: blur(8dp)` | Blurs the game behind, through Slate's own blur |

Effects cost GPU time over the area they cover, and `backdrop-filter` blurs the game every frame. Use large blurs sparingly; see
[chapter 10](10-performance.md).

## Images

| Kind | Write | Good for |
|---|---|---|
| Image file | `decorator: image(icon.png contain)` or `<img src="icon.png"/>` | Quick work; PNG, JPEG, TGA, BMP |
| Texture asset | `decorator: image(/Game/UI/Textures/T_Portrait cover)` | Shipping: compression, mipmaps, **Nearest** filtering for pixel art |
| Nine-slice frame | `@spritesheet` and `decorator: ninepatch(...)` | Frames and buttons that stretch without stretching corners |
| SVG | `<svg src="icon.svg"/>` or `decorator: svg(icon.svg)` | Icons that stay sharp at every size; `image-color` recolours white icons |
| Unreal material | `decorator: material(/Game/UI/M_Frame)` | Animated noise, scan lines, shimmer, anything the material editor can make |

Prefer **texture assets** for large images you ship, and **SVG** for icons. Textures and materials named only in stylesheets must be
listed for cooking; see [chapter 5](05-project-structure.md#packaging).

### Materials

A material with **Material Domain** **User Interface** fills an element:

```css
button:focus-visible { decorator: material(/Game/UI/PauseMenu/M_MenuHighlight animated); }
```

- Add `animated` if the material changes over time, as with a **Time** node; otherwise it is drawn once.
- Attributes named `material-<parameter>` set parameters: `material-glow="0.5"`, or `data-attr-material-glow="shield / 100"` from a
  value. Blueprint has **Set Element Material Parameter** and **Set Element Material Color**.
- The material appears one frame after its element, and costs nothing after it is drawn unless it is animated.

The demo's pause menu draws a band of light behind the selected button this way.

## Checking your work

- **The inspector** shows each element's box and where every style comes from, with the file, line and selector, and lets you try
  changes live. See [chapter 12](12-debugging-and-shipping.md#the-inspector).
- **Test at several sizes:** resize the Play in Editor window, or the designer's preview, and check the DPI curve's extremes.
- **Test with a gamepad:** every selectable element needs a visible `:focus-visible` style.

Previous: [8. HUDs, menus and screens in the world](08-huds-menus-world.md) · [Getting started](README.md) · Next: [10. Performance](10-performance.md)
