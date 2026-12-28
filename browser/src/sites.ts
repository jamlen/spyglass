// The websites the extension reads: the built-in ones, and those the user adds or edits (ADR 0014 rule 10).

/** How to find the selected aircraft's callsign on a website. */
export interface Site {
  /** Fixed for a built-in site; made up for an added one. */
  id: string;
  /** Shown to the user, here and in Spyglass's console. */
  name: string;
  /** The host the site is on, such as `vatsim-radar.com`, or `*.example.com` for it and every subdomain. */
  host: string;
  /** A CSS selector for the panel that is on the page only while an aircraft is selected. */
  panel: string;
  /** A CSS selector, within the panel, for the element whose text is the callsign. */
  callsign: string;
  /**
   * A regular expression that picks the callsign out of that text: its first group, or all it matches.
   * Empty: the text is the callsign.
   */
  pattern: string;
}

/** What is kept in `chrome.storage.local`. */
export interface Settings {
  /** Sites the user added, and built-in ones they edited, which keep the built-in's id. */
  sites: Site[];
  /** The ids of the sites switched off. */
  off: string[];
}

export const builtIn: readonly Site[] = [
  {
    id: 'vatsim-radar',
    name: 'VATSIM Radar',
    host: 'vatsim-radar.com',
    // The site's own class names (VATSIM Radar 2.0.5-4); a release may rename them.
    panel: '.map-popup .info-popup.pilot',
    callsign: '.pilot-header_title',
    pattern: '',
  },
];

export const isBuiltIn = (id: string): boolean => builtIn.some((site) => site.id === id);

/** Every site, built-in ones first, as edited by the user. */
export function allSites(settings: Settings): Site[] {
  const stored = new Map(settings.sites.map((site) => [site.id, site]));
  return [
    ...builtIn.map((site) => stored.get(site.id) ?? site),
    ...settings.sites.filter((site) => !isBuiltIn(site.id)),
  ];
}

/** The sites that are switched on. */
export const enabledSites = (settings: Settings): Site[] =>
  allSites(settings).filter((site) => !settings.off.includes(site.id));

/** The `chrome.permissions` and content script match pattern for a site. */
export const matchPattern = (site: Pick<Site, 'host'>): string => `https://${site.host}/*`;

/** Whether `hostname`, from a page's address, is on `site`. */
export function isOn(site: Pick<Site, 'host'>, hostname: string): boolean {
  if (!site.host.startsWith('*.')) return hostname === site.host;
  const base = site.host.slice(2);
  return hostname === base || hostname.endsWith(`.${base}`);
}

/**
 * The host in `typed`: an address such as `https://example.com/map`, a bare host, or `*.example.com`.
 * Nothing if there is no usable host in it.
 */
export function parseHost(typed: string): string | null {
  const address = typed.trim().toLowerCase();
  if (/^(?!https:)[a-z][a-z0-9+.-]*:\/\//.test(address)) return null;
  const [, wildcard = '', rest = ''] = /^(?:https:\/\/)?(\*\.)?(.*)$/.exec(address) ?? [];
  let url: URL;
  try {
    url = new URL(`https://${rest}`);
  } catch {
    return null;
  }
  // A permission can't name a port, and a whole top-level domain is never one website.
  if (url.port || url.username || !/^[a-z0-9-]+(\.[a-z0-9-]+)+$/.test(url.hostname)) return null;
  return wildcard + url.hostname;
}

/** What the user typed for a site, and what is wrong with it, by field. */
export type Problems = Partial<Record<'name' | 'host' | 'panel' | 'callsign' | 'pattern', string>>;

/** Checks `draft` against the other sites. `isSelector` says whether CSS accepts a selector. */
export function check(draft: Site, others: readonly Site[], isSelector: (css: string) => boolean): Problems {
  const problems: Problems = {};
  if (!draft.name) problems.name = 'Give the website a name';
  const host = parseHost(draft.host);
  if (!host) {
    problems.host = 'Type an https address, such as https://example.com or *.example.com';
  } else {
    const bare = host.replace(/^\*\./, '');
    const clash = others.find((other) => {
      const otherBare = other.host.replace(/^\*\./, '');
      return isOn({ host }, otherBare) || isOn(other, bare);
    });
    if (clash) problems.host = `${clash.name} already covers this address`;
  }
  for (const field of ['panel', 'callsign'] as const) {
    if (!draft[field]) problems[field] = 'Give a CSS selector';
    else if (!isSelector(draft[field])) problems[field] = 'Not a valid CSS selector';
  }
  try {
    new RegExp(draft.pattern);
  } catch {
    problems.pattern = 'Not a valid regular expression';
  }
  return problems;
}

const isSite = (value: unknown): value is Site =>
  typeof value === 'object' &&
  value !== null &&
  ['id', 'name', 'host', 'panel', 'callsign', 'pattern'].every(
    (key) => typeof (value as Record<string, unknown>)[key] === 'string',
  );

/** `stored`, as read from storage, with anything unusable left out. */
export function parseSettings(stored: Record<string, unknown>): Settings {
  const { sites, off } = stored;
  return {
    sites: Array.isArray(sites) ? sites.filter(isSite) : [],
    off: Array.isArray(off) ? off.filter((id): id is string => typeof id === 'string') : [],
  };
}

export const loadSettings = async (): Promise<Settings> =>
  parseSettings(await chrome.storage.local.get(['sites', 'off']));

export const saveSettings = (settings: Settings): Promise<void> => chrome.storage.local.set({ ...settings });
