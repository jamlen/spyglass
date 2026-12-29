// Builds the website into site/dist: `node site/build.mjs`. No dependencies.
// It stops if the command help and Spyglass's own `help` list different commands, or a link leads nowhere.
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
import { dirname, join, posix, relative } from "node:path";
import { fileURLToPath } from "node:url";
import { groups } from "./commands.mjs";

const site = dirname(fileURLToPath(import.meta.url));
const repo = dirname(site);
const dist = join(site, "dist");
const address = "https://simspyglass.app/";
const read = (...path) => readFileSync(join(...path), "utf8");
const escape = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");

/** The commands `help` lists, from the source of the console's parser. */
function commandsInApp() {
  const source = read(repo, "spyglass/adapters/console/src/parse.cpp");
  const help = source.slice(source.indexOf("std::string helpText("));
  return [...help.matchAll(/(?:\{|emplace_back\()\s*"([^"]+)",\s*"/g)].map((m) => m[1]);
}

function checkCommands() {
  const app = commandsInApp();
  const here = groups.flatMap((g) => g.commands.map((c) => c.form));
  const missing = app.filter((form) => !here.includes(form));
  const extra = here.filter((form) => !app.includes(form));
  if (app.length === 0) throw new Error("found no commands in parse.cpp: has helpText changed?");
  if (missing.length || extra.length)
    throw new Error(`site/commands.mjs differs from Spyglass's help. Missing: ${missing.join("; ") || "none"}. Not in Spyglass: ${extra.join("; ") || "none"}.`);
}

const commandList = () =>
  groups
    .map(
      (g) => `<section class="group" id="${g.id}">
<h2>${g.title}</h2>
${g.intro ? `<p>${g.intro}</p>` : ""}
${g.commands
  .map(
    (c) => `<article class="command" id="${c.id}">
<h3><a href="#${c.id}"><code>${escape(c.form)}</code></a></h3>
<div><p>${c.what}</p>
${c.examples ? `<dl>${c.examples.map(([typed, does]) => `<dt><code>${escape(typed)}</code></dt><dd>${does}</dd>`).join("")}</dl>` : ""}
${c.note ? `<p class="note">${c.note}</p>` : ""}</div>
</article>`,
  )
  .join("\n")}
</section>`,
    )
    .join("\n");

const commandMenu = () => groups.map((g) => `<a href="#${g.id}">${g.title}</a>`).join("\n");

/** browser/PRIVACY.md as HTML. It holds only a title, paragraphs, bold and links. */
const privacyPolicy = () =>
  read(repo, "browser/PRIVACY.md")
    .trim()
    .split(/\n\s*\n/)
    .filter((block) => !block.startsWith("# "))
    .map((block) => {
      if (/^([#>|]|[-*] |\d+\. )/.test(block)) throw new Error(`PRIVACY.md has something build.mjs can't show: ${block}`);
      const html = escape(block.replace(/\n/g, " "))
        .replace(/\*\*(.+?)\*\*/g, "<strong>$1</strong>")
        .replace(/\[(.+?)\]\((https:.+?)\)/g, '<a href="$2">$1</a>');
      return `<p>${html}</p>`;
    })
    .join("\n");

const parts = { commandList, commandMenu, privacyPolicy };
const layout = read(site, "layout.html");

function page(file) {
  const source = read(site, "pages", file);
  const [, head, body] = source.match(/^<!--(\{[\s\S]*?\})-->\n([\s\S]*)$/) ?? [];
  if (!head) throw new Error(`${file} doesn't start with <!--{"title": ...}-->`);
  const about = JSON.parse(head);
  // Relative, so the site also works in a subfolder. The 404 page is shown at any address, so it can't be.
  const root = file === "404.html" ? "/" : "../".repeat(file.split("/").length - 1);
  const help = file.startsWith("help/");
  const values = {
    root,
    title: about.title,
    description: about.description,
    address: address + file.replace(/(index)?\.html$/, ""),
    robots: file === "404.html" ? '<meta name="robots" content="noindex">' : "",
    class: about.class ?? "",
    helpMenu: help ? read(site, "help-menu.html") : "",
    content: body,
  };
  let html = layout;
  // Again while there are any: what fills a placeholder can have its own.
  while (/\{\{\w+\}\}/.test(html))
    html = html.replace(/\{\{(\w+)\}\}/g, (_, name) => {
      const value = values[name] ?? parts[name]?.();
      if (value === undefined) throw new Error(`${file}: nothing called ${name}`);
      return value;
    });
  // Marks the menu's link to this page.
  return html.replaceAll(`href="${root}${file}"`, (link) => `${link} aria-current="page"`);
}

function checkLinks(files) {
  const html = Object.fromEntries(files.map((f) => [f, read(dist, f)]));
  for (const file of files)
    for (const [, link] of html[file].matchAll(/(?:href|src|data-src)="([^"]*)"/g)) {
      if (/^(https:|mailto:)/.test(link)) continue;
      const [path, id] = link.split("#");
      const to = path === "" ? file : path.startsWith("/") ? path.slice(1) || "index.html" : posix.join(posix.dirname(file), path);
      if (!existsSync(join(dist, to))) throw new Error(`${file} links to ${link}, which doesn't exist`);
      if (id && !html[to]?.includes(`id="${id}"`)) throw new Error(`${file} links to ${link}, but ${to} has no "${id}"`);
    }
}

checkCommands();
rmSync(dist, { recursive: true, force: true });
cpSync(join(site, "static"), dist, { recursive: true });
const files = readdirSync(join(site, "pages"), { recursive: true, withFileTypes: true })
  .filter((f) => f.isFile() && f.name.endsWith(".html"))
  .map((f) => relative(join(site, "pages"), join(f.parentPath, f.name)).replaceAll("\\", "/"));
for (const file of files) {
  mkdirSync(dirname(join(dist, file)), { recursive: true });
  writeFileSync(join(dist, file), page(file));
}
// privacy.html is for the extension's store listing. Nothing links to it until the extension is in the store.
const unlisted = ["404.html", "privacy.html"];
const listed = files.filter((f) => !unlisted.includes(f)).map((f) => address + f.replace(/(index)?\.html$/, ""));
writeFileSync(join(dist, "sitemap.xml"), `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n${listed.map((a) => `<url><loc>${a}</loc></url>`).join("\n")}\n</urlset>\n`);
writeFileSync(join(dist, "robots.txt"), `User-agent: *\nAllow: /\nSitemap: ${address}sitemap.xml\n`);
checkLinks(files);
console.log(`site/dist: ${files.length} pages`);
