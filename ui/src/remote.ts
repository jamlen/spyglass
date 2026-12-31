// Joins the page to Spyglass from a phone's or tablet's browser, over the home network (ADR 0024).
import { linkVersion, type PhoneHello, type PhoneWelcome, type UILog, type UIRequest, type UIState, type UITheme } from '../../protocol/generated/ui/messages';
import { tools } from './dom';
import { openPage } from './page';
import { openTabs } from './tabs';

const kNarrow = '(max-width: 699px), (max-height: 499px)';
/** Spyglass says something at least every five seconds. */
const kSilentMs = 12_000;
/** On waking there is no need to wait that long: it is likely gone. */
const kAsleepMs = 6_000;
const kAgainMs = 1_500;

export function openRemote(win: Window & typeof globalThis) {
  const doc = win.document;
  const { at, say } = tools(doc);
  // Some browsers have no storage in a private tab: the device is then paired for as long as the tab is open.
  const kept = new Map<string, string>();
  const load = (name: string) => {
    try { return win.localStorage.getItem(`spyglass-${name}`) ?? kept.get(name); } catch { return kept.get(name); }
  };
  const save = (name: string, value: string) => {
    kept.set(name, value);
    try {
      if (value) win.localStorage.setItem(`spyglass-${name}`, value);
      else win.localStorage.removeItem(`spyglass-${name}`);
    } catch { /* only for this tab, then */ }
  };

  // --- The page. Its colours and whether it has the map are this device's own.
  const narrow = win.matchMedia(kNarrow);
  let news: UIState | undefined;
  let id = Math.floor(Math.random() * 2 ** 30);
  const send = (what: Partial<UIRequest>) => {
    const request: UIRequest = { v: linkVersion, type: 'uiRequest', id: ++id, command: null, press: null, map: null, theme: null, ...what };
    if (joined) socket?.send(JSON.stringify(request));
    return id;
  };
  const show = () => {
    if (!news) return;
    const theme = (load('theme') as UITheme | undefined) || 'system';
    page.received({ ...news, theme, map: { ...news.map, shown: narrow.matches || load('map') !== 'hidden' } });
  };
  openTabs(doc, narrow);
  const page = openPage(doc, {
    ask: (command) => send({ command }),
    setMap: (map) => {
      if (!narrow.matches) save('map', map.shown ? 'shown' : 'hidden');
      if (news) send({ map: { ...map, shown: news.map.shown } });
      show();
    },
    setTheme: (theme) => { save('theme', theme); show(); },
    systemDark: win.matchMedia('(prefers-color-scheme: dark)'),
    colourFrame: (_, dark) => { doc.querySelector<HTMLMetaElement>('meta[name="theme-color"]')!.content = dark ? '#0b172b' : '#ffffff'; },
  });
  narrow.addEventListener('change', show);

  // --- The connection
  const form = at('connect');
  const input = at<HTMLInputElement>('code');
  let socket: WebSocket | undefined;
  let joined = false; // this device is paired, and gets news
  let heardAt = 0;
  let run: string | undefined;
  let again: number | undefined;
  // From the picture that the phone's camera read.
  let scanned = /^#(\d{6})$/.exec(win.location.hash)?.[1];
  if (scanned) win.history.replaceState(null, '', win.location.pathname);

  const askForCode = (why: string) => {
    form.hidden = false;
    at('gone').hidden = true;
    say(at('connect-note'), why);
  };

  function connect(code: string | null = null) {
    win.clearTimeout(again);
    const key = code ? null : load('key') || null;
    if (!code && !key) return askForCode('');
    const mine = new win.WebSocket(`ws://${win.location.host}/ws`);
    const before = socket;
    socket = mine;
    before?.close();
    joined = false;
    let answered = false;
    heardAt = Date.now();
    const hello: PhoneHello = { v: linkVersion, type: 'phoneHello', code, key };
    mine.addEventListener('open', () => mine.send(JSON.stringify(hello)));
    mine.addEventListener('message', (event) => {
      if (socket !== mine) return;
      heardAt = Date.now();
      const message = JSON.parse(event.data as string) as PhoneWelcome | UIState | UILog;
      if (message.type !== 'phoneWelcome') {
        if (message.type === 'uiState') { news = message; show(); } else page.received(message);
        return;
      }
      answered = true;
      if (message.refused) {
        if (key) save('key', '');
        const next = scanned;
        scanned = undefined;
        if (key && next) connect(next);
        else askForCode(message.refused);
        return;
      }
      if (message.key) save('key', message.key);
      // Spyglass was started again, and may be a newer one with a newer page.
      if (run && run !== message.run) return win.location.reload();
      run = message.run;
      joined = true;
      scanned = undefined;
      form.hidden = true;
      at('gone').hidden = true;
      input.value = '';
    });
    mine.addEventListener('close', () => {
      if (socket !== mine) return;
      socket = undefined;
      joined = false;
      if (answered && !form.hidden) return;
      // Once paired, it comes back with its key.
      if (code && !answered) return askForCode('Can’t reach Spyglass on your PC. Check that it is running and both are on the same network, then try again.');
      at('gone').hidden = false;
      again = win.setTimeout(connect, kAgainMs);
    });
  }

  const check = (longestMs: number) => {
    const quiet = socket;
    if (!quiet || Date.now() - heardAt < longestMs) return;
    // One that is gone may take a minute to say that it has closed.
    quiet.dispatchEvent(new win.Event('close'));
    quiet.close();
  };
  win.setInterval(() => check(kSilentMs), 2_000);
  // Asleep, the browser stops all of this.
  doc.addEventListener('visibilitychange', () => {
    if (doc.hidden) return;
    check(kAsleepMs);
    if (!socket && form.hidden) connect();
  });
  form.addEventListener('submit', (event) => {
    event.preventDefault();
    const code = input.value.replace(/\D/g, '');
    if (code.length !== 6) return say(at('connect-note'), 'Type the six digits that Spyglass shows on your PC.');
    say(at('connect-note'), 'Connecting…');
    connect(code);
  });
  if (load('key')) connect();
  else if (scanned) connect(scanned);
  else askForCode('');
}
