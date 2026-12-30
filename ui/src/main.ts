// Joins the page to whichever web view shows it: WebView2 on Windows, WKWebView on the Mac.
import { linkVersion, type UILog, type UIRequest, type UIState } from '../../protocol/generated/ui/messages';
import { openPage } from './page';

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
let id = 0;
const page = openPage(document, {
  ask(command) {
    const request: UIRequest = { v: linkVersion, type: 'uiRequest', id: ++id, command, press: null };
    host?.postMessage(JSON.stringify(request));
    return id;
  },
  // Both words are the window's own (spyglass/window).
  resize: host && ((small) => host.postMessage(small ? 'small' : 'large')),
});
window.spyglassNews = (message) => page.received(message);
webview2?.addEventListener('message', (event) => page.received(event.data));
host?.postMessage('ready');
