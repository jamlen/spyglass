// The cameras as marks on a website's map: where they are, and how they are drawn, as EuroScope's plugin does.
import type { BrowserStatus } from '../../protocol/generated/browser/messages';

/** Longitude and latitude, or x and y in pixels from the map's top left. */
export type Point = [number, number];

/** What to draw: the held camera, and the saved views. */
export type Marks = Pick<BrowserStatus, 'cameraAt' | 'views' | 'at'>;

/** The events between overlay.ts and map.ts, whose detail is one of these as JSON. */
export const ASK = 'spyglass-ask';
export const PLACED = 'spyglass-placed';
/** Where on the screen are these, and the aircraft with this callsign? Null once there is nothing to draw. */
export type Ask = { points: Point[]; callsign: string | null } | null;
/** The pixels of each, or null for one the map can't place. */
export interface Placed {
  points: (Point | null)[];
  aircraft: Point | null;
}

/** One drawn mark. */
export interface Shape {
  kind: 'camera' | 'view' | 'active';
  at: Point;
  /** The end of its line, and whether that is the aircraft followed. */
  to: Point;
  toAircraft: boolean;
  text: string;
}

const AHEAD_M = 1000;
const EARTH_RADIUS_M = 6371000;
const CAMERA_LINE_PX = 40;
const VIEW_LINE_PX = 18;
// How many pixels a kilometre must have for the views, and for their names: farther out they lie on one another.
const VIEWS_PX = 4;
const NAMES_PX = 20;

interface Facing {
  latDeg: number;
  lonDeg: number;
  headingDeg: number;
}

const radians = (degrees: number): number => (degrees * Math.PI) / 180;

/** A point a little way along the heading, to give a line its direction. */
export function ahead({ latDeg, lonDeg, headingDeg }: Facing): Point {
  const degrees = (AHEAD_M / EARTH_RADIUS_M) * (180 / Math.PI);
  return [
    lonDeg + (degrees * Math.sin(radians(headingDeg))) / Math.cos(radians(latDeg)),
    latDeg + degrees * Math.cos(radians(headingDeg)),
  ];
}

const isAt = (marks: Marks, view: { icao: string; name: string }): boolean =>
  marks.at !== null && marks.at.icao === view.icao && marks.at.name === view.name;

/** What map.ts is asked: each mark's place, then the point ahead of it; the camera's first. */
export function askFor(marks: Marks | null): Ask {
  if (!marks || (!marks.cameraAt && !marks.views.length)) return null;
  const all: Facing[] = [...(marks.cameraAt ? [marks.cameraAt] : []), ...marks.views];
  return {
    points: all.flatMap((mark): Point[] => [[mark.lonDeg, mark.latDeg], ahead(mark)]),
    callsign: marks.cameraAt?.following ?? null,
  };
}

function towards(from: Point, to: Point, length: number): Point {
  const [dx, dy] = [to[0] - from[0], to[1] - from[1]];
  const distance = Math.hypot(dx, dy);
  if (!distance) return from;
  return [from[0] + (dx / distance) * length, from[1] + (dy / distance) * length];
}

/** The marks to draw, the last on top. */
export function shapes(marks: Marks, placed: Placed): Shape[] {
  const out: Shape[] = [];
  const pair = (i: number): [Point, Point] | null => {
    const [at, to] = [placed.points[2 * i], placed.points[2 * i + 1]];
    return at && to ? [at, to] : null;
  };
  const first = marks.cameraAt ? 1 : 0;
  marks.views.forEach((view, i) => {
    const place = pair(first + i);
    if (!place) return;
    const [at, to] = place;
    const active = isAt(marks, view);
    const pxPerKm = Math.hypot(to[0] - at[0], to[1] - at[1]);
    if (pxPerKm < VIEWS_PX && !active) return;
    out.push({
      kind: active ? 'active' : 'view',
      at,
      to: towards(at, to, VIEW_LINE_PX),
      toAircraft: false,
      text: pxPerKm < NAMES_PX ? '' : view.name,
    });
  });
  // The active view over the others, and the camera over all.
  out.sort((a, b) => Number(a.kind === 'active') - Number(b.kind === 'active'));
  const camera = marks.cameraAt ? pair(0) : null;
  if (camera) {
    const [at, to] = camera;
    const toAircraft = placed.aircraft !== null;
    out.push({ kind: 'camera', at, to: placed.aircraft ?? towards(at, to, CAMERA_LINE_PX), toAircraft, text: '' });
  }
  return out;
}
