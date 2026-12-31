// The page itself: shows what Spyglass sends, and asks for what the user picks. It keeps no copy of a setting:
// each shows what Spyglass last said (ADR 0021 rule 4).
import type { UILog, UILogLine, UIState, UIView } from '../../protocol/generated/ui/messages';
import { current, settings, type Setting } from './settings';
import { distance, headline, height, isAlert, links, note, noPlanes, viewName } from './words';

export interface Host {
  /** Asks Spyglass for a command, and gives the request's id. */
  ask(command: string): number;
  /** Makes the window small, or as large as it was. Left out where the page can't have that. */
  resize?(small: boolean): void;
}

const kMostLines = 500;
const kOther = 'other';

export function openPage(doc: Document, host: Host) {
  const at = <T extends HTMLElement = HTMLElement>(id: string) => doc.getElementById(id) as T;
  const make = <K extends keyof HTMLElementTagNameMap>(tag: K, props: object = {}, ...inside: (Node | string)[]) => {
    const made = Object.assign(doc.createElement(tag), props);
    made.append(...inside);
    return made;
  };
  const button = (text: string, className: string, click: () => void) => {
    const made = make('button', { type: 'button', className }, text);
    made.addEventListener('click', click);
    return made;
  };
  const say = (element: HTMLElement, text: string) => {
    if (element.textContent !== text) element.textContent = text;
  };

  let state: UIState | undefined;
  // The request whose answer goes beside what it is about.
  let asked: { id: number; where: 'views' | 'planes' | 'settings'; undoable: boolean } | undefined;
  let refused = ''; // why a setting wasn't taken
  let airport: string | undefined; // as picked, or the one the camera is at

  function ask(command: string, where: 'views' | 'planes' | 'settings' = 'planes') {
    for (const id of ['views-note', 'planes-note']) say(at(id), '');
    refused = '';
    at('undo').hidden = true;
    asked = { id: host.ask(command), where, undoable: command.startsWith('position delete') };
  }

  // Shows `items` as the children of `list`, keeping those there were, so that a click or the focus isn't lost.
  function fill<T>(list: HTMLElement, items: T[], keyOf: (item: T) => string, create: (key: string) => HTMLElement, update: (row: HTMLElement, item: T) => void) {
    const old = new Map([...list.children].map((row) => [(row as HTMLElement).dataset.key!, row as HTMLElement]));
    const wanted = new Set(items.map(keyOf));
    for (const [key, row] of old) if (!wanted.has(key)) row.remove();
    // The order rests while the mouse or the keyboard is there, or the row about to be clicked could move.
    const inUse = list.matches(':hover, :focus-within');
    items.forEach((item, i) => {
      const key = keyOf(item);
      let row = old.get(key);
      if (!row) {
        row = create(key);
        row.dataset.key = key;
        list.append(row);
      }
      if (!inUse && list.children[i] !== row) list.insertBefore(row, list.children[i] ?? null);
      update(row, item);
    });
  }

  // --- The camera
  at('hold').addEventListener('click', () => ask(state?.camera === 'free' ? 'acquire' : 'release'));
  at('centre').addEventListener('click', () => ask('reset'));
  at('stop').addEventListener('click', () => ask('none'));

  function showCamera(s: UIState) {
    say(at('links'), links(s));
    const { title, detail, brief } = headline(s);
    say(at('title'), title);
    say(at('detail'), detail);
    say(at('brief'), brief ?? detail);
    const following = s.camera === 'held' && s.following !== null;
    at('centre').hidden = !following || !s.moved;
    at('stop').hidden = !following;
    const hold = at<HTMLButtonElement>('hold');
    hold.disabled = !s.sim;
    say(hold, s.camera !== 'free' ? 'Release camera' : s.lost ? 'Take it back' : 'Take camera');
  }

  // --- Saved views
  const airports = at<HTMLSelectElement>('airport');
  const icao = at<HTMLInputElement>('icao');
  airports.addEventListener('change', () => {
    airport = airports.value;
    if (state) showViews(state);
    if (airport === kOther) icao.focus();
  });
  at('undo').addEventListener('click', () => ask('position undo', 'views'));
  at('save').addEventListener('submit', (event) => {
    event.preventDefault();
    const typed = at<HTMLInputElement>('view-name');
    const name = viewName(typed.value);
    const where = icao.hidden ? airports.value : icao.value.trim().toUpperCase();
    if (!/^[A-Z]{4}$/.test(where)) return say(at('views-note'), 'Type the airport’s four letters first, such as EGLL.');
    if (!name) return say(at('views-note'), 'Type a name for the view first.');
    ask(`position save ${where} ${name}`, 'views');
    typed.value = '';
    icao.value = '';
    airport = where;
  });

  function createView(key: string) {
    return make('div', { className: 'view' },
      make('span', { className: 'ring' }),
      Object.assign(button(key.split(' ')[1]!, 'go', () => ask(`position load ${key}`, 'views')), { title: 'Move the camera here' }),
      Object.assign(button('Delete', 'extra', () => ask(`position delete ${key}`, 'views')), { ariaLabel: `Delete ${key}` }),
      make('span', { className: 'default' }, 'default'),
      Object.assign(button('Make default', 'extra star', () => ask(`position default ${key}`, 'views')), { ariaLabel: `Make ${key} the default` }));
  }

  let lastAirport: string | null = null;
  function showViews(s: UIState) {
    // The camera went to another airport, so its views are the ones wanted.
    if (s.airport !== lastAirport) {
      lastAirport = s.airport;
      if (s.airport) airport = undefined;
    }
    const known = [...new Set([...(s.airport ? [s.airport] : []), ...s.views.map((v) => v.icao)])].sort();
    // One just saved to, before Spyglass has said so.
    const shown = airport === kOther || !known.length ? kOther : airport && known.includes(airport) ? airport : (s.airport ?? known[0]!);
    const options = [...known, kOther];
    if ([...airports.options].map((o) => o.value).join() !== options.join())
      airports.replaceChildren(...options.map((o) => make('option', { value: o }, o === kOther ? 'other…' : o)));
    if (airports.value !== shown) airports.value = shown;
    icao.hidden = shown !== kOther;
    airports.hidden = !known.length;
    say(at('views-title'), known.length ? 'Views at' : 'Saved views');

    fill<UIView>(at('views'), s.views.filter((v) => v.icao === shown), (v) => `${v.icao} ${v.name}`, createView, (row, v) => {
      row.toggleAttribute('aria-current', s.at?.icao === v.icao && s.at.name === v.name);
      row.querySelector<HTMLElement>('.default')!.hidden = !v.isDefault;
      row.querySelector<HTMLElement>('.star')!.hidden = v.isDefault;
    });
    at<HTMLButtonElement>('save-view').disabled = !s.sim;
  }

  // --- Aircraft nearby
  at('find').addEventListener('submit', (event) => {
    event.preventDefault();
    const typed = at<HTMLInputElement>('callsign');
    const callsign = typed.value.trim().toUpperCase();
    if (!callsign) return;
    ask(`track ${callsign}`);
    typed.value = '';
  });

  function createPlane(callsign: string) {
    const row = make('tr', {},
      make('td', {}, make('span', { className: 'ring' })),
      make('td', {}, make('button', { type: 'button' }, callsign)),
      ...['', 'wide', 'wide', 'number', 'number'].map((className) => make('td', { className })));
    row.addEventListener('click', () => ask(row.hasAttribute('aria-current') ? 'none' : `track ${callsign}`));
    return row;
  }

  function showPlanes(s: UIState) {
    at('planes').hidden = !s.nearby.length;
    at('no-planes').hidden = s.nearby.length > 0;
    say(at('no-planes'), noPlanes(s));
    const [body] = at<HTMLTableElement>('planes').tBodies;
    fill(body!, s.nearby, (p) => p.callsign, createPlane, (row, p) => {
      const followed = p.callsign === s.following?.callsign;
      row.toggleAttribute('aria-current', followed);
      row.querySelector('button')!.title = `${followed ? 'Stop following' : 'Follow'} ${p.callsign}`;
      [p.aircraftType, p.origin, p.destination, height(p.altitudeFt, p.phase), distance(p.distanceNm)]
        .forEach((text, i) => say(row.children[i + 2] as HTMLElement, text ?? ''));
    });
  }

  // --- Settings
  const closeMenus = () => {
    for (const open of doc.querySelectorAll('.setting.opened')) {
      open.classList.remove('opened');
      open.querySelector('.open')!.setAttribute('aria-expanded', 'false');
    }
  };
  const updates = settings.map((setting) => showSetting(setting));

  function showSetting(setting: Setting) {
    const value = make('b');
    const open = button('', 'open', () => {
      const wasOpen = group.classList.contains('opened');
      closeMenus();
      group.classList.toggle('opened', !wasOpen);
      open.setAttribute('aria-expanded', String(!wasOpen));
    });
    open.setAttribute('aria-expanded', 'false');
    open.append(make('span', { className: 'name' }, setting.name), value);
    const choices = make('div', { className: 'choices' });
    const group = make('div', { className: 'setting' }, make('span', { className: 'name' }, setting.name), open, choices);
    group.setAttribute('role', 'group');
    group.setAttribute('aria-label', setting.name);

    const buttons = setting.choices.map((choice) => {
      const pick = button('', 'choice', () => {
        ask(choice.command, 'settings');
        closeMenus();
      });
      pick.title = choice.tip;
      pick.append(make('span', { className: 'ring' }), make('span', {}, choice.label, make('small', {}, choice.tip)));
      choices.append(pick);
      return { choice, pick };
    });

    const { amount } = setting;
    const input = amount && make('input', { type: 'number', min: String(amount.from), max: String(amount.to), step: String(amount.step), title: amount.tip ?? '', ariaLabel: `${amount.label}, ${amount.unit}` });
    const label = input && make('label', { className: 'amount' }, make('span', { className: 'about' }, amount.label), make('span', {}, input, ` ${amount.unit}`), ...(amount.tip ? [make('small', { className: 'about' }, amount.tip)] : []));
    if (label) choices.append(label);
    input?.addEventListener('change', () => {
      const typed = Math.round(Number(input.value));
      if (input.value && Number.isFinite(typed)) ask(amount!.command(Math.min(amount!.to, Math.max(amount!.from, typed))), 'settings');
      else if (state) input.value = String(amount!.value(state));
    });
    at('settings').append(group);

    let shown: number | undefined;
    return (s: UIState) => {
      say(value, current(setting, s));
      for (const { choice, pick } of buttons) pick.setAttribute('aria-pressed', String(choice.on(s)));
      if (!input || !label) return;
      label.hidden = !(amount!.shown?.(s) ?? true);
      // Not over what is being typed, unless it has changed.
      const now = amount!.value(s);
      if (now !== shown || doc.activeElement !== input) input.value = String(now);
      shown = now;
    };
  }
  doc.addEventListener('click', (event) => {
    if (!(event.target as Element).closest('.setting.opened')) closeMenus();
  });
  doc.addEventListener('keydown', (event) => {
    if (event.key !== 'Escape') return;
    const open = doc.querySelector<HTMLElement>('.setting.opened .open');
    closeMenus();
    open?.focus();
  });

  // --- The log
  const lines = at('lines');
  const timeOf = (line: UILogLine) => new Date(line.at).toLocaleTimeString('en-GB');
  at('log-toggle').addEventListener('click', () => {
    const open = !at('log').toggleAttribute('hidden');
    at('log-toggle').setAttribute('aria-expanded', String(open));
    say(at('log-toggle'), open ? 'Hide log' : 'Show log');
    say(at('copy'), 'Copy');
  });
  // A page without an address has no `navigator.clipboard`.
  at('copy').addEventListener('click', () => {
    const text = [...lines.children].reverse().map((line) => [...line.children].map((part) => part.textContent).join('  ')).join('\n');
    const held = make('textarea', { value: text, readOnly: true });
    held.style.cssText = 'position: fixed; opacity: 0';
    doc.body.append(held);
    held.select();
    const copied = doc.execCommand('copy');
    held.remove();
    at('copy').focus();
    say(at('copy'), copied ? 'Copied' : 'Can’t copy');
  });

  function showLog(log: UILog) {
    if (log.fresh) lines.replaceChildren();
    for (const line of log.lines)
      lines.prepend(make('div', { className: isAlert(line.text) ? 'alert' : '' }, make('time', {}, timeOf(line)), make('span', {}, line.text)));
    while (lines.children.length > kMostLines) lines.lastElementChild!.remove();
    if (log.lines.length) say(at('copy'), 'Copy');
  }

  // --- The window
  const size = at('size');
  if (host.resize) {
    const small = doc.defaultView!.matchMedia('(max-height: 259px)');
    const showSize = () => say(size, small.matches ? 'Show everything' : 'Show less');
    size.hidden = false;
    size.addEventListener('click', () => host.resize!(!small.matches));
    small.addEventListener('change', showSize);
    showSize();
  }
  // Or the web view would open a file dropped on it.
  for (const type of ['dragover', 'drop']) doc.addEventListener(type, (event) => event.preventDefault());

  function showAnswer(s: UIState) {
    if (!asked || s.answer?.id !== asked.id) return;
    const { where, undoable } = asked;
    asked = undefined;
    const text = note(s.answer.lines);
    if (where === 'settings') {
      // Otherwise the setting itself shows it.
      if (/^usage|must be/i.test(text)) refused = text;
      return;
    }
    say(at(`${where}-note`), text);
    if (undoable && text.startsWith('Removed')) at('undo').hidden = false;
  }

  function showState(s: UIState) {
    state = s;
    doc.documentElement.classList.toggle('night', s.night);
    showCamera(s);
    showViews(s);
    showPlanes(s);
    for (const update of updates) update(s);
    showAnswer(s);
    const why = at('settings-note');
    say(why, refused || (s.labelNote ? note([`labels: ${s.labelNote}`]) : ''));
    why.hidden = !why.textContent;
  }

  return {
    /** Shows a message from Spyglass. */
    received(message: UIState | UILog) {
      if (message.type === 'uiState') showState(message);
      if (message.type === 'uiLog') showLog(message);
    },
  };
}
