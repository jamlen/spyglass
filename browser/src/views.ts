// The saved views, as the menu names and lists them.
import type { BrowserSavedView, BrowserStatus, BrowserView } from '../../protocol/generated/browser/messages';

/** A view as the menu's list shows it, such as "EGLL tower", and back. */
export const keyOf = (view: BrowserView): string => `${view.icao} ${view.name}`;
export function viewOf(key: string): BrowserView {
  const [icao = '', name = ''] = key.split(' ');
  return { icao, name };
}

/** The view to save under what was typed, with spaces in the name as hyphens; or what is wrong with it. */
export function toSave(typedIcao: string, typedName: string): BrowserView | string {
  const icao = typedIcao.trim().toUpperCase();
  const name = typedName.trim().toLowerCase().replace(/\s+/g, '-');
  if (!/^[A-Z]{4}$/.test(icao)) return 'Give the airport as four letters, such as EGLL';
  if (!name) return 'Give the view a name';
  if (!/^[a-z0-9_-]{1,32}$/.test(name)) return 'Use only letters, numbers, - and _ in the name, up to 32';
  return { icao, name };
}

type Place = Pick<BrowserSavedView, 'latDeg' | 'lonDeg'>;

/** How near a saved view the camera must be to be at its airport: as Spyglass's own kNearbyM. */
const NEARBY_M = 8000;
const EARTH_RADIUS_M = 6371000;
const radians = (degrees: number): number => (degrees * Math.PI) / 180;

function distanceM(a: Place, b: Place): number {
  const h =
    Math.sin(radians(b.latDeg - a.latDeg) / 2) ** 2 +
    Math.cos(radians(a.latDeg)) * Math.cos(radians(b.latDeg)) * Math.sin(radians(b.lonDeg - a.lonDeg) / 2) ** 2;
  return 2 * EARTH_RADIUS_M * Math.asin(Math.min(1, Math.sqrt(h)));
}

/** The menu's list: the current airport and its views, and the other airports' views, the nearest airport first. */
export interface Listed {
  airport: string | null;
  here: BrowserSavedView[];
  others: BrowserSavedView[];
}

/**
 * The current airport is the one the held camera is at; while the camera isn't held, the one Spyglass has in context.
 * With neither to measure from, the views stay in Spyglass's order. An airport's own views always do, so that the list
 * doesn't change around as the camera moves between them.
 */
export function listViews({ views, cameraAt, airport }: Pick<BrowserStatus, 'views' | 'cameraAt' | 'airport'>): Listed {
  const from: Place | undefined = cameraAt ?? views.find((view) => view.icao === airport);
  if (!from) return { airport: null, here: [], others: views };
  const distances = new Map<string, number>();
  for (const view of views)
    distances.set(view.icao, Math.min(distances.get(view.icao) ?? Infinity, distanceM(from, view)));
  const far = (view: BrowserSavedView): number => distances.get(view.icao) ?? Infinity;
  const sorted = [...views].sort((a, b) => far(a) - far(b) || a.icao.localeCompare(b.icao));
  const nearest = sorted[0];
  const current = nearest && far(nearest) <= NEARBY_M ? nearest.icao : null;
  return {
    airport: current,
    here: sorted.filter((view) => view.icao === current),
    others: sorted.filter((view) => view.icao !== current),
  };
}
