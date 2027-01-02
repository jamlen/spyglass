// The page itself: shows what Spyglass sends, and asks for what the user picks. It keeps no copy of a setting:
// each shows what Spyglass last said (ADR 0021 rule 4).
import type { UIAircraft, UILog, UILogLine, UIMap, UIState, UIView } from '../../protocol/generated/ui/messages';
import { tools } from './dom';
import { openMap } from './map';
import { openPhones } from './phones';
import { current, settings, type Setting } from './settings';
import { openTheme, type ThemeHost } from './theme';
import { distance, headline, isAlert, links, note, noPlanes, phases, viewName } from './words';

export interface Host extends ThemeHost {
  /** Asks Spyglass for a command, and gives the request's id. */
  ask(command: string): number;
  /** Asks Spyglass for the map to be like this. */
  setMap(map: UIMap): void;
  /** Makes the window small, or as large as it was. Left out where the page can't have that. */
  resize?(small: boolean): void;
}

const kMostLines = 500;
const kOther = 'other';
/** What an answer is about. What is asked under Phone shows there by itself. */
type Where = 'views' | 'planes' | 'settings' | 'phones';

export function openPage(doc: Document, host: Host) {
  const { at, make, button, say, fill } = tools(doc);

  let state: UIState | undefined;
  // The request whose answer goes beside what it is about.
  let asked: { id: number; where: Where; undoable: boolean } | undefined;
  let refused = ''; // why a setting wasn't taken
  let airport: string | undefined; // as picked, or the one the camera is at

  function ask(command: string, where: Where = 'planes') {
    for (const id of ['views-note', 'planes-note']) say(at(id), '');
    refused = '';
    at('undo').hidden = true;
    asked = { id: host.ask(command), where, undoable: command.startsWith('position delete') };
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
    const [first, rest] = s.camera !== 'free' ? ['Release', ' camera'] : [s.lost ? 'Take it back' : 'Take camera', ''];
    if (hold.textContent !== first + rest) hold.replaceChildren(first, make('span', { className: 'rest' }, rest));
    at('title').parentElement!.classList.toggle('following', following);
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
      Object.assign(button('Rename', 'extra rename', () => openRename(key)), { ariaLabel: `Rename ${key}` }),
      Object.assign(button('Make default', 'extra star', () => ask(`position default ${key}`, 'views')), { ariaLabel: `Make ${key} the default` }));
  }

  const rowOf = (key: string) => [...at('views').children].find((row) => (row as HTMLElement).dataset.key === key);

  // In the row's place, until Spyglass has renamed it, so that a name it refuses can be changed.
  function openRename(key: string) {
    const row = rowOf(key)!;
    const [where, old] = key.split(' ') as [string, string];
    const input = make('input', { value: old, maxLength: 32, autocomplete: 'off', spellcheck: false, ariaLabel: `New name for ${key}` });
    const close = () => {
      form.remove();
      row.classList.remove('renaming');
      row.querySelector<HTMLElement>('.rename')!.focus();
    };
    const form = make('form', {}, input, make('button', { type: 'submit', className: 'word' }, 'Rename'), button('Cancel', 'word', close));
    form.addEventListener('submit', (event) => {
      event.preventDefault();
      const name = viewName(input.value);
      if (!name) return say(at('views-note'), 'Type a name for the view first.');
      if (name === old) return close();
      renamed = { from: key, to: `${where} ${name}` };
      ask(`position rename ${key} ${name}`, 'views');
    });
    form.addEventListener('keydown', (event) => { if (event.key === 'Escape') close(); });
    row.classList.add('renaming');
    row.append(form);
    input.focus();
    input.select();
  }

  // Puts the view's new row where its old one was, as the order rests while the mouse is there.
  let renamed: { from: string; to: string } | undefined;
  function swapRenamed(s: UIState) {
    if (!renamed || !s.views.some((v) => `${v.icao} ${v.name}` === renamed!.to)) return;
    const { from, to } = renamed;
    if (s.views.some((v) => `${v.icao} ${v.name}` === from)) return;
    renamed = undefined;
    const old = rowOf(from);
    // Shown already: the name was another view's, and it was refused.
    if (!old || rowOf(to)) return;
    const focused = old.contains(doc.activeElement);
    const row = createView(to);
    row.dataset.key = to;
    old.replaceWith(row);
    if (focused) row.querySelector<HTMLElement>('.rename')!.focus();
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

    swapRenamed(s);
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
      ...['', 'wide', 'wide'].map((className) => make('td', { className })),
      make('td', {}, make('span', { className: 'phase' })),
      make('td', { className: 'number' }));
    row.addEventListener('click', () => ask(row.hasAttribute('aria-current') ? 'none' : `track ${callsign}`));
    return row;
  }

  at('stand-row').addEventListener('click', () => {
    const open = !at('stand').toggleAttribute('hidden');
    at('stand-toggle').setAttribute('aria-expanded', String(open));
  });

  function showPlanes(s: UIState) {
    at('planes').hidden = !s.nearby.length;
    at('no-planes').hidden = s.nearby.length > 0;
    say(at('no-planes'), noPlanes(s));
    // Folded away, as at a big airport they are most of the list. The followed one isn't.
    const isFolded = (p: UIAircraft) => p.phase === 'stand' && p.callsign !== s.following?.callsign;
    const folded = s.nearby.filter(isFolded);
    at('stand-row').hidden = !folded.length;
    say(at('stand-count'), `${folded.length} aircraft`);
    const update = (row: HTMLElement, p: UIAircraft) => {
      const followed = p.callsign === s.following?.callsign;
      row.toggleAttribute('aria-current', followed);
      row.querySelector('button')!.title = `${followed ? 'Stop following' : 'Follow'} ${p.callsign}`;
      [p.aircraftType, p.origin, p.destination, undefined, distance(p.distanceNm)]
        .forEach((text, i) => { if (text !== undefined) say(row.children[i + 2]!, text ?? ''); });
      const phase = row.querySelector('.phase')!;
      phase.className = `phase ${p.phase ?? ''}`;
      say(phase, p.phase ? phases[p.phase] : '');
    };
    fill(at('moving'), s.nearby.filter((p) => !isFolded(p)), (p) => p.callsign, createPlane, update);
    fill(at('stand'), folded, (p) => p.callsign, createPlane, update);
  }

  // --- The map
  const showMap = openMap(doc, {
    ask: (command) => ask(command, command.startsWith('position') ? 'views' : 'planes'),
    set: (map) => host.setMap(map),
  });

  // --- Settings
  const closeMenus = () => {
    for (const open of doc.querySelectorAll('.opened')) {
      open.classList.remove('opened');
      open.querySelector('.open')!.setAttribute('aria-expanded', 'false');
    }
  };
  const openMenu = (menu: HTMLElement, open: HTMLElement) => {
    const wasOpen = menu.classList.contains('opened');
    closeMenus();
    menu.classList.toggle('opened', !wasOpen);
    open.setAttribute('aria-expanded', String(!wasOpen));
  };
  const steps = at('map-menu');
  steps.querySelector('.open')!.addEventListener('click', (event) => openMenu(steps, event.currentTarget as HTMLElement));
  const showPhones = openPhones(doc, (command) => ask(command, 'phones'), openMenu);
  const showTheme = openTheme(doc, host, openMenu, closeMenus);
  const updates = settings.map((setting) => showSetting(setting));

  function showSetting(setting: Setting) {
    const value = make('b');
    const open = button('', 'open', () => openMenu(group, open));
    open.setAttribute('aria-expanded', 'false');
    open.append(make('span', { className: 'name' }, setting.name), value);
    const choices = make('div', { className: 'choices' });
    const group = make('div', { className: setting.choices.length ? 'setting' : 'setting lone' }, make('span', { className: 'name' }, setting.name), open, choices);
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
    // For a finger, on a phone.
    const step = (by: 1 | -1) => Object.assign(button(by < 0 ? '−' : '+', 'step', () => {
      const wanted = amount!.value(state!) + by * amount!.step;
      if (wanted >= amount!.from && wanted <= amount!.to) ask(amount!.command(wanted), 'settings');
    }), { ariaLabel: `${amount!.label}: ${by < 0 ? 'less' : 'more'}` });
    const label = input && make('label', { className: 'amount' }, make('span', { className: 'about' }, amount.label), make('span', {}, step(-1), input, ` ${amount.unit}`, step(1)), ...(amount.tip ? [make('small', { className: 'about' }, amount.tip)] : []));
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
    if (!(event.target as Element).closest('.opened')) closeMenus();
  });
  doc.addEventListener('keydown', (event) => {
    if (event.key !== 'Escape') return;
    const open = doc.querySelector<HTMLElement>('.opened .open');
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
    if (where === 'phones') return;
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
    showTheme(s.theme);
    showPhones(s.phone);
    showCamera(s);
    showViews(s);
    showPlanes(s);
    showMap(s);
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
