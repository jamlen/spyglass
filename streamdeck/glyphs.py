#!/usr/bin/env python3
"""Makes src/glyphs.json, the outlines of the website's font, Overpass, which the keys' text is drawn with: Stream
Deck draws a key's SVG only with fonts the computer has. Needs `pip install fonttools brotli`."""
import json
from pathlib import Path

from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

here = Path(__file__).parent
SIZE = 100  # units an em, enough for whole numbers to do
out = {}
for name, weight in (("bold", 800), ("plain", 600)):
    font = instantiateVariableFont(TTFont(here.parent / "site/static/fonts/overpass.woff2"), {"wght": weight})
    glyphs, names, scale = font.getGlyphSet(), font.getBestCmap(), SIZE / font["head"].unitsPerEm
    out[name] = {}
    for code in range(32, 127):
        pen = SVGPathPen(glyphs, ntos=lambda v: str(round(v)))
        glyphs[names[code]].draw(TransformPen(pen, (scale, 0, 0, -scale, 0, 0)))
        out[name][chr(code)] = [round(glyphs[names[code]].width * scale), pen.getCommands()]
(here / "src/glyphs.json").write_text(json.dumps(out, separators=(",", ":")).replace('},"plain"', '},\n"plain"') + "\n")
