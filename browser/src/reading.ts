// What a website's page says is selected.
import type { Site } from './sites';

/** `broken`: a panel is open, but no callsign can be read from it (ADR 0005 rule 7). */
export type Reading = { state: 'ok'; callsign: string | null } | { state: 'broken' };

export const none: Reading = { state: 'ok', callsign: null };

export const sameReading = (a: Reading, b: Reading): boolean =>
  a.state === 'ok' ? b.state === 'ok' && a.callsign === b.callsign : b.state === 'broken';

// As Spyglass reads callsigns: spaces and hyphens dropped, upper case. Longer is prose, not a callsign.
const CALLSIGN = /^[A-Z0-9]{2,12}$/;

/** The callsign in `text`, picked out by the site's `pattern`, or nothing if there is none. */
export function callsignIn(text: string, pattern: string): string | null {
  let found: string | undefined = text;
  if (pattern) {
    const match = new RegExp(pattern).exec(text);
    found = match?.[1] ?? match?.[0];
  }
  const callsign = found?.replace(/[\s-]/g, '').toUpperCase() ?? '';
  return CALLSIGN.test(callsign) ? callsign : null;
}

/** Reads the last visible panel: sites that stack panels put the newest at the end. */
export function read(root: ParentNode, site: Site, isVisible: (element: Element) => boolean): Reading {
  const panel = [...root.querySelectorAll(site.panel)].filter(isVisible).at(-1);
  if (!panel) return none;
  // The panel may itself be the element with the callsign.
  const element = panel.querySelector(site.callsign) ?? (panel.matches(site.callsign) ? panel : null);
  const callsign = callsignIn(element?.textContent?.trim() ?? '', site.pattern);
  return callsign ? { state: 'ok', callsign } : { state: 'broken' };
}
