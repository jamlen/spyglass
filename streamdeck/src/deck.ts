// What one Stream Deck shows and does, apart from Stream Deck itself: its keys' faces, what a press asks of
// Spyglass, and the pages of saved views and aircraft, which take over all of Spyglass's keys (ADR 0022 rule 5).
import type { DeckAircraft, DeckStatus, DeckView } from '../../protocol/generated/streamdeck/messages';
import { startsOf, TILE, type DialId, type KeyId } from './actions';
import * as art from './art';
import type { Ask } from './connection';
import { LEAST_KEYS } from './layouts';
import { byDistance, keep } from './slots';

const { AMBER, APPROACH, DEPARTING, GREEN, MIST, SKY, STAND, TAXI, WHITE } = art;

/** One of Spyglass's keys on the deck. `id` names it to Stream Deck. */
export interface Key {
  id: string;
  key: KeyId | typeof TILE;
  /** The callsigns a `matching` key shows, as typed. */
  filter?: string;
  row: number;
  column: number;
}

type Page = 'main' | 'views' | 'nearby' | 'stand' | 'matching';

/** What a key looks like and does when pressed. A dim key does nothing. */
export interface Face {
  art: string;
  dim: boolean;
  act: Act;
  /** What holding it does, in place of `act`. */
  held?: Act;
  /** Holding it repeats `act`. */
  repeats?: boolean;
}

/** `airport` is whose views the page shows; without it, a folder for each airport. `filter` is whose callsigns. */
type Act = Ask | Opening | { more: true } | null;
export interface Opening {
  page: Page;
  airport?: string;
  filter?: string;
}

/** What came of a press. */
export interface Outcome {
  ask?: Ask;
  /** Nothing could be done: flash the key. */
  refused?: boolean;
  /** Go to the profile of tiles, and `open` this there. */
  tiles?: Opening;
  /** Go back from the profile of tiles to the user's own. */
  leave?: boolean;
}

const cycle = <T>(values: readonly T[], now: T): T => values[(values.indexOf(now) + 1) % values.length]!;
const step = (n: number, by: number, count: number): number => (((n + by) % count) + count) % count;
const capital = (word: string): string => word.charAt(0).toUpperCase() + word.slice(1);

type AutoZoom = 'off' | 'wide' | 'spotter';
/** The auto-zoom in use, by its command's word: the link calls wide `on`. */
const zoomOf = (s: DeckStatus | null): AutoZoom => (s?.autoZoom === 'on' ? 'wide' : (s?.autoZoom ?? 'off'));
const LABELS = ['off', 'on', 'active', 'all'] as const;
const COLOURS = ['auto', 'day', 'night'] as const;

const sameView = (a: { icao: string; name: string } | null, b: { icao: string; name: string } | null): boolean =>
  a?.icao === b?.icao && a?.name === b?.name;

const goTo = (v: DeckView): Ask => ({ command: `acquire ${v.icao} ${v.name}` });
const press = (lookRight: number, lookUp: number, zoomIn: number): Ask => ({ press: { lookRight, lookUp, zoomIn } });

/** A saved view's name, such as `t5-roof`, as a person would write it: T5 roof. */
export const spoken = (name: string): string =>
  capital(
    name
      .split(/[-_]+/)
      .filter(Boolean)
      .map((word) => (/\d/.test(word) ? word.toUpperCase() : word))
      .join(' '),
  );

/** The same on up to two lines. */
function lines(name: string): string[] {
  const words = spoken(name).split(' ');
  const half = Math.ceil(words.length / 2);
  return words.length < 2 ? words : [words.slice(0, half).join(' '), words.slice(half).join(' ')];
}

/** The views at the airport the camera is at. Keys never offer another's unasked: it would take the user away. */
const viewsHere = (s: DeckStatus): DeckView[] => s.views.filter((v) => v.icao === s.airport);

const onStand = (s: DeckStatus): DeckAircraft[] => s.nearby.filter((a) => a.phase === 'stand');
const onTheMove = (s: DeckStatus): DeckAircraft[] => s.nearby.filter((a) => a.phase !== 'stand');

