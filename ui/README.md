# The page in Spyglass's window

The command `ui on` opens it, on Windows and the Mac. It is TypeScript with no
framework, and the build puts it, its style and its fonts into the program as one
file ([ADR 0021](../docs/adr/0021-app-window.md)). The fonts are the website's.

| File | What it does |
|---|---|
| `src/index.html`, `src/style.css` | What is on the page, light, dark and in a small window |
| `src/page.ts` | Shows what Spyglass sends, and asks for what you pick |
| `src/map.ts` | The map around the camera, and its ranges |
| `src/theme.ts` | Light, dark, or as the computer is set |
| `src/dom.ts` | Makes and changes what is on the page |
| `src/words.ts` | What the page says |
| `src/settings.ts` | The settings, and the command that sets each |
| `src/main.ts` | Joins the page to the web view that shows it |

The page keeps no copy of a setting: it asks for what the same typed command does,
and shows what Spyglass sends back. The message types come from
`protocol/generate.sh`.

It can't yet import or export views, set the labels' day or night look, or move
the view as the look keys do.

## Develop

`npm ci`, then `npm run typecheck` and `npm test` check it; `scripts/check.sh`
runs both. Spyglass's own build builds the page. `npm run build` makes
`dist/index.html`, to open in a browser: call `spyglassNews(…)` in its console
with a `uiState` to fill it in.
