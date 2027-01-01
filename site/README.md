# Website

The source of [simspyglass.app](https://simspyglass.app): the home page, the help
and the privacy policy.

```bash
SITE_FILE_LINKS=1 node site/build.mjs
python3 -m http.server -d site/dist 8000 # then open http://localhost:8000
```

The published site has short addresses, such as `/help/window`, which GitHub Pages
serves from `help/window.html`. Link to the file in `pages/`: the build shortens the
links, except with `SITE_FILE_LINKS`, as Python's server doesn't know short addresses.

- `pages/`: one file for each page, inside `layout.html`.
- `commands.mjs`: the help for each command. The build stops if it and Spyglass's
  own `help` (`spyglass/adapters/console/src/parse.cpp`) list different commands,
  so change them together.
- `static/`: the styles, script, pictures and fonts, copied as they are. The font
  is Overpass, under the [SIL Open Font License](static/fonts/LICENSE.txt).
- The privacy policy comes from [`browser/PRIVACY.md`](../browser/PRIVACY.md).

The download page's version and links come from the latest GitHub release when the
site is built, so publishing a release publishes the site again. Without a network,
its buttons lead to the releases page.

The build also stops if a link between pages leads nowhere. It needs Node 20.12 or
later and nothing else.

A push to `main` that changes the website publishes it to GitHub Pages
(`.github/workflows/site.yml`). Pictures must not show airline logos in the labels,
or anyone's name or VATSIM ID.