/** The airports with views: the camera's first, then by name. */
function airports(s: DeckStatus): string[] {
  const others = new Set(s.views.map((v) => v.icao));
  const here = s.airport !== null && s.airport !== undefined && others.delete(s.airport) ? [s.airport] : [];
  return [...here, ...[...others].sort()];
}

/** The name `Save view` gives: the first `view-<n>` the airport hasn't got. Spyglass puts where the camera is instead, such as `27l-threshold`, if it can tell (ADR 0022 rule 4). */
export function freeName(views: readonly DeckView[], icao: string): string {
  const taken = new Set(views.filter((v) => v.icao === icao).map((v) => v.name));
  let n = 1;
  while (taken.has(`view-${n}`)) ++n;
  return `view-${n}`;
}

export class Deck {
  private page: Page = 'main';
  // Where Back goes from the page of aircraft on stand.
  private above: Page = 'main';
  private airport: string | undefined;
  private filter: string | undefined;
  private part = 0;
  // Those near the camera, the nearest first, and those on the page of them, in the keys' order.
  private near: string[] = [];
  private listed: (string | null)[] = [];
  private pickedAircraft: string | null = null;
  private pickedView: { icao: string; name: string } | null = null;
  private faces = new Map<string, Face>();
  // Whether the keys are those of the profile of tiles.
  private tiled = false;
  // Where auto-zoom goes from wide: away from the end it was last at.
  private afterWide: AutoZoom = 'spotter';

  /** Back to the user's own keys. */
  home(): void {
    this.page = 'main';
    this.above = 'main';
    this.airport = undefined;
    this.filter = undefined;
    this.part = 0;
    this.listed = [];
  }

  /** Shows a page, or the user's own keys. */
  open({ page, airport, filter }: Opening): void {
    const from = this.page;
    this.home();
    this.page = page;
    if (page === 'stand') this.above = from;
    this.airport = airport;
    this.filter = filter;
  }

  /** Whether the keys or dials show aircraft near the camera. */
  showsNearby(keys: readonly Key[], dials: readonly DialId[]): boolean {
    return ['nearby', 'stand', 'matching'].includes(this.page) || dials.includes('dial-aircraft') || keys.some((k) => ['aircraft', 'matching', 'next-aircraft', 'following'].includes(k.key));
  }

  /** Each key's face now, by its `id`. A press does what the face last drawn says, even if things have changed. */
  draw(keys: readonly Key[], status: DeckStatus | null): ReadonlyMap<string, Face> {
    if (!status || keys.length < LEAST_KEYS) this.home();
    this.nextZoom(status);
    this.tiled = keys.some((k) => k.key === TILE);
    const order = [...keys].sort((a, b) => a.row - b.row || a.column - b.column);
    const faces = this.page === 'main' ? this.mainFaces(order, status) : this.pageFaces(order.length, status!);
    this.faces = new Map(order.map((k, i) => [k.id, faces[i]!]));
    return this.faces;
  }

  /** The face `id` last had. */
  face(id: string): Face | undefined {
    return this.faces.get(id);
  }

  /** A key was pressed, or `held`. `keys` is how many there are, as a page needs a few. `elsewhere`: pages open on the profile of tiles. */
  press(id: string, held: boolean, keys: number, elsewhere = false): Outcome {
    const face = this.faces.get(id);
    const act = held ? face?.held : face?.act;
    if (!face || !act) return face?.art ? { refused: true } : {};
    if (face.dim) return { refused: true };
    if ('page' in act) {
      if (elsewhere && !this.tiled) return { tiles: act };
      if (keys < LEAST_KEYS) return { refused: true };
      this.open(act);
      return this.tiled && act.page === 'main' ? { leave: true } : {};
    }
    if ('more' in act) {
      ++this.part;
      return {};
    }
    if (this.page !== 'main') this.home();
    return this.tiled ? { ask: act, leave: true } : { ask: act };
  }

