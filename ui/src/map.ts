// The map around the camera, north up (ADR 0021 rule 8).
import type { UIAircraft, UIMap, UIState, UIView } from '../../protocol/generated/ui/messages';
import { tools } from './dom';
import { height, onGround } from './words';

/** The furthest it shows, in times its range: where its outer ring is. */
const kReach = 1.5;
/** From this range up, parked aircraft have no callsign: they would pile up on each other. */
const kFarNm = 8;
/** A view nearer than this to the camera would be under its mark, in pixels. */
const kUnderCamera = 16;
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

/** Which of the marks can have their callsign under them without covering another's: the first ones win. */
export function withTags<T extends { spot: Point; callsign: string }>(marks: T[]): Set<T> {
  const shown = new Set<T>();
  const wide = (mark: T) => mark.callsign.length * 9; // about, in pixels
  for (const mark of marks) {
    const covers = [...shown].some((other) =>
      Math.abs(other.spot.y - mark.spot.y) < 14 && Math.abs(other.spot.x - mark.spot.x) < (wide(other) + wide(mark)) / 2 + 2);
    if (!covers) shown.add(mark);
  }
  return shown;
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
    if (s.cameraAt) drawing.querySelector('.aim')!.setAttribute('transform', `rotate(${s.cameraAt.headingDeg.toFixed(1)})`);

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
      const over = Math.max(1, Math.abs(spot.x) / (half.x - 24), Math.abs(spot.y) / (half.y - 30));
      if (!followed && (!onMap(spot) || plane.distanceNm > rangeNm * kReach)) continue;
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
    // The followed one's first, then those in the air, the nearest first.
    const rank = ({ plane, followed }: (typeof planes)[number]) => (followed ? 0 : onGround(plane.phase) ? 2 : 1);
    const tagged = withTags(planes
      .filter(({ plane, followed }) => followed || !onGround(plane.phase) || rangeNm < kFarNm)
      .sort((a, b) => rank(a) - rank(b)));
    fill(at('map-planes'), planes, ({ plane }) => plane.callsign, createPlane, (mark, item) => {
      const { plane, spot, followed } = item;
      const parked = onGround(plane.phase);
      mark.toggleAttribute('aria-current', followed);
      mark.classList.toggle('grounded', parked);
      place(mark, spot);
      mark.querySelector('path')!.setAttribute('transform', `rotate(${plane.headingDeg ?? 0})`);
      const [, tag] = mark.children;
      say(tag!, plane.callsign);
      mark.classList.toggle('untagged', !tagged.has(item));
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
