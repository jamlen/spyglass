// What the window says, worked out from what Spyglass sends it.
import type { AircraftPhase, UIState } from '../../protocol/generated/ui/messages';

export const simName = { msfs: 'MSFS', xplane: 'X-Plane' } as const;

export const sentence = (text: string) => text.charAt(0).toUpperCase() + text.slice(1);

/** What Spyglass is connected to. */
export function links({ sim, euroScope }: UIState): string {
  const others = [sim && simName[sim], euroScope && 'EuroScope'].filter(Boolean);
  return others.length ? `Connected to ${others.join(' and ')}` : 'Not connected yet';
}

const groundPhases = new Set<AircraftPhase | null | undefined>(['stand', 'taxi', 'departing']);
export const onGround = (phase: AircraftPhase | null | undefined) => groundPhases.has(phase);

/** Where an aircraft is in its flight, in the Stream Deck's words. */
export const phases = { stand: 'On stand', taxi: 'Taxiing', departing: 'Departing', approach: 'Approach', flying: 'Flying' } as const satisfies Record<AircraftPhase, string>;

/** An aircraft's height; empty if it isn't known. */
export function height(altitudeFt: number | null, phase: AircraftPhase | null | undefined): string {
  if (onGround(phase)) return 'ground';
  return altitudeFt === null ? '' : `${altitudeFt.toLocaleString('en-GB')} ft`;
}

export const distance = (nm: number | null) => (nm === null ? '' : `${nm.toFixed(1)} NM`);

/** What the camera is on, as a headline and a line under it, with a shorter one for a small window. */
export function headline(s: UIState): { title: string; detail: string; brief?: string } {
  if (!s.sim) return { title: 'Start a flight in your sim', detail: 'Spyglass connects to MSFS 2024 or X-Plane 12 by itself.' };
  const sim = simName[s.sim];
  const f = s.following;
  if (s.camera === 'asking') return { title: `Asking ${sim} for the camera`, detail: f ? `It will follow ${f.callsign}.` : 'This takes a moment.' };
  if (s.camera === 'free') {
    if (s.lost) return { title: sentence(s.lost), detail: `So Spyglass let go of the camera.${f ? ` It was following ${f.callsign}.` : ''}` };
    return { title: `${sim} has the camera`, detail: f ? `Take it to follow ${f.callsign}.` : 'Take it to look around and follow aircraft.' };
  }
  if (f) {
    if (!f.found) return { title: f.callsign, detail: `Looking for it in ${sim}. The camera keeps its aim.` };
    const route = f.origin && f.destination ? `from ${f.origin} to ${f.destination}` : f.origin ? `from ${f.origin}` : f.destination ? `to ${f.destination}` : '';
    const high = height(f.altitudeFt, f.phase);
    const far = f.distanceNm === null ? '' : `${distance(f.distanceNm)} from ${s.at ? s.at.name : 'the camera'}`;
    const list = (...parts: (string | null)[]) => sentence(parts.filter(Boolean).join(', '));
    return {
      title: f.callsign,
      detail: list([f.aircraftType, route].filter(Boolean).join(' '), high === 'ground' ? 'on the ground' : high && `at ${high}`, far),
      brief: list(f.aircraftType, high === 'ground' ? phases[f.phase!].toLowerCase() : high, distance(f.distanceNm)),
    };
  }
  const title = s.at ? `${s.at.icao} ${s.at.name}` : s.airport ? `Looking around ${s.airport}` : 'Looking around';
  return { title, detail: 'Pick an aircraft to follow it, here or in EuroScope.', brief: 'Pick an aircraft to follow.' };
}

/** Why no aircraft are listed. */
export function noPlanes(s: UIState): string {
  if (!s.sim) return 'They show here once your sim is running.';
  return s.camera === 'held' ? 'None near the camera.' : 'They show here once Spyglass has the camera.';
}

/** A view's name as Spyglass takes it, from what was typed; empty if nothing in it can be used. */
export const viewName = (typed: string) =>
  typed.trim().toLowerCase().replace(/[^a-z0-9_-]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 32);

/** Spyglass's answer to a request, for beside what it was about: its first line, without a saved view's numbers. */
export function note(lines: string[]): string {
  const first = (lines[0] ?? '').replace(/^(saved [^:]*):.*$/, '$1');
  return first && sentence(first) + (/[.!?]$/.test(first) ? '' : '.');
}

/** Whether a line in the log tells of something that went wrong. */
export const isAlert = (line: string) =>
  /^\[[A-Z-]+\]|^camera lost|no longer|^no (aircraft|view|airport)\b|can't|couldn't|stopped answering|didn't answer/.test(line);