  /** What `key` does in one of Stream Deck's multi-actions, where it has no face. */
  once(key: KeyId, status: DeckStatus | null, filter?: string): Outcome {
    // A folder can't open there, so it is the first aircraft in it.
    const first = key === 'matching' && status ? matches(status, filter)[0] : undefined;
    if (first) return { ask: { command: `track ${first.callsign}` } };
    const face = this.keyFace(key, status);
    return face.dim || !face.act || 'page' in face.act || 'more' in face.act ? { refused: true } : { ask: face.act };
  }

  /** `key`'s face before Spyglass has said anything, for its picture in the software. */
  plain(key: KeyId): Face {
    return this.keyFace(key, null);
  }

  private mainFaces(order: readonly Key[], status: DeckStatus | null): Face[] {
    // The profile of tiles with no page open, as when the user chose it: only the way out.
    if (this.tiled) return order.map((_, i) => (i === 0 ? backFace('main') : empty()));
    const count = (key: KeyId) => order.filter((k) => k.key === key).length;
    const views = this.viewFaces(status, count('view'));
    const near = this.nearFaces(status, count('aircraft'));
    return order.map((k) => {
      if (k.key === 'view') return views.shift()!;
      if (k.key === 'aircraft') return near.shift()!;
      return this.keyFace(k.key as KeyId, status, k.filter);
    });
  }

  // This airport's views on `room` keys; if there are more, here or elsewhere, the last key opens the page of them.
  private viewFaces(status: DeckStatus | null, room: number): Face[] {
    const views = status ? viewsHere(status) : [];
    const all = status?.views.length ?? 0;
    const more = views.length > room || all > views.length;
    const shown = more ? room - 1 : room;
    const faces = Array.from({ length: room }, (_, i) => (i < shown && views[i] ? viewFace(views[i], status!) : empty()));
    if (more && room > 0) faces[room - 1] = countFace('All views', `${all} saved`, 'views');
    return faces;
  }

  // Those on stand are in a folder, as they would take the keys from the ones on the move. The last key opens it, or if
  // there are more on the move than keys, the page of them, which has the folder too.
  private nearFaces(status: DeckStatus | null, room: number): Face[] {
    const moving = status ? onTheMove(status) : [];
    const parked = status ? onStand(status).length : 0;
    const shown = parked > 0 || moving.length > room ? room - 1 : room;
    this.near = byDistance(this.near, moving);
    const faces = this.near.slice(0, Math.max(shown, 0)).map((callsign) => aircraftFace(moving, callsign, status));
    while (faces.length < room) faces.push(empty());
    if (shown < room && room > 0) faces[room - 1] = moving.length > shown ? countFace('All nearby', `${moving.length + parked} aircraft`, 'nearby') : standFace(parked);
    return faces;
  }

  private pageFaces(room: number, status: DeckStatus): Face[] {
    const names = airports(status);
    // With one airport there is nothing to choose between.
    const shown = this.airport !== undefined && names.includes(this.airport) ? this.airport : names.length === 1 ? names[0] : undefined;
    const up: Page = this.page === 'stand' ? this.above : this.page === 'views' && shown !== undefined && names.length > 1 ? 'views' : 'main';
    let second: Face;
    let items: Face[];
    if (this.page === 'views') {
      const views = status.views.filter((v) => v.icao === shown);
      // Saving is always at the airport the camera is at, so it isn't offered among another's views.
      second = shown === undefined || shown === status.airport ? this.keyFace('save', status) : noteFace('Views at', shown);
      items = shown === undefined ? names.map((icao) => folderFace(icao, status)) : views.map((v) => viewFace(v, status));
      if (items.length === 0) items = [noteFace('No views', 'saved yet')];
    } else {
      second = this.keyFace('stop', status);
      const parked = onStand(status);
      const those = this.page === 'matching' ? matches(status, this.filter) : this.page === 'stand' ? parked : onTheMove(status);
      const wanted = this.page === 'matching' ? those.map((a) => a.callsign) : byDistance([], those);
      this.listed = keep(this.listed, wanted);
      items = this.listed.map((callsign) => aircraftFace(those, callsign, status));
      if (this.page === 'nearby' && parked.length > 0) items.unshift(standFace(parked.length));
      if (items.every((face) => !face.act)) items = [status.camera === 'held' ? noteFace('No aircraft', 'nearby') : noteFace('Take the', 'camera first')];
    }
    let space = room - 2;
    let more: Face[] = [];
    if (items.length > space) {
      --space;
      const parts = Math.ceil(items.length / space);
      this.part %= parts;
      more = [{ art: art.line('M38 24L64 46L38 68') + art.text(`${this.part + 1} of ${parts}`, 90), dim: false, act: { more: true } }];
      items = items.slice(this.part * space, (this.part + 1) * space);
    }
    while (items.length < space) items.push(empty());
    return [backFace(up), second, ...items, ...more];
  }

