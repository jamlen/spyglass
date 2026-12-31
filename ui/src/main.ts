// Joins the page to what shows it: WebView2 on Windows, WKWebView on the Mac, or a phone's or tablet's browser.
import { linkVersion, type UILog, type UIRequest, type UIState } from '../../protocol/generated/ui/messages';
import { openPage } from './page';
import { openRemote } from './remote';

interface WebView2 {
  postMessage(message: string): void;
  addEventListener(type: 'message', listener: (event: { data: UIState | UILog }) => void): void;
}
declare global {
  interface Window {
    chrome?: { webview?: WebView2 };
    webkit?: { messageHandlers: { spyglass: { postMessage(message: string): void } } };
    /** Called by the Mac's window with each message from Spyglass. */
    spyglassNews(message: UIState | UILog): void;
  }
}

const webview2 = window.chrome?.webview;
const host = webview2 ?? window.webkit?.messageHandlers.spyglass;
function openWindow(host: { postMessage(message: string): void }) {
  let id = 0;
  const send = (what: Partial<UIRequest>) => {
    const request: UIRequest = { v: linkVersion, type: 'uiRequest', id: ++id, command: null, press: null, map: null, theme: null, ...what };
    host.postMessage(JSON.stringify(request));
    return id;
  };
  const page = openPage(document, {
    ask: (command) => send({ command }),
    setMap: (map) => send({ map }),
    setTheme: (theme) => send({ theme }),
    systemDark: window.matchMedia('(prefers-color-scheme: dark)'),
    // These words are the window's own (spyglass/window).
    colourFrame: (theme, dark) => host.postMessage(`colours ${theme} ${dark ? 'dark' : 'light'}`),
    resize: (small) => host.postMessage(small ? 'small' : 'large'),
  });
  window.spyglassNews = (message) => page.received(message);
  webview2?.addEventListener('message', (event) => page.received(event.data));
  host.postMessage('ready');
}

if (host) openWindow(host);
else openRemote(window);
