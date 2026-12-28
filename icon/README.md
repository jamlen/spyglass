# Spyglass's icon

`spyglass.svg` is the icon: an aircraft seen through a spyglass's lens, in the
amber the EuroScope plugin draws the camera in. `spyglass-small.svg` is the same
with heavier lines, for sizes up to 24 pixels.

`spyglass.ico` (Windows) and `spyglass.icns` (Mac) are made from them. After
changing either SVG, run `icon/make.py` and commit all four:

```bash
brew install librsvg
pip install pillow
python3 icon/make.py
```
