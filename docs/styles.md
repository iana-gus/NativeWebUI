# Styles

Stylesheets (`.rcss`) look like CSS, but support only part of it. This guide covers what works. All examples assume that the document links
`Base.rcss`, which gives elements familiar defaults:

```html
<link type="text/rcss" href="/NativeWebUI/Base.rcss"/>
```

If a style has no effect, look for a `LogNativeWebUI` warning in Unreal's Output Log. An invalid line is skipped; the rest still applies.

## If you know CSS

These are the differences you are most likely to run into.

| In CSS | Here |
|---|---|
| `border: 1px solid #fff` | `border: 1dp #fff`. Borders are always solid |
| `border-radius: 50%` | `border-radius: 20dp`. Use half the element's size for a circle |
| `background: linear-gradient(...)` | `decorator: linear-gradient(...)`. `background` only takes a colour |
| `background-image: url(icon.png)` | `decorator: image(icon.png)` |
| `rgba(0, 0, 0, 0.5)` | `#00000080` or `rgba(0, 0, 0, 50%)`. A plain alpha number goes up to 255, so `0.5` is invisible |
| `text-shadow: 1px 1px #000` | `font-effect: shadow(1dp 1dp #000)` |
| `transition: width 200ms ease` | `transition: width 0.2s cubic-out`. Use seconds, and the names under [Movement](#movement) |
| `font-family: Roboto, sans-serif` | `font-family: Roboto`. With a list, the text disappears |
| `justify-content: start` | `justify-content: flex-start`. The same goes for `end` and for `align-items` |
| `opacity: 50%` | `opacity: 0.5` |

Not available:

- **Layout:** `display: grid`, `position: sticky`, `aspect-ratio`, `order`, `calc()`, `min()`, `max()`, `fit-content`
- **Values:** `inherit`, `initial`, `!important`
- **Selectors:** `::before`, `::after`, `:focus-within`, `:is()`, `:has()`
- **Effects:** `outline`
- **Other:** `@import`, `user-select`, `object-fit`

## Sizes

| Unit | Meaning |
|---|---|
| `dp` | Follows Unreal's DPI scaling. Use this for almost everything |
| `%` | Part of the parent's size |
| `vw`, `vh` | Hundredths of the widget's width or height |
| `em`, `rem` | Multiples of the element's or the document's font size |
| `px` | Physical pixels, which look smaller on a 4K screen |

Every size except `0` needs a unit. `width` leaves out padding and borders, unless you set `box-sizing: border-box`.

## Layout

Use flexbox to place things in a row or column:

```css
.toolbar { display: flex; justify-content: space-between; align-items: center; gap: 8dp; }
.toolbar .title { flex: 1; }
```

Use absolute positions for the corners of a HUD. The second rule centres an element on the screen:

```css
.corner { position: absolute; right: 32dp; bottom: 32dp; }
.centre { position: absolute; left: 50%; top: 50%; transform: translate(-50%, -50%); }
```

A document that fills the screen also catches all mouse clicks. For a HUD, let them through, then turn them on again where needed:

```css
body { pointer-events: none; }
button, input, select { pointer-events: auto; }
```

## Colours, gradients and shadows

```css
.card {
	background-color: #10151fe0;
	border: 2dp #ffffff30;
	border-radius: 12dp;
	box-shadow: 0dp 4dp 16dp #000000a0;
}
.banner { decorator: linear-gradient(to right, #2f6fed, #8a3ffc); }
.spot { decorator: radial-gradient(circle at center, #ffffff, #2f6fed); }
.glass { background-color: #ffffff20; backdrop-filter: blur(8dp); }
```

- `#rrggbbaa` sets the transparency with its last two digits.
- `conic-gradient` and the `repeating-` gradients work too. A gradient can have 16 colours.
- `backdrop-filter: blur()` blurs everything behind the element: the parts of the same document, and the game and other widgets
  behind the widget. Its other filters, such as `grayscale()`, only change the parts of the same document. The blur follows the
  element's `border-radius` and fades with its `opacity`. A rotated or scaled element blurs the rectangle around it.
- Blurring the game needs Slate to draw the widget on the screen, on a platform that can read back what it has drawn, as desktop
  PCs and consoles can. Elsewhere, and when Unreal draws the widget into a texture, only the document is blurred.
- An element with a shadow can be at most about 4000 pixels wide or high.

Variables keep colours in one place:

```css
body { --accent: #2f6fed; }
.primary { background-color: var(--accent); }
```

## Images

```css
.icon { width: 64dp; height: 64dp; decorator: image(icon.png contain); }
.portrait { width: 64dp; height: 64dp; decorator: image(/Game/UI/T_Portrait cover); }
```

Image files are found relative to the stylesheet. A path without an extension is an Unreal texture. Besides `contain` and `cover`, there are
`fill` (the default), `scale-none`, `scale-down`, `repeat`, `repeat-x` and `repeat-y`. `image-color` tints an image.

Packaging does not notice textures that are only named in a stylesheet. Add their folder to **Project Settings > Packaging > Additional Asset
Directories to Cook**.

To stretch a frame without stretching its corners, name the whole image and its middle part, then use both:

```css
@spritesheet frame {
	src: frame.png;
	frame-outer: 0px 0px 48px 48px;
	frame-inner: 16px 16px 16px 16px;
}
.frame { decorator: ninepatch(frame-outer, frame-inner); }
```

The four numbers are the position and size within the image.

### SVG

```html
<svg src="icons/map.svg" style="width: 32dp; height: 32dp"/>
<svg style="width: 32dp; height: 32dp" viewBox="0 0 10 10"><circle cx="5" cy="5" r="4" fill="#ffb547"/></svg>
```

```css
.marker { width: 14dp; height: 18dp; decorator: svg(marker.svg); }
.trimmed { decorator: svg(marker.svg crop-to-content); }
```

SVG images are drawn into a texture as large as the element, so they are sharp at every screen size, and drawn again when the
element's size changes. Paths are relative to the document, also in a stylesheet. The image fills the element, so give the element
the image's proportions. `crop-to-content`, as a keyword in the decorator or an attribute of `<svg>`, drops empty space around the
shapes. `image-color` multiplies the image's colours, so a white icon takes any colour. `filter: drop-shadow(...)` follows its
shape, where `box-shadow` would follow the element's box.

In React, use a file: `<svg src="icon.svg"/>`. Shapes written inside `<svg>` only work in markup.

Text in SVG images uses Roboto, whatever font it names. For another font, convert the text to paths in your drawing program.
SVG files are not assets; package them with your other UI files, as [Packaging a game](guide.md#packaging-a-game) describes.

## Unreal materials

An element can be filled with a material whose **Material Domain** is **User Interface**, so effects made in the material editor,
such as animated noise, scan lines or a shimmer, work in documents:

```css
.panel { decorator: material(/Game/UI/M_Frame); }
.shimmer { decorator: material(/Game/UI/M_Shimmer animated); }
```

Add `animated` if the material changes over time, for example with a **Time** node: Unreal cannot tell, and a material without it
is drawn only when it appears, changes size or gets new parameters. The material fills the element's padding box and follows
`border-radius`. Its texture coordinates go from 0 to 1 across the element; it is not stretched as a nine-slice frame.

Attributes named `material-` and a parameter name set the material's parameters. A number sets a scalar parameter. A colour such as
`#ff8800` sets a vector parameter in sRGB, as stylesheets use; three or four numbers set it in linear colour, as the material
editor does. Parameter names are not case-sensitive.

```html
<div class="panel" material-glow="0.5" material-tint="#2f6fed"/>
<div class="panel" data-attr-material-glow="health / 100"/>
```

Scripts set them with `setAttribute("material-glow", "0.5")`, and React with props of the same name. In Blueprint, **Set Element
Material Parameter** and **Set Element Material Color** do it by element id. Parameters belong to the element, so two elements with
the same material can differ.

Slate draws the material into a texture as large as the element, which the document shows like an image, so filters, masks,
transforms and clipping apply to it. Each element with a material has its own texture. An animated material draws its texture and
the document every frame; see [Performance](performance.md). A material appears one frame after its element. In the editor, it
appears once its shaders have compiled, and is drawn every frame until all of them have.

Like textures, materials that are only named in a stylesheet are not packaged by themselves. Add their folder to **Project Settings
> Packaging > Additional Asset Directories to Cook**.

## Filters and masks

```css
.disabled { filter: grayscale(1) brightness(0.6); }
.highlighted { filter: brightness(1.3); }
.raised { filter: drop-shadow(#000000a0 0dp 4dp 4dp); }
.fading { mask-image: linear-gradient(to right, #000000 60%, #00000000); }
```

- The filters are `blur`, `brightness`, `contrast`, `drop-shadow`, `grayscale`, `hue-rotate`, `invert`, `opacity`, `saturate` and `sepia`.
- `drop-shadow` follows the shape of an image, unlike `box-shadow`. Its colour comes first.
- A mask hides the element where the gradient or image is transparent.

## Text

```css
.heading { font-size: 34dp; font-weight: bold; letter-spacing: 1dp; text-transform: uppercase; }
.outlined { color: #ffffff; font-effect: outline(2dp #000000); }
.glowing { color: #ffffff; font-effect: glow(1dp 4dp #2f6fed); }
.one-line { width: 120dp; overflow: hidden; white-space: nowrap; text-overflow: ellipsis; }
```

Roboto is built in, as regular, bold, italic and bold italic. Load other TrueType or OpenType fonts by their full path:

```css
@font-face { font-family: Title; src: /Game/UI/Fonts/Title.ttf; }
.title-font { font-family: Title; }
```

## Movement

A transition plays when a class or state changes a value:

```css
.option { background-color: #232c3d; transition: background-color transform 0.15s cubic-out; }
.option:hover, .option:focus-visible { background-color: #2f6fed; transform: scale(1.05); }
```

An animation plays by itself:

```css
@keyframes pulse {
	from { opacity: 1; }
	to { opacity: 0.3; }
}
.warning { animation: pulse 0.6s sine-in-out infinite alternate; }
```

How a movement speeds up and slows down is one of `linear`, `quadratic`, `cubic`, `quartic`, `quintic`, `sine`, `circular`, `exponential`, `back`,
`bounce` or `elastic`, followed by `-in`, `-out` or `-in-out`. In an animation, a wrong name such as `ease` gives no warning, but nothing moves.

A document is only redrawn when something in it changes, so an endless animation costs time on every frame.

Edges that a `transform` turns, skews or puts in perspective are smoothed with multisampling, 4x by default. Thin lines at 45
degrees, such as a cross made of two turned bars, come out most evenly at 8x. Set it in **Project Settings > Plugins > Native Web
UI > Slanted Edge Anti-Aliasing**; [Performance](performance.md#what-costs-what) lists the cost.

## Selectors

| Selector | Matches |
|---|---|
| `button`, `.name`, `#name`, `*` | By element, class or id |
| `.a .b`, `.a > .b`, `.a + .b`, `.a ~ .b` | Inside, directly inside, next, any later sibling |
| `[type=text]` | By attribute. `^=`, `$=`, `*=`, `~=` and `\|=` work too |
| `:hover`, `:active`, `:focus`, `:focus-visible` | State. `:focus-visible` marks what the keyboard or gamepad has selected |
| `:checked`, `:disabled`, `:placeholder-shown` | State of a form control |
| `:first-child`, `:last-child`, `:nth-child(2n)`, `:only-child`, `:empty` | Position |
| `:not(.name)` | Everything else |

Styles can depend on the size of the widget:

```css
@media (max-width: 1000px) { .sidebar { display: none; } }
```

`min-width`, `height`, `aspect-ratio` and `orientation` work in the same way.

## Form controls and scrolling

Form controls are invisible until you style them. They consist of smaller elements:

| Control | Parts |
|---|---|
| `<input type="range"/>` | `slidertrack`, `sliderprogress`, `sliderbar`, `sliderarrowdec`, `sliderarrowinc` |
| `<select>` | `selectvalue`, `selectarrow`, `selectbox`, `option` |
| `<progress value="0.5"/>` | `fill` |
| Anything with `overflow: auto` | `scrollbarvertical` and `scrollbarhorizontal`, which contain `slidertrack` and `sliderbar` |

`Base.rcss` gives scrollbars a width of 8dp and a grey, rounded bar. Style them yourself to change that. A document without
`Base.rcss` must give scrollbars a size, or a scrollbar covers the element it scrolls and receives its clicks.

```css
.list { height: 120dp; overflow: auto; }
scrollbarvertical { width: 6dp; }
scrollbarvertical sliderbar { width: 6dp; border-radius: 3dp; background-color: #ffffff60; }

progress { display: block; width: 200dp; height: 8dp; border-radius: 4dp; background-color: #ffffff26; }
progress fill { border-radius: 4dp; background-color: #46c08a; }

select { width: 200dp; height: 36dp; background-color: #232c3d; }
selectvalue { padding: 6dp 8dp; }
selectbox { background-color: #10151f; }
option { display: block; padding: 6dp 8dp; }
option:hover { background-color: #2f6fed; }
```

`Content/UI/PauseMenu/PauseMenu.rcss` styles a slider, a checkbox and a text field.

`Base.rcss` lets the keyboard and gamepad reach buttons and form fields. For other elements, add `tab-index: auto; nav: auto`.

`nav-adjust: horizontal`, which the plugin adds to RmlUi's properties, gives left and right on a selected element to the game
instead of moving the selection: the widget's **On Element Adjusted** receives them, for a setting that changes with them. Up and
down still navigate. It is not inherited, and text fields and sliders keep their keys. See
[Left and right on a setting](input.md#left-and-right-on-a-setting).

## All properties

| Group | Properties |
|---|---|
| Layout | `display` `position` `top` `right` `bottom` `left` `inset` `float` `clear` `z-index` `overflow` `clip` `visibility` `vertical-align` |
| Flexbox | `flex` `flex-grow` `flex-shrink` `flex-basis` `flex-direction` `flex-wrap` `flex-flow` `justify-content` `align-items` `align-self` `align-content` `gap` |
| Size | `width` `height` and their `min-` and `max-` versions, `margin` `padding` `box-sizing` |
| Look | `background-color` `border` `border-radius` `box-shadow` `decorator` `image-color` `opacity` `filter` `backdrop-filter` `mask-image` |
| Text | `color` `font-family` `font-size` `font-weight` `font-style` `font-kerning` `font-effect` `line-height` `letter-spacing` `text-align` `text-decoration` `text-transform` `text-overflow` `white-space` `word-break` `caret-color` |
| Movement | `transition` `animation` `transform` `transform-origin` `perspective` `perspective-origin` |
| Input | `cursor` (`pointer` or `text`) `pointer-events` `focus` `tab-index` `nav` `nav-adjust` `drag` `overscroll-behavior` `scrollbar-margin` |

RmlUi's [RCSS documentation](https://mikke89.github.io/RmlUiDoc/pages/rcss.html) explains each one in detail.
