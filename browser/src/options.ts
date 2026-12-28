// The settings page: which websites are read, and how (ADR 0014 rule 10).
import type { AskReadings, Readings } from './messages';
import type { Reading } from './reading';
import {
  allSites,
  builtIn,
  check,
  isBuiltIn,
  loadSettings,
  matchPattern,
  parseHost,
  saveSettings,
  type Problems,
  type Settings,
  type Site,
} from './sites';

const REFRESH_MS = 1000;
const FIELDS = ['name', 'host', 'panel', 'callsign', 'pattern'] as const;

function get<T extends Element>(selector: string, root: ParentNode = document): T {
  const element = root.querySelector<T>(selector);
  if (!element) throw new Error(`[EXT-OPTIONS] no ${selector} on the settings page`);
  return element;
}

const list = get<HTMLUListElement>('#sites');
const template = get<HTMLTemplateElement>('#site');
const editor = get<HTMLDialogElement>('#editor');
const form = get<HTMLFormElement>('#form');
const refused = get<HTMLElement>('#refused');
const resetButton = get<HTMLButtonElement>('#reset');

let settings: Settings;
let editing: Site;

const blank = (): Site => ({ id: crypto.randomUUID(), name: '', host: '', panel: '', callsign: '', pattern: '' });
const origins = (site: Site) => ({ origins: [matchPattern(site)] });
const input = (name: string): HTMLInputElement => get<HTMLInputElement>(`input[name="${name}"]`, form);

function isSelector(css: string): boolean {
  try {
    document.createDocumentFragment().querySelector(css);
    return true;
  } catch {
    return false;
  }
}

async function save(next: Settings): Promise<void> {
  settings = next;
  await saveSettings(next);
  await show();
}

// `site` stored in place of the one with its id; a built-in that is back to its default isn't stored.
function withSite(site: Site): Settings {
  const original = builtIn.find((candidate) => candidate.id === site.id);
  const isDefault = original !== undefined && FIELDS.every((field) => original[field] === site[field]);
  const at = settings.sites.findIndex((candidate) => candidate.id === site.id);
  const sites = settings.sites.filter((candidate) => candidate.id !== site.id);
  if (!isDefault) sites.splice(at < 0 ? sites.length : at, 0, site);
  return { ...settings, sites };
}

function setOn(site: Site, on: boolean): Settings {
  const off = settings.off.filter((id) => id !== site.id);
  return { ...settings, off: on ? off : [...off, site.id] };
}

async function show(): Promise<void> {
  const rows = await Promise.all(
    allSites(settings).map(async (site) => row(site, await chrome.permissions.contains(origins(site)))),
  );
  list.replaceChildren(...rows);
  await showReadings();
}

function row(site: Site, allowed: boolean): HTMLElement {
  const item = get<HTMLElement>('li', template.content.cloneNode(true) as DocumentFragment);
  const on = !settings.off.includes(site.id);
  item.dataset.site = site.id;
  item.dataset.read = String(on && allowed);
  get('.name', item).textContent = site.name;
  get('.host', item).textContent = site.host;

  const toggle = get<HTMLInputElement>('.switch input', item);
  toggle.checked = on;
  toggle.setAttribute('aria-label', `Read ${site.name}`);
  toggle.addEventListener('change', () => void save(setOn(site, toggle.checked)));

  const allow = get<HTMLButtonElement>('.allow', item);
  allow.hidden = allowed || !on;
  allow.addEventListener('click', () => void chrome.permissions.request(origins(site)).then(show));

  get('.edit', item).addEventListener('click', () => edit(site, `Edit ${site.name}`));

  const remove = get<HTMLButtonElement>('.remove', item);
  remove.hidden = isBuiltIn(site.id);
  remove.addEventListener('click', () => void removeSite(site));

  if (on && !allowed) readingText(item, "Chrome doesn't let Spyglass read this website yet", 'bad');
  if (!on) readingText(item, 'Off', '');
  return item;
}

function readingText(item: HTMLElement, text: string, look: 'good' | 'bad' | ''): void {
  const element = get('.reading', item);
  element.textContent = text;
  element.className = `reading ${look}`;
}

async function removeSite(site: Site): Promise<void> {
  const { off } = setOn(site, true);
  await save({ sites: settings.sites.filter((candidate) => candidate.id !== site.id), off });
  await giveBack(site);
}

// Chrome keeps a permission until it is given back. Those in the manifest can't be, and stay.
async function giveBack(site: Site): Promise<void> {
  if (allSites(settings).some((other) => other.host === site.host)) return;
  await chrome.permissions.remove(origins(site)).catch(() => false);
}

function edit(site: Site, title: string): void {
  editing = site;
  get('#editor-title').textContent = title;
  fill(site);
  resetButton.hidden = !isBuiltIn(site.id);
  showProblems({});
  editor.showModal();
}

function fill(site: Site): void {
  for (const field of FIELDS) input(field).value = site[field];
}

function showProblems(problems: Problems): void {
  refused.textContent = '';
  for (const field of FIELDS) get(`[data-for="${field}"]`, form).textContent = problems[field] ?? '';
}

async function submit(): Promise<void> {
  const draft: Site = { ...editing };
  for (const field of FIELDS) draft[field] = input(field).value.trim();
  const others = allSites(settings).filter((site) => site.id !== draft.id);
  const problems = check(draft, others, isSelector);
  showProblems(problems);
  const [first] = FIELDS.filter((field) => problems[field]);
  if (first) return input(first).focus();
  draft.host = parseHost(draft.host) ?? draft.host;

  // Asked before anything is awaited: Chrome only asks the user in answer to their click.
  if (!(await chrome.permissions.request(origins(draft)))) {
    refused.textContent = `Not saved: Chrome wasn't allowed to let Spyglass read ${draft.host}`;
    return;
  }
  const before = editing;
  editor.close();
  await save(withSite(draft));
  if (before.host && before.host !== draft.host) await giveBack(before);
}

function readingLine(reading: Reading | undefined): [string, 'good' | 'bad' | ''] {
  if (!reading) return ['No page open', ''];
  if (reading.state === 'broken') return ["A panel is open, but there's no callsign where it should be", 'bad'];
  return reading.callsign ? [`Selected now: ${reading.callsign}`, 'good'] : ['Page open, no aircraft selected', ''];
}

// What each site's page says now, so the user can tell whether a site they added is read.
async function showReadings(): Promise<void> {
  const readings = await chrome.runtime.sendMessage<AskReadings, Readings>({ kind: 'readings' });
  for (const item of list.querySelectorAll<HTMLElement>('li[data-read="true"]'))
    readingText(item, ...readingLine(readings[item.dataset.site ?? '']));
}

get('#add').addEventListener('click', () => edit(blank(), 'Add a website'));
get('#cancel').addEventListener('click', () => editor.close());
resetButton.addEventListener('click', () => {
  const original = builtIn.find((site) => site.id === editing.id);
  if (original) fill(original);
  showProblems({});
});
form.addEventListener('submit', (event) => {
  event.preventDefault();
  void submit();
});

void (async () => {
  settings = await loadSettings();
  await show();
  setInterval(() => void showReadings().catch(() => undefined), REFRESH_MS);
})();
