// The map around the camera, north up (ADR 0021 rule 8).
import type { UIAircraft, UIMap, UIState, UIView } from '../../protocol/generated/ui/messages';
import { tools } from './dom';
import { height, onGround } from './words';

/** The furthest it shows, in times its range: where its outer ring is. */
const kReach = 1.5;
/** From this range up, an airport is too small on the map for its taxiing aircraft: they are dots with no callsign. */
const kFarNm = 8;
/** A view nearer than this to the camera would be under its mark, in pixels. */
const kUnderCamera = 16;
/** How long the camera's beam is, in pixels: past the map's edge. */
const kBeam = 1100;
const kPlane = 'M0-100C9-100 14-84 14-66V-28L96 26V46L14 22V64L40 84V98L0 86L-40 98V84L-14 64V22L-96 46V26L-14-28V-66C-14-84-9-100 0-100Z';

export interface Point {
  /** East of the camera. */
  x: number;
  /** North of it. */
  y: number;
}

export const byBearing = (bearingDeg: number, distance: number): Point => {
  const turned = (bearingDeg * Math.PI) / 180;
  return { x: distance * Math.sin(turned), y: distance * Math.cos(turned) };
};

/** Where a view is from the camera, in nautical miles. Close enough at an airport. */
export const fromCamera = (camera: { latDeg: number; lonDeg: number }, view: { latDeg: number; lonDeg: number }): Point => ({
  x: ((((view.lonDeg - camera.lonDeg + 540) % 360) - 180) * 60) * Math.cos((camera.latDeg * Math.PI) / 180),
  y: (view.latDeg - camera.latDeg) * 60,
});

/** The four ranges typed, the shortest first; nothing if they can't be the map's. */
export function readRanges(typed: string[]): UIMap['rangesNm'] | undefined {
  const ranges = [...new Set(typed.map((text) => (text.trim() ? Number(text.replace(',', '.')) : NaN)))].sort((a, b) => a - b);
  return ranges.length === 4 && ranges.every((nm) => nm >= 0.5 && nm <= 40) ? (ranges as UIMap['rangesNm']) : undefined;
}

/** The one nearest to the range in use. */
export const nearest = (ranges: number[], rangeNm: number) =>
  ranges.reduce((best, nm) => (Math.abs(nm - rangeNm) < Math.abs(best - rangeNm) ? nm : best));

export type Side = 'below' | 'right' | 'left' | 'above';
export interface Box extends Point {
  /** From its middle to its edges. */
  halfX: number;
  halfY: number;
}
export interface Tagged {
  callsign: string;
  spot: Point;
  /** Where its callsign was, to stay there if it can. */
  was?: Side | undefined;
  /** Shown even with no room, where it covers the least. */
  always?: boolean;
}

/** Where a callsign beside `spot` is, in pixels: about 9 for a letter. */
function tagAt({ callsign, spot }: Tagged, side: Side): Box {
  const halfX = callsign.length * 4.5 + 1;
  const [x, y] = { below: [0, -18], above: [0, 18], right: [13 + halfX, 0], left: [-13 - halfX, 0] }[side] as [number, number];
  return { x: spot.x + x, y: spot.y + y, halfX, halfY: 7 };
}

/**
 * Which side of its aircraft each callsign goes, so that none covers another, a `taken` place or the map's edge.
 * The first ones win; one with no room is left out.
 */
export function placeTags(marks: Tagged[], taken: Box[], half: Point): Map<string, Side> {
  const full = [...taken];
  const placed = new Map<string, Side>();
  for (const mark of marks) {
    const sides: Side[] = [...(mark.was ? [mark.was] : []), 'below', 'right', 'left', 'above'];
    const covered = (one: Side) => {
      const tag = tagAt(mark, one);
      if (Math.abs(tag.x) + tag.halfX >= half.x || Math.abs(tag.y) + tag.halfY >= half.y) return Infinity;
      return full.filter((box) => Math.abs(box.x - tag.x) < box.halfX + tag.halfX && Math.abs(box.y - tag.y) < box.halfY + tag.halfY).length;
    };
    const side = sides.find((one) => !covered(one))
      ?? (mark.always ? sides.reduce((best, one) => (covered(one) < covered(best) ? one : best)) : undefined);
    if (!side) continue;
    placed.set(mark.callsign, side);
    full.push(tagAt(mark, side));
  }
  return placed;
}

