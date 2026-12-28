// The saved views, as the menu names them.
import type { BrowserView } from '../../protocol/generated/browser/messages';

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
