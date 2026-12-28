// The toolbar badge (ADR 0014 rule 6): inactive, active but not tracking, or tracking.
import type { BrowserStatus } from '../../protocol/generated/browser/messages';
import type { Reading } from './reading';

export interface Badge {
  text: string;
  colour: string;
  title: string;
  /** What is happening, for the menu. */
  line: string;
}

/**
 * The first reason that applies is the one shown. `status` is null while Spyglass isn't answering, for the
 * reason `problem` gives.
 */
export function badge(
  following: boolean,
  site: string | null,
  reading: Reading,
  status: Pick<BrowserStatus, 'tracking' | 'reason'> | null,
  problem: string,
): Badge {
  if (!following)
    return { text: '', colour: '#6b7280', title: 'Spyglass: not tracking', line: status ? 'Tracking is off' : problem };
  const waiting = (why: string): Badge => ({
    text: 'on',
    colour: '#b45309',
    title: `Spyglass: on, not tracking. ${why}`,
    line: why,
  });
  if (!status) return waiting(problem);
  if (reading.state === 'broken') return waiting(`Can't read the aircraft on ${site}: check it in the settings`);
  if (reading.callsign === null) return waiting('No aircraft is selected');
  if (status.tracking !== reading.callsign) return waiting(status.reason ?? `Asking for ${reading.callsign}`);
  const line = `Following ${status.tracking}`;
  return { text: 'TRK', colour: '#15803d', title: `Spyglass: tracking ${status.tracking}`, line };
}