  private keyFace(key: KeyId, s: DeckStatus | null, filter?: string): Face {
    const held = s?.camera === 'held';
    // Works whenever Spyglass runs, or only with the camera.
    const always = (drawn: string, act: Act): Face => ({ art: drawn, dim: !s, act });
    const withCamera = (drawn: string, act: Act): Face => ({ art: drawn, dim: !held, act });
    const look = (heading: number, right: number, up: number): Face => ({ ...withCamera(art.arrow(heading), press(right, up, 0)), repeats: true });
    switch (key) {
      case 'camera': {
        const taken = s !== null && s.camera !== 'free';
        const words = !s ? 'Not running' : !s.sim ? 'No sim' : held ? 'Held' : taken ? 'Asking' : 'Take camera';
        return always(
          art.ring(40, 22, taken ? AMBER : MIST) + (held ? art.dot(40, 9, AMBER) : '') + art.text(words, 86, { colour: taken ? AMBER : WHITE }),
          { command: taken ? 'release' : 'acquire' },
        );
      }
      case 'following': {
        const f = s?.following;
        if (!f) return always(art.ring(38, 22, MIST) + art.text('No aircraft', 84, { size: 15, colour: MIST }), { page: 'nearby' });
        const about = [f.aircraftType, f.distanceNm === null ? null : `${f.distanceNm.toFixed(1)} NM`].filter(Boolean).join('  ');
        return {
          ...always(
            art.aircraft(50, 21, 0.14, 45, f.found ? AMBER : MIST) +
              tag(f.callsign, f.phase, f.found ? about : held ? 'not found' : 'waiting'),
            { page: 'nearby' },
          ),
          held: { command: 'none' },
        };
      }
      case 'stop': {
        const face = always(art.ring(40, 20, WHITE) + art.line('M36 54L64 26') + art.text('Stop following', 86, { size: 13 }), { command: 'none' });
        return { ...face, dim: !s?.following };
      }
      case 'up':
        return look(0, 0, 1);
      case 'down':
        return look(180, 0, -1);
      case 'left':
        return look(270, -1, 0);
      case 'right':
        return look(90, 1, 0);
      case 'centre': {
        const colour = s?.moved ? AMBER : MIST;
        return withCamera(
          art.ring(40, 20, colour) + art.line('M50 12V24M50 56V68M22 40H34M66 40H78', colour) + art.text('Centre', 88, { size: 16 }),
          { command: 'reset' },
        );
      }
      case 'zoom-in':
        return { ...withCamera(art.line('M50 26V62M32 44H68') + art.text('Zoom in', 88, { size: 15 }), press(0, 0, 1)), repeats: true };
      case 'zoom-out':
        return { ...withCamera(art.line('M32 44H68') + art.text('Zoom out', 88, { size: 15 }), press(0, 0, -1)), repeats: true };
      case 'autozoom': {
        const now = zoomOf(s);
        return always(art.setting('Auto-zoom', capital(now), now !== 'off'), { command: `autozoom ${this.nextZoom(s)}` });
      }
      case 'labels': {
        const now = s?.label ?? 'off';
        return always(art.setting('Labels', capital(now), now !== 'off'), { command: `labels ${cycle(LABELS, now)}` });
      }
      case 'label-style': {
        const now = s?.labelStyle ?? 'card';
        return always(art.setting('Label style', capital(now), false), { command: `labels ${now === 'card' ? 'radar' : 'card'}` });
      }
      case 'label-colour': {
        const now = s?.labelLook ?? 'auto';
        return always(art.setting('Label colour', capital(now), false), { command: `labels ${cycle(COLOURS, now)}` });
      }
      case 'swing': {
        const on = s?.cinematic ?? true;
        return always(art.setting('New aircraft', on ? 'Swing' : 'Jump', false), { command: `cinematic ${on ? 'off' : 'on'}` });
      }
      case 'views':
        return always(art.line('M50 66C50 66 28 46 28 32A22 22 0 0 1 72 32C72 46 50 66 50 66Z') + art.text('Views', 90), { page: 'views', airport: s?.airport ?? undefined });
      case 'nearby':
        return always(
          art.aircraft(32, 30, 0.13, 20) + art.aircraft(66, 28, 0.13, 80) + art.aircraft(50, 54, 0.13, -30) + art.text('Nearby', 90),
          { page: 'nearby' },
        );
      case 'save': {
        const icao = s?.airport || null;
        const face = withCamera(art.line('M50 24V56M34 40H66', GREEN) + art.text('Save view', 86, { size: 16 }), s && icao ? { command: `position save ${icao} ${freeName(s.views, icao)}` } : null);
        return { ...face, dim: face.dim || !icao };
      }
      case 'next-view': {
        const next = s ? this.viewBy(s, 1, s.at) : null;
        const face = always(art.viewMark(90, WHITE) + art.text('Next', 66) + art.text('view', 86), next && goTo(next));
        return { ...face, dim: !next };
      }
      case 'next-aircraft': {
        const next = s ? this.aircraftBy(s, 1, s.following?.callsign ?? null) : null;
        const face = withCamera(art.aircraft(50, 26, 0.15, 90) + art.text('Next', 66) + art.text('aircraft', 86), next ? { command: `track ${next}` } : null);
        return { ...face, dim: face.dim || !next };
      }
      // Alone, as in a multi-action or an icon: the first of them.
      case 'view':
        return s && viewsHere(s)[0] ? viewFace(viewsHere(s)[0]!, s) : { art: art.viewMark(45, WHITE) + art.text('Saved', 62) + art.text('view', 82), dim: true, act: null };
      case 'aircraft':
        return s && onTheMove(s)[0]
          ? aircraftFace(s.nearby, onTheMove(s)[0]!.callsign, s)
          : { art: art.aircraft(50, 28, 0.15, 45) + art.text('Nearby', 66) + art.text('aircraft', 86), dim: true, act: null };
      case 'matching':
        return matchingFace(s, filter);
    }
  }

