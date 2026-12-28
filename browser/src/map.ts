// Runs in the website's own world on VATSIM Radar (ADR 0014 rule 12), as only there can its map be asked where a
// place is on the screen. It changes nothing on the page: overlay.ts, in the extension's world, draws.
import { ASK, PLACED, type Ask, type Placed, type Point } from './marks';

/** The little of an OpenLayers map that this uses. */
interface OlMap {
  getViewport(): HTMLElement;
  getPixelFromCoordinate(at: Point): Point | null;
  getView(): { getCenter(): Point | undefined; getCenterInternal?(): Point | undefined; getProjection(): { getCode(): string } };
  getAllLayers(): { getSource?(): unknown }[];
  on(event: string, run: () => void): unknown;
}
interface OlFeature {
  get(name: string): unknown;
  getGeometry?(): { getCoordinates?(): unknown } | undefined;
}
interface VNode {
  component?: { subTree?: VNode; provides?: Record<string, unknown> } | null;
  suspense?: { activeBranch?: VNode | null } | null;
  children?: unknown;
}

const FIND_EVERY_MS = 2000;
const MISSES_TO_SAY = 10;
const MOST_NODES = 100_000;
const EARTH_RADIUS_M = 6378137;

let map: OlMap | null = null;
let ask: Ask | null = null;
let aircraft: OlFeature | null = null;
let soughtAt = -Infinity;
let misses = 0;

const isMap = (value: unknown): value is OlMap =>
  typeof (value as OlMap | null)?.getPixelFromCoordinate === 'function' && typeof (value as OlMap).getViewport === 'function';

// The site gives its map to its Vue components under the name "map": it is found by going through them.
function findMap(): OlMap | null {
  // Vue leaves its tree on the element it was mounted on, whatever the site calls that.
  const left = ([...document.body.children] as (Element & { _vnode?: VNode })[]).flatMap(({ _vnode }) => _vnode ?? []);
  for (let seen = 0; left.length && seen < MOST_NODES; seen++) {
    const node = left.pop()!;
    const given = node.component?.provides?.map as { value?: unknown } | undefined;
    if (isMap(given?.value) && given.value.getViewport().isConnected) return given.value;
    if (node.component?.subTree) left.push(node.component.subTree);
    if (node.suspense?.activeBranch) left.push(node.suspense.activeBranch);
    if (Array.isArray(node.children))
      for (const child of node.children) if (child && typeof child === 'object') left.push(child as VNode);
  }
  return null;
}

// Longitude and latitude as the map takes them: as they are, or in metres (EPSG:3857).
function toMap(view: ReturnType<OlMap['getView']>, [lon, lat]: Point): Point {
  const centre = view.getCenter();
  const inner = view.getCenterInternal?.();
  const translates = centre && inner && (centre[0] !== inner[0] || centre[1] !== inner[1]);
  const metres = view.getProjection().getCode() === 'EPSG:3857' && !translates;
  const scale = metres ? (Math.PI / 180) * EARTH_RADIUS_M : 1;
  const x = lon * scale;
  const y = metres ? Math.log(Math.tan(Math.PI / 4 + (lat * Math.PI) / 360)) * EARTH_RADIUS_M : lat;
  // The map repeats round the world: the copy nearest the middle of the picture.
  const round = 360 * scale;
  return [x + (centre ? Math.round((centre[0] - x) / round) * round : 0), y];
}

function findAircraft(from: OlMap, callsign: string): OlFeature | null {
  for (const layer of from.getAllLayers()) {
    const source = layer.getSource?.() as { getFeatures?(): OlFeature[] } | null | undefined;
    if (typeof source?.getFeatures !== 'function') continue;
    const found = source.getFeatures().find((f) => f.get('type') === 'aircraft' && f.get('callsign') === callsign);
    if (found) return found;
  }
  return null;
}

// Where the website draws the aircraft followed. Looked up again once a second, as the site may replace it.
function aircraftAt(from: OlMap, callsign: string): Point | null {
  if (performance.now() - soughtAt > 1000 || aircraft?.get('callsign') !== callsign) {
    aircraft = findAircraft(from, callsign);
    soughtAt = performance.now();
  }
  const at = aircraft?.getGeometry?.()?.getCoordinates?.();
  if (!Array.isArray(at) || typeof at[0] !== 'number' || typeof at[1] !== 'number') return null;
  return from.getPixelFromCoordinate([at[0], at[1]]);
}

function place(): void {
  if (!map || !ask) return;
  const from = map;
  const view = from.getView();
  const placed: Placed = {
    points: ask.points.map((point) => from.getPixelFromCoordinate(toMap(view, point))),
    aircraft: ask.callsign === null ? null : aircraftAt(from, ask.callsign),
  };
  from.getViewport().dispatchEvent(new CustomEvent(PLACED, { bubbles: true, detail: JSON.stringify(placed) }));
}

function look(): void {
  if (!ask || (map && map.getViewport().isConnected)) return;
  map = findMap();
  aircraft = null;
  misses = map ? 0 : misses + 1;
  if (misses === MISSES_TO_SAY) console.warn("[EXT-MAP] can't find the website's map, so Spyglass's cameras aren't drawn");
  if (!map) return;
  const found = map;
  found.on('postrender', () => {
    if (map === found) place();
  });
  place();
}

// Once in a page: this stays when the extension is reloaded, which gives the page its scripts again.
const page = window as Window & { spyglassMap?: boolean };
if (!page.spyglassMap) {
  page.spyglassMap = true;
  document.addEventListener(ASK, (event) => {
    ask = JSON.parse((event as CustomEvent<string>).detail) as Ask | null;
    look();
    place();
  });
  setInterval(look, FIND_EVERY_MS);
}
