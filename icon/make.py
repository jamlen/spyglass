#!/usr/bin/env python3
"""Makes spyglass.ico, spyglass.icns and the Windows installer's two pictures, which are committed, from the two
SVGs here. Run it after changing one.

Needs rsvg-convert (brew install librsvg) and Pillow (pip install pillow).
"""

import io
import struct
import subprocess
from pathlib import Path

from PIL import Image

HERE = Path(__file__).parent
# Up to this size the thin lines of spyglass.svg blur, so spyglass-small.svg is used.
SMALL_UP_TO = 24
ICO_SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]
# A Mac icon fills 824 of its 1024 pixels, so that it matches the others in the Dock.
MAC_FILL = 824 / 1024
# The largest size Inno Setup shows the installer's side picture at, and spyglass.svg's background.
WIZARD_SIDE = (534, 1022)
NAVY = "#12233f"
ICNS_TYPES = {b"icp4": 16, b"ic11": 32, b"icp5": 32, b"ic12": 64, b"ic07": 128, b"ic13": 256, b"ic08": 256,
              b"ic14": 512, b"ic09": 512, b"ic10": 1024}


def draw(size: int) -> Image.Image:
    svg = HERE / ("spyglass-small.svg" if size <= SMALL_UP_TO else "spyglass.svg")
    png = subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), str(svg)], check=True, capture_output=True)
    return Image.open(io.BytesIO(png.stdout)).convert("RGBA")


def png(image: Image.Image) -> bytes:
    out = io.BytesIO()
    image.save(out, "PNG")
    return out.getvalue()


def bitmap(image: Image.Image) -> bytes:
    """An icon's bitmap: 32-bit, bottom row first, then an all-zero mask, as the alpha says what shows."""
    size = image.width
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    mask = bytes((size + 31) // 32 * 4 * size)
    return header + image.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA") + mask


def ico() -> bytes:
    # Only the largest is a PNG: some programs read no other size as one.
    images = [(size, png(draw(size)) if size == 256 else bitmap(draw(size))) for size in ICO_SIZES]
    offset = 6 + 16 * len(images)
    entries = b""
    for size, data in images:
        entries += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    return struct.pack("<HHH", 0, 1, len(images)) + entries + b"".join(data for _, data in images)


def icns() -> bytes:
    chunks = b""
    for kind, size in ICNS_TYPES.items():
        canvas = Image.new("RGBA", (size, size))
        drawn = draw(round(size * MAC_FILL))
        edge = (size - drawn.width) // 2
        canvas.paste(drawn, (edge, edge))
        data = png(canvas)
        chunks += kind + struct.pack(">I", len(data) + 8) + data
    return b"icns" + struct.pack(">I", len(chunks) + 8) + chunks


def wizard_side() -> bytes:
    """What the Windows installer shows beside its first and last pages: the icon, on its own navy."""
    canvas = Image.new("RGBA", WIZARD_SIDE, NAVY)
    drawn = draw(round(canvas.width * 0.8))
    canvas.alpha_composite(drawn, ((canvas.width - drawn.width) // 2, (canvas.height - drawn.height) // 2))
    return png(canvas.convert("RGB"))


(HERE / "spyglass.ico").write_bytes(ico())
(HERE / "spyglass.icns").write_bytes(icns())
(HERE / "wizard.png").write_bytes(png(draw(159)))
(HERE / "wizard-side.png").write_bytes(wizard_side())