  // Back and forth: off, wide, spotter, wide, off. Each status is seen here, so a change made elsewhere counts too.
  private nextZoom(s: DeckStatus | null): AutoZoom {
    const now = zoomOf(s);
    if (s && now !== 'wide') this.afterWide = now === 'off' ? 'spotter' : 'off';
    return now === 'wide' ? this.afterWide : 'wide';
  }

  // This airport's view `by` places from `from`, or the first if that isn't one.
  private viewBy(s: DeckStatus, by: number, from: { icao: string; name: string } | null): DeckView | null {
    const views = viewsHere(s);
    const at = views.findIndex((v) => sameView(v, from));
    return views[at < 0 ? 0 : step(at, by, views.length)] ?? null;
  }

  private aircraftBy(s: DeckStatus, by: number, from: string | null): string | null {
    const moving = onTheMove(s);
    const at = moving.findIndex((a) => a.callsign === from);
    return moving[at < 0 ? 0 : step(at, by, moving.length)]?.callsign ?? null;
  }

  /** A dial's part of the touch strip. */
  dial(dial: DialId, s: DeckStatus | null): string {
    const held = s?.camera === 'held';
    switch (dial) {
      case 'dial-aircraft': {
        const pick = this.pickedAircraft ?? s?.following?.callsign ?? '-';
        return art.dialSvg('Aircraft', pick, pick === s?.following?.callsign ? AMBER : WHITE, !held);
      }
      case 'dial-zoom': {
        const auto = zoomOf(s);
        return art.dialSvg('Zoom', auto === 'wide' ? 'Wide' : auto === 'spotter' ? 'Spotter' : s?.zoom ? `${s.zoom.toFixed(1)}x` : '-', auto === 'off' ? WHITE : AMBER, !held);
      }
      case 'dial-look':
      case 'dial-tilt':
        return art.dialSvg(dial === 'dial-look' ? 'Look' : 'Tilt', s?.moved ? 'Moved' : 'Centred', s?.moved ? AMBER : WHITE, !held);
      case 'dial-view': {
        const pick = this.pickedView ?? s?.at ?? null;
        return art.dialSvg('View', pick ? spoken(pick.name) : '-', pick && sameView(pick, s?.at ?? null) ? GREEN : WHITE, !s || viewsHere(s).length === 0);
      }
      case 'dial-labels': {
        const now = s?.label ?? 'off';
        return art.dialSvg('Labels', capital(now), now === 'off' ? WHITE : AMBER, !s);
      }
    }
  }

