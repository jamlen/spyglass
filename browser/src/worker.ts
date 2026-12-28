// The background worker: keeps the readers on the enabled sites, turns their reports into one selection, sends
// it to Spyglass while following is on, draws the badge, and serves the menu.
import { badge } from './badge';
import { Connection } from './connection';
import { MENU, type AskMarks, type AskReader, type AskReadings, type FromMenu, type FromReader, type MenuState, type Readings, type ToOverlay } from './messages';
import type { Marks } from './marks';
import { none } from './reading';
import { focus, heard, left, noTabs, selection, type Tabs } from './selection';
import { enabledSites, loadSettings, matchPattern } from './sites';

const BEAT_MS = 1000;
const SCRIPT_ID = 'reader';
// The one website whose map the cameras are drawn on (ADR 0014 rule 12), by the id of its built-in site.
const MAP_SITE = 'vatsim-radar';
const MAP_PAGES = 'https://vatsim-radar.com/*';
const MAP_SCRIPTS = [
  { id: 'map', js: ['map.js'], world: 'MAIN' },
  { id: 'overlay', js: ['overlay.js'], world: 'ISOLATED' },
] as const;

// Kept in session storage, which outlives a stopped worker but not the browser: following starts off each time.
let following = false;
let tabs: Tabs = noTabs;
// The open menus: one, unless two windows show it.
const menus = new Set<chrome.runtime.Port>();
let drawnMarks: string | undefined;
let beating: ReturnType<typeof setInterval> | undefined;

const connection = new Connection(() => {
  // Connected for the menu alone, the browser selects nothing.
  const { site, reading } = following ? selection(tabs) : { site: null, reading: none };
  return reading.state === 'ok'
    ? { site, reader: 'ok', callsign: reading.callsign }
    : { site, reader: 'broken', callsign: null };
}, draw);

const ready = (async () => {
  const stored = await chrome.storage.session.get({ following: false, tabs: noTabs });
  following = stored.following as boolean;
  tabs = stored.tabs as Tabs;
  apply();
})();

const warn = (id: string) => (error: unknown) => console.error(`[${id}]`, error);

function draw(): void {
  const { site, reading } = selection(tabs);
  const { status, problem } = connection;
  const { text, colour, title, line } = badge(following, site, reading, status, problem);
  void chrome.action.setBadgeText({ text });
  void chrome.action.setBadgeBackgroundColor({ color: colour });
  void chrome.action.setBadgeTextColor({ color: '#ffffff' });
  void chrome.action.setTitle({ title });
  const state: MenuState = { following, line, tracking: text === 'TRK', status };
  for (const menu of menus) menu.postMessage(state);
  drawMarks();
}

// The cameras for the website's map: only while following is on, as nothing else shows on a website either.
function marks(): Marks | null {
  const { status } = connection;
  return following && status ? { cameraAt: status.cameraAt, views: status.views, at: status.at } : null;
}

function drawMarks(): void {
  const now = marks();
  const text = JSON.stringify(now);
  if (text === drawnMarks) return;
  drawnMarks = text;
  const message: ToOverlay = { kind: 'marks', marks: now };
  chrome.tabs.query({ url: MAP_PAGES }).then((pages) => {
    // A page without an overlay, such as one still loading, asks for them when it has one.
    for (const { id } of pages) if (id !== undefined) chrome.tabs.sendMessage(id, message).catch(() => {});
  }, warn('EXT-MARKS'));
}

function beat(): void {
  connection.beat();
  // Also keeps the worker alive while Spyglass isn't running: a call to the extension's API restarts its 30 s
  // of idle time. The alarm restarts it if it was stopped all the same.
  draw();
}

// Connects while following is on or a menu is open, and otherwise not.
function apply(): void {
  const wanted = following || menus.size > 0;
  if (wanted && beating === undefined) {
    beating = setInterval(beat, BEAT_MS);
    beat();
  } else if (!wanted && beating !== undefined) {
    clearInterval(beating);
    beating = undefined;
    connection.drop();
  }
  if (following) void chrome.alarms.create('wake', { periodInMinutes: 0.5 });
  else void chrome.alarms.clear('wake');
  connection.send();
  draw();
}

function setTabs(next: Tabs): void {
  if (next === tabs) return;
  tabs = next;
  chrome.storage.session.set({ tabs }).catch(warn('EXT-SAVE'));
  connection.send();
  draw();
}

function take(tabId: number, message: FromReader): void {
  if (message.kind === 'left') setTabs(left(tabs, tabId));
  else setTabs(heard(tabs, tabId, message));
}

