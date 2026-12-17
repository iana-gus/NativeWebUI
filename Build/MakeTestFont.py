# Copyright (c) 2026 iana-gus
# SPDX-License-Identifier: MIT
"""Writes Plugins/NativeWebUI/Content/Tests/NativeWebUITestVariable.ttf, a variable font for the plugin's tests.

It has a weight axis from 100 to 900 and five named instances, as variable fonts on the web do, and two letters: A, a box whose
bar gets wider with the weight, and space. Run it from the repository root after installing fontTools:

    pip install fonttools
    python Build/MakeTestFont.py
"""

from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib.tables._g_v_a_r import TupleVariation

FAMILY = "NativeWebUI Test Variable"
INSTANCES = [("Thin", 100), ("Light", 300), ("Regular", 400), ("Bold", 700), ("Black", 900)]
ADVANCE = 600
BAR_LEFT = 100
BAR_WIDTH = 200  # At the default weight, 400.
HEIGHT = 700


def box(width):
    pen = TTGlyphPen(None)
    pen.moveTo((BAR_LEFT, 0))
    pen.lineTo((BAR_LEFT, HEIGHT))
    pen.lineTo((BAR_LEFT + width, HEIGHT))
    pen.lineTo((BAR_LEFT + width, 0))
    pen.closePath()
    return pen.glyph()


def main():
    builder = FontBuilder(1000, isTTF=True)
    builder.setupGlyphOrder([".notdef", "space", "A"])
    builder.setupCharacterMap({0x20: "space", 0x41: "A"})
    builder.setupGlyf({".notdef": box(BAR_WIDTH), "space": TTGlyphPen(None).glyph(), "A": box(BAR_WIDTH)})
    builder.setupHorizontalMetrics({".notdef": (ADVANCE, BAR_LEFT), "space": (ADVANCE, 0), "A": (ADVANCE, BAR_LEFT)})
    builder.setupHorizontalHeader(ascent=800, descent=-200)
    builder.setupNameTable({"familyName": FAMILY, "styleName": "Regular"})
    builder.setupOS2(usWeightClass=400, sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200)
    builder.setupPost()
    builder.setupFvar(
        axes=[("wght", 100, 400, 900, "Weight")],
        instances=[{"location": {"wght": weight}, "stylename": name} for name, weight in INSTANCES],
    )
    # The right side of A moves with the weight: 50 units wide at 100, 450 at 900. The four phantom points, which hold the
    # advance, stay where they are.
    phantoms = [(0, 0)] * 4
    builder.setupGvar({
        "A": [
            TupleVariation({"wght": (-1.0, -1.0, 0.0)}, [(0, 0), (0, 0), (-150, 0), (-150, 0)] + phantoms),
            TupleVariation({"wght": (0.0, 1.0, 1.0)}, [(0, 0), (0, 0), (250, 0), (250, 0)] + phantoms),
        ],
        ".notdef": [],
        "space": [],
    })

    path = Path(__file__).resolve().parent.parent / "Plugins" / "NativeWebUI" / "Content" / "Tests" / "NativeWebUITestVariable.ttf"
    builder.save(str(path))
    print(f"Wrote {path} ({path.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
