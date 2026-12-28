// What the extension's own parts say to each other.
import type { BrowserStatus } from '../../protocol/generated/browser/messages';
import type { Choice } from './connection';
import type { Marks } from './marks';
import type { Reading } from './reading';

/** A reader to the worker: what its page now says, or that it no longer reads one. */
export type FromReader =
  | { kind: 'reading'; siteId: string; siteName: string; reading: Reading }
  | { kind: 'left' };

/** The worker to a reader: say again what the page says. Answered with `FromReader`. */
export interface AskReader {
  kind: 'ask';
}

/** The worker to the overlay on a website's map: the cameras to draw, or none. */
export interface ToOverlay {
  kind: 'marks';
  marks: Marks | null;
}

/** An overlay that just started, to the worker. Answered with the marks to draw, or null. */
export interface AskMarks {
  kind: 'marks?';
}

/** The settings page to the worker. Answered with what each open page says, by site id. */
export interface AskReadings {
  kind: 'readings';
}

export type Readings = Record<string, Reading>;

/** The name of the port the open menu holds to the worker. */
export const MENU = 'menu';

/** The menu to the worker: switch tracking on or off, or have Spyglass do something. */
export type FromMenu = { kind: 'follow'; on: boolean } | { kind: 'choose'; choice: Choice };

/** The worker to the menu, on each change. */
export interface MenuState {
  following: boolean;
  /** What is happening, in a few words, and whether an aircraft is tracked. */
  line: string;
  tracking: boolean;
  /** Null while Spyglass isn't answering. */
  status: BrowserStatus | null;
}