// Registers the reader for the enabled sites Chrome lets the extension read, and starts it in pages already open.
async function syncReaders(): Promise<void> {
  const patterns = enabledSites(await loadSettings()).map(matchPattern);
  const allowed = await Promise.all(patterns.map((pattern) => chrome.permissions.contains({ origins: [pattern] })));
  const matches = patterns.filter((_, i) => allowed[i]);
  const registered = await chrome.scripting.getRegisteredContentScripts({ ids: [SCRIPT_ID] });
  if (registered.length) await chrome.scripting.unregisterContentScripts({ ids: [SCRIPT_ID] });
  if (!matches.length) return;
  await chrome.scripting.registerContentScripts([
    { id: SCRIPT_ID, js: ['reader.js'], matches, runAt: 'document_idle' },
  ]);
  for (const tab of await chrome.tabs.query({ url: matches })) {
    if (tab.id === undefined || tab.discarded) continue;
    const tabId = tab.id;
    // A page with a reader answers; one without gets its own.
    const answer = await chrome.tabs
      .sendMessage<AskReader, FromReader>(tabId, { kind: 'ask' })
      .catch(() => undefined);
    if (answer) take(tabId, answer);
    else await chrome.scripting.executeScript({ target: { tabId }, files: ['reader.js'] }).catch(warn('EXT-INJECT'));
  }
}

// The same for the scripts that draw on the map.
async function syncMap(): Promise<void> {
  const ids = MAP_SCRIPTS.map(({ id }) => id);
  const wanted = enabledSites(await loadSettings()).some(({ id }) => id === MAP_SITE);
  const registered = await chrome.scripting.getRegisteredContentScripts({ ids });
  if (!wanted) {
    if (registered.length) await chrome.scripting.unregisterContentScripts({ ids });
    return;
  }
  if (!registered.length) {
    await chrome.scripting.registerContentScripts(
      MAP_SCRIPTS.map(({ id, js, world }) => ({ id, js: [...js], world, matches: [MAP_PAGES], runAt: 'document_idle' })),
    );
  }
  for (const { id: tabId, discarded } of await chrome.tabs.query({ url: MAP_PAGES })) {
    if (tabId === undefined || discarded) continue;
    // A page with an overlay answers. One without, or whose overlay was left by a reload of the extension, gets both.
    const message: ToOverlay = { kind: 'marks', marks: marks() };
    if (await chrome.tabs.sendMessage(tabId, message).catch(() => false)) continue;
    for (const { js, world } of MAP_SCRIPTS)
      await chrome.scripting.executeScript({ target: { tabId }, files: [...js], world }).catch(warn('EXT-INJECT'));
  }
}

// One at a time: two at once could both register the script.
let syncing: Promise<void> = Promise.resolve();
function sync(): void {
  syncing = syncing.then(() => ready).then(syncReaders).then(syncMap).catch(warn('EXT-READERS'));
}

chrome.runtime.onInstalled.addListener(sync);
chrome.runtime.onStartup.addListener(sync);
chrome.permissions.onAdded.addListener(sync);
chrome.permissions.onRemoved.addListener(sync);
chrome.storage.onChanged.addListener((_changes, area) => {
  if (area === 'local') sync();
});

// Waking is all it is for: `ready` starts the beat again.
chrome.alarms.onAlarm.addListener(() => {});

async function follow(on: boolean): Promise<void> {
  following = on;
  chrome.storage.session.set({ following }).catch(warn('EXT-SAVE'));
  if (on) {
    const [tab] = await chrome.tabs.query({ active: true, lastFocusedWindow: true });
    if (tab?.id !== undefined) setTabs(focus(tabs, tab.id));
  }
  apply();
}

chrome.runtime.onConnect.addListener((port) => {
  if (port.name !== MENU) return;
  port.onMessage.addListener(async (message: FromMenu) => {
    await ready;
    if (message.kind === 'follow') await follow(message.on);
    else connection.request(message.choice);
  });
  port.onDisconnect.addListener(() => {
    menus.delete(port);
    void ready.then(apply);
  });
  menus.add(port);
  void ready.then(apply);
});

chrome.tabs.onRemoved.addListener(async (tabId) => {
  await ready;
  if (tabs.readings[tabId]) setTabs(left(tabs, tabId));
});

chrome.runtime.onMessage.addListener((message: FromReader | AskReadings | AskMarks, sender, answer) => {
  if (message.kind === 'readings') {
    void ready.then(() => {
      const readings: Readings = {};
      for (const tab of Object.values(tabs.readings)) readings[tab.siteId] = tab.reading;
      const current = tabs.current === null ? undefined : tabs.readings[tabs.current];
      if (current) readings[current.siteId] = current.reading;
      answer(readings);
    });
    return true;
  }
  if (message.kind === 'marks?') {
    void ready.then(() => answer(marks()));
    return true;
  }
  const tabId = sender.tab?.id;
  if (tabId !== undefined) void ready.then(() => take(tabId, message));
  return false;
});
