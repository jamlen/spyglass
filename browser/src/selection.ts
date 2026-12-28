// The one selection made from every tab's reader: Spyglass sees the browser as one source (ADR 0009 rule 4).
import { none, sameReading, type Reading } from './reading';

export interface TabReading {
  siteId: string;
  siteName: string;
  reading: Reading;
}

/** Plain data, so it is kept in session storage while the worker is stopped. */
export interface Tabs {
  readings: Record<number, TabReading>;
  /** The tab whose selection counts: the last where an aircraft was selected. */
  current: number | null;
}

export const noTabs: Tabs = { readings: {}, current: null };

/** Takes in what tab `id` reads now. A tab takes over by selecting an aircraft, not by having none. */
export function heard(tabs: Tabs, id: number, now: TabReading): Tabs {
  const before = tabs.readings[id];
  const changed = !before || before.siteId !== now.siteId || !sameReading(before.reading, now.reading);
  const selects = now.reading.state === 'broken' || now.reading.callsign !== null;
  const takesOver = tabs.current === null || (changed && selects);
  return { readings: { ...tabs.readings, [id]: now }, current: takesOver ? id : tabs.current };
}

/** Tab `id` closed or left its site. If its selection counted, there is now none. */
export function left(tabs: Tabs, id: number): Tabs {
  const { [id]: _, ...readings } = tabs.readings;
  return { readings, current: tabs.current === id ? null : tabs.current };
}

/** The user switched following on from tab `id`: what it shows is what they mean. */
export const focus = (tabs: Tabs, id: number): Tabs => (tabs.readings[id] ? { ...tabs, current: id } : tabs);

/** The selection to send, and the site it was made on. */
export function selection(tabs: Tabs): { site: string | null; reading: Reading } {
  const tab = tabs.current === null ? undefined : tabs.readings[tabs.current];
  return { site: tab?.siteName ?? null, reading: tab?.reading ?? none };
}