  /** A dial was turned by `ticks`, clockwise if over 0, while pushed in or not. */
  turn(dial: DialId, ticks: number, pushed: boolean, s: DeckStatus | null): Outcome {
    if (!s || (s.camera !== 'held' && dial !== 'dial-view' && dial !== 'dial-labels')) return { refused: true };
    const by = Math.max(-50, Math.min(50, ticks));
    switch (dial) {
      case 'dial-aircraft':
        this.pickedAircraft = this.aircraftBy(s, by, this.pickedAircraft ?? s.following?.callsign ?? null);
        return {};
      case 'dial-zoom':
        return { ask: press(0, 0, by) };
      case 'dial-look':
        return { ask: pushed ? press(0, by, 0) : press(by, 0, 0) };
      case 'dial-tilt':
        return { ask: press(0, by, 0) };
      case 'dial-view': {
        const view = this.viewBy(s, by, this.pickedView ?? s.at);
        this.pickedView = view && { icao: view.icao, name: view.name };
        return {};
      }
      case 'dial-labels': {
        const next = LABELS[Math.max(0, Math.min(LABELS.length - 1, LABELS.indexOf(s.label) + Math.sign(by)))]!;
        return next === s.label ? {} : { ask: { command: `labels ${next}` } };
      }
    }
  }

  /** A dial was pushed and let go without a turn, or its part of the touch strip was tapped. */
  push(dial: DialId, s: DeckStatus | null): Outcome {
    if (!s || (s.camera !== 'held' && dial !== 'dial-view' && dial !== 'dial-labels')) return { refused: true };
    switch (dial) {
      case 'dial-aircraft': {
        const pick = this.pickedAircraft;
        this.pickedAircraft = null;
        return pick ? { ask: { command: `track ${pick}` } } : {};
      }
      case 'dial-zoom':
        return { ask: { command: `autozoom ${this.nextZoom(s)}` } };
      case 'dial-look':
      case 'dial-tilt':
        return { ask: { command: 'reset' } };
      case 'dial-view': {
        const pick = s.views.find((v) => sameView(v, this.pickedView));
        this.pickedView = null;
        return pick ? { ask: goTo(pick) } : {};
      }
      case 'dial-labels':
        return { ask: { command: `labels ${s.labelStyle === 'card' ? 'radar' : 'card'}` } };
    }
  }
}

const PHASES = { stand: ['On stand', STAND], taxi: ['Taxiing', TAXI], departing: ['Departing', DEPARTING], approach: ['Approach', APPROACH], flying: ['Flying', SKY] } as const;

const phaseColour = (phase: DeckAircraft['phase'] | undefined): string => (phase ? PHASES[phase][1] : WHITE);

/** What an aircraft's key says of it: its callsign, where it is in its flight if that is known, and `about`. */
function tag(callsign: string, phase: DeckAircraft['phase'] | undefined, about: string, colour = WHITE): string {
  return art.text(callsign, 56, { size: 20, colour }) + (phase ? art.band(PHASES[phase][0], 61, PHASES[phase][1]) : '') + art.text(about, 93, { size: 13, colour: MIST, weight: 'plain' });
}

