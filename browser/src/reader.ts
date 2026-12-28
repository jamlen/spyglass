// The content script: reports the callsign selected on this page whenever it changes (ADR 0005 rule 6).
import type { AskReader, FromReader } from './messages';
import { none, read, sameReading, type Reading } from './reading';
import { enabledSites, isOn, loadSettings, type Site } from './sites';

// Pages change in bursts, often several times a second.
const SETTLE_MS = 50;
// A panel can open before its text is filled in: it is only broken if it stays so.
const BROKEN_FOR_MS = 2000;

let site: Site | undefined;
let last: Reading | undefined;
let brokenSince: number | undefined;
let timer: ReturnType<typeof setTimeout> | undefined;

const isVisible = (element: Element): boolean =>
  element.checkVisibility({ visibilityProperty: true }) && element.getClientRects().length > 0;

const message = (): FromReader =>
  site && last
    ? { kind: 'reading', siteId: site.id, siteName: site.name, reading: last }
    : { kind: 'left' };

function report(): void {
  // After the extension is reloaded or removed, this copy has no one to report to; a new one takes over.
  if (!chrome.runtime?.id) return stop();
  chrome.runtime.sendMessage(message()).catch((error: unknown) => {
    if (chrome.runtime?.id) console.error("[EXT-REPORT] can't reach the extension:", error);
    else stop();
  });
}

function look(): void {
  timer = undefined;
  if (!site) return;
  const now = read(document, site, isVisible);
  if (now.state === 'broken') {
    brokenSince ??= Date.now();
    const left = brokenSince + BROKEN_FOR_MS - Date.now();
    if (left > 0) return lookIn(left);
  } else {
    brokenSince = undefined;
  }
  if (last && sameReading(last, now)) return;
  last = now;
  report();
}

function lookIn(ms: number): void {
  timer ??= setTimeout(look, ms);
}

const observer = new MutationObserver(() => {
  // A change may be what fills the panel in, so it isn't left waiting for the broken timer.
  if (brokenSince !== undefined) {
    clearTimeout(timer);
    timer = undefined;
  }
  lookIn(SETTLE_MS);
});

async function configure(): Promise<void> {
  const settings = await loadSettings();
  const wasReading = site !== undefined;
  site = enabledSites(settings).find((candidate) => isOn(candidate, location.hostname));
  last = undefined;
  brokenSince = undefined;
  observer.disconnect();
  if (!site) {
    if (wasReading) report();
    return;
  }
  observer.observe(document.documentElement, {
    childList: true,
    subtree: true,
    characterData: true,
    attributeFilter: ['class', 'style', 'hidden'],
  });
  look();
}

function stop(): void {
  observer.disconnect();
  clearTimeout(timer);
  removeEventListener('pagehide', onHide);
  removeEventListener('pageshow', onShow);
}

const onHide = (): void => {
  if (site) chrome.runtime.sendMessage({ kind: 'left' } satisfies FromReader).catch(() => stop());
};

// Back from the browser's cache of pages: nothing changed here, but the worker was told it left.
const onShow = (event: PageTransitionEvent): void => {
  if (event.persisted && site) report();
};

addEventListener('pagehide', onHide);
addEventListener('pageshow', onShow);
chrome.storage.onChanged.addListener((_changes, area) => {
  if (area === 'local') void configure();
});
chrome.runtime.onMessage.addListener((ask: AskReader, _sender, answer) => {
  if (ask.kind === 'ask') answer(last || !site ? message() : { kind: 'reading', siteId: site.id, siteName: site.name, reading: none });
});
void configure();
