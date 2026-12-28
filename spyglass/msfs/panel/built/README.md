# What the MSFS SDK makes of the label panel

`InGamePanel_SpyglassLabel.spb` and `manifest.json` from the package the MSFS
2024 SDK built, and the XML the `.spb` was made from. The Windows installer
packs them (ADR 0016 rule 9), as the SDK only runs on the PC.
`..\install.cmd` updates them; commit them when the XML changes.