// Those on stand too, as there are few of one airline, but after the ones on the move.
function matches(s: DeckStatus, filter: string | undefined): DeckAircraft[] {
  const starts = startsOf(filter);
  const those = s.nearby.filter((a) => starts.some((start) => a.callsign.toUpperCase().startsWith(start)));
  const parked = (a: DeckAircraft) => Number(a.phase === 'stand');
  return those.sort((a, b) => parked(a) - parked(b) || a.distanceNm - b.distanceNm);
}

/** What a filter's keys call it: `VCP`, or `VCP +2` for three. */
function filterName(filter: string | undefined): string {
  const [first = '', ...others] = startsOf(filter);
  return first.slice(0, 7) + (others.length > 0 ? ` +${others.length}` : '');
}

/** The folder of the aircraft `filter` is for. */
function matchingFace(s: DeckStatus | null, filter: string | undefined): Face {
  const name = filterName(filter);
  if (!name) return { ...folder('Callsign', 'Type it in settings', WHITE, null), dim: true };
  const count = s ? matches(s, filter).length : 0;
  const about = count > 0 ? `${count} aircraft` : s?.camera === 'held' ? 'None nearby' : 'Nearby';
  return { ...folder(`All ${name}`, about, WHITE, { page: 'matching', filter }), dim: count === 0 };
}

const backFace = (page: Page): Face => ({ art: art.line('M62 24L36 46L62 68') + art.text('Back', 90), dim: false, act: { page } });

const empty = (): Face => ({ art: '', dim: false, act: null });

const noteFace = (first: string, second: string): Face => ({
  art: art.text(first, 48, { size: 15, colour: MIST }) + art.text(second, 68, { size: 15, colour: MIST }),
  dim: false,
  act: null,
});

const countFace = (name: string, count: string, page: Page): Face => ({
  art: art.text(name, 46) + art.text(count, 70, { size: 13, colour: MIST, weight: 'plain' }),
  dim: false,
  act: { page },
});

/** An airport's folder of views; the camera's is green. */
function folderFace(icao: string, s: DeckStatus): Face {
  const count = s.views.filter((v) => v.icao === icao).length;
  const colour = icao === s.airport ? GREEN : WHITE;
  return folder(icao, count === 1 ? '1 view' : `${count} views`, colour, { page: 'views', airport: icao });
}

/** The folder of the aircraft on stand. */
const standFace = (count: number): Face => folder('On stand', `${count} aircraft`, STAND, { page: 'stand' }, WHITE);

const folder = (name: string, about: string, colour: string, act: Act, words = colour): Face => ({
  art:
    art.line('M28 18H44L50 25H72V46H28Z', colour) +
    art.text(name, 72, { size: Math.min(20, Math.floor(150 / name.length)), colour: words }) +
    art.text(about, 90, { size: 13, colour: MIST, weight: 'plain' }),
  dim: false,
  act,
});

function viewFace(v: DeckView, s: DeckStatus): Face {
  const colour = sameView(v, s.at) ? GREEN : WHITE;
  const words = lines(v.name);
  // At another airport, its name goes in the corner.
  const elsewhere = v.icao === s.airport ? '' : art.text(v.icao, 16, { size: 11, colour: MIST, x: 20, room: 30 });
  const name = words.map((w, i) => art.text(w, words.length > 1 ? 66 + i * 20 : 74, { colour })).join('');
  return { art: art.viewMark(v.headingDeg, colour) + elsewhere + name, dim: false, act: goTo(v) };
}

function aircraftFace(all: readonly DeckAircraft[], callsign: string | null, s: DeckStatus | null): Face {
  const a = all.find((each) => each.callsign === callsign);
  if (!a || !s) return empty();
  const followed = s.following?.callsign === a.callsign;
  return {
    art:
      (followed ? art.ring(21, 17, AMBER) : '') +
      art.aircraft(50, 21, 0.11, a.headingDeg ?? 45, phaseColour(a.phase)) +
      tag(a.callsign, a.phase, [a.aircraftType, `${a.distanceNm.toFixed(1)} NM`].filter(Boolean).join('  '), followed ? AMBER : WHITE),
    dim: false,
    act: { command: `track ${a.callsign}` },
  };
}