export interface MapHost {
  /** Asks Spyglass for a command. */
  ask(command: string): void;
  /** Asks for the map to be like this. */
  set(map: UIMap): void;
}

export function openMap(doc: Document, host: MapHost) {
  const { at, make, button, say, fill } = tools(doc);
  const drawing = at('map-drawing');
  const map = at('map');
  const inputs = [...doc.querySelectorAll<HTMLInputElement>('#map-steps input')];
  let state: UIState | undefined;

  at('map-toggle').addEventListener('click', () => {
    if (state) host.set({ ...state.map, shown: !state.map.shown });
  });

  // --- Its ranges
  const typed = () => readRanges(inputs.map((input) => input.value));
  const help = () => say(at('map-help'), typed() ? 'Kept for next time.' : 'Use four different distances, from 0.5 to 40 NM.');
  for (const input of inputs) {
    input.addEventListener('input', help);
    input.addEventListener('change', () => {
      const rangesNm = typed();
      if (state && rangesNm) host.set({ ...state.map, rangesNm, rangeNm: nearest(rangesNm, state.map.rangeNm) });
    });
  }
  let shown = '';
  function showRanges({ rangesNm, rangeNm }: UIMap) {
    fill(at('map-ranges'), rangesNm, String, (nm) => {
      const pick = button(`${nm} NM`, 'choice', () => { if (state) host.set({ ...state.map, rangeNm: Number(nm) }); });
      pick.title = `Show ${nm} NM around the camera`;
      return pick;
    }, (pick, nm) => pick.setAttribute('aria-pressed', String(nm === rangeNm)));
    // Not over what is being typed, unless they have changed.
    if (shown === rangesNm.join()) return;
    shown = rangesNm.join();
    inputs.forEach((input, i) => { input.value = String(rangesNm[i]); });
    help();
  }

  // --- What is on it
  const place = (mark: HTMLElement, { x, y }: Point) => { mark.style.transform = `translate(${x.toFixed(1)}px, ${(-y).toFixed(1)}px)`; };

  function createPlane(callsign: string) {
    const mark = button('', 'plane', () => host.ask(mark.hasAttribute('aria-current') ? 'none' : `track ${callsign}`));
    mark.innerHTML = `<svg aria-hidden="true" viewBox="-104 -104 208 208"><path fill="currentColor" d="${kPlane}"/></svg>`;
    mark.append(make('span'));
    return mark;
  }

  let sides = new Map<string, Side>();
  function draw() {
    if (!state?.map.shown) return;
    const s = state;
    const { rangeNm } = s.map;
    const half = { x: (map.clientWidth || 400) / 2, y: (map.clientHeight || 440) / 2 };
    // The ring at the range fits in it.
    const scale = Math.max(120, Math.min(half.x, half.y) - 16) / rangeNm;
    [0.5, 1, kReach].forEach((times, i) => {
      const r = rangeNm * times * scale;
      drawing.querySelectorAll('.rings circle')[i]!.setAttribute('r', r.toFixed(1));
      const label = drawing.querySelectorAll('text')[i];
      if (!label) return;
      label.setAttribute('y', (-r - 5).toFixed(1));
      say(label, `${rangeNm * times} NM`);
    });

    const held = s.camera === 'held';
    drawing.classList.toggle('held', held);
    const camera = drawing.querySelector<SVGElement>('.camera')!;
    camera.toggleAttribute('hidden', !s.cameraAt);
    if (s.cameraAt) {
      // As wide as the picture, so that what is in it is what the camera sees.
      const edge = byBearing(s.cameraAt.widthDeg / 2, kBeam);
      const [x, y] = [edge.x.toFixed(1), (-edge.y).toFixed(1)];
      drawing.querySelector('.beam')!.setAttribute('d', `M0 0L-${x} ${y}A${kBeam} ${kBeam} 0 0 1 ${x} ${y}Z`);
      drawing.querySelector('.aim')!.setAttribute('transform', `rotate(${s.cameraAt.headingDeg})`);
    }

    const onMap = ({ x, y }: Point) => Math.abs(x) < half.x - 6 && Math.abs(y) < half.y - 6;
    const spots = !s.cameraAt ? [] : s.views
      .filter((v) => !(v.icao === s.at?.icao && v.name === s.at.name))
      .map((view) => {
        const { x, y } = fromCamera(s.cameraAt!, view);
        return { view, spot: { x: x * scale, y: y * scale } };
      })
      .filter(({ spot }) => onMap(spot) && Math.hypot(spot.x, spot.y) > kUnderCamera);
    fill<{ view: UIView; spot: Point }>(at('map-views'), spots, ({ view }) => `${view.icao} ${view.name}`, (key) => {
      const mark = button('', 'spot', () => host.ask(`position load ${key}`));
      mark.title = `${key.split(' ')[1]}: move the camera here`;
      mark.ariaLabel = mark.title;
      return mark;
    }, (mark, { spot }) => place(mark, spot));

    let line = '';
    const planes: { plane: UIAircraft; callsign: string; spot: Point; followed: boolean }[] = [];
    for (const plane of s.nearby) {
      const spot = byBearing(plane.bearingDeg, plane.distanceNm * scale);
      const followed = plane.callsign === s.following?.callsign;
      // The followed one waits at the edge, so that it is never lost.
      const over = Math.max(1, Math.abs(spot.x) / (half.x - 40), Math.abs(spot.y) / (half.y - 30));
      // Most aircraft at a big airport are parked, and would hide those that move.
      const parked = !plane.phase || plane.phase === 'stand';
      if (!followed && (parked || !onMap(spot) || plane.distanceNm > rangeNm * kReach)) continue;
      const shownAt = { x: spot.x / over, y: spot.y / over };
      planes.push({ plane, followed, callsign: plane.callsign, spot: followed ? shownAt : spot });
      const away = Math.hypot(shownAt.x, shownAt.y);
      if (followed && away > 50) {
        const from = byBearing(plane.bearingDeg, 18);
        const to = byBearing(plane.bearingDeg, away - 18);
        line = `M${from.x.toFixed(1)} ${(-from.y).toFixed(1)}L${to.x.toFixed(1)} ${(-to.y).toFixed(1)}`;
      }
    }
    drawing.querySelector('.line')!.setAttribute('d', line);
    // The most wanted callsigns first: the followed one's, then in the air, then on the ground, the nearest first.
    const rank = (item: (typeof planes)[number]) => (item.followed ? 0 : onGround(item.plane.phase) ? 2 : 1);
    const tagged = planes.filter((item) => rank(item) < 2 || rangeNm < kFarNm).sort((a, b) => rank(a) - rank(b));
    const box = ({ x, y }: Point, halfX: number, halfY = halfX): Box => ({ x, y, halfX, halfY });
    sides = placeTags(tagged.map(({ callsign, spot, followed }) => ({ callsign, spot, was: sides.get(callsign), always: followed })), [
      ...planes.map(({ spot }) => box(spot, 9)),
      ...spots.map(({ spot }) => box(spot, 5)),
      box({ x: 0, y: 0 }, 14),
      ...[0.5, 1].map((times) => box({ x: 0, y: rangeNm * times * scale + 10 }, 24, 8)),
      box({ x: 0, y: half.y - 24 }, half.x, 24), // the ranges
    ], half);
    fill(at('map-planes'), planes, ({ plane }) => plane.callsign, createPlane, (mark, item) => {
      const { plane, spot, followed } = item;
      mark.toggleAttribute('aria-current', followed);
      mark.className = `plane ${!onGround(plane.phase) ? '' : rangeNm < kFarNm ? 'taxiing' : 'dot'} ${sides.get(plane.callsign) ?? 'untagged'}`;
      place(mark, spot);
      mark.querySelector('path')!.setAttribute('transform', `rotate(${plane.headingDeg ?? 0})`);
      say(mark.children[1]!, plane.callsign);
      const about = [plane.aircraftType, height(plane.altitudeFt, plane.phase)].filter(Boolean).join(', ');
      const tip = `${followed ? 'Stop following' : 'Follow'} ${plane.callsign}${about && ` (${about})`}`;
      if (mark.title !== tip) mark.ariaLabel = mark.title = tip;
    });
  }
  if (typeof ResizeObserver !== 'undefined') new ResizeObserver(draw).observe(map);

  return (s: UIState) => {
    state = s;
    map.hidden = !s.map.shown;
    doc.body.classList.toggle('mapped', s.map.shown);
    say(at('map-toggle'), s.map.shown ? 'Hide map' : 'Show map');
    showRanges(s.map);
    draw();
  };
}
