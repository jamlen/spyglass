// The one WebSocket to Spyglass (ADR 0014 rules 1, 3 and 7), driven by `beat` once a second.
import {
  Convert,
  linkVersion,
  type BrowserRequest,
  type BrowserSelection,
  type BrowserStatus,
} from '../../protocol/generated/browser/messages';

export const ADDRESS = 'ws://127.0.0.1:52701/';
const RETRY_MS = 2000;
const SILENCE_MS = 3000;

const LOOKING = 'Looking for Spyglass';
const NOT_RUNNING = "Spyglass isn't running";
const OTHER_VERSION = 'Spyglass and this extension are different versions';

/** What the user chose in the menu; what is left out isn't changed. */
export type Choice = Partial<Pick<BrowserRequest, 'hold' | 'load' | 'save' | 'autoZoom' | 'label'>>;

export type Selected = Pick<BrowserSelection, 'site' | 'reader' | 'callsign'>;

/** What this uses of a WebSocket, so tests can stand in for one. */
export type Socket = Pick<WebSocket, 'send' | 'close' | 'readyState' | 'onopen' | 'onmessage' | 'onclose'>;

export class Connection {
  private socket: Socket | null = null;
  private triedAt = -Infinity;
  private heardAt = 0;
  private seq = 0;
  private last: BrowserStatus | null = null;
  private why = LOOKING;

  /** `selected` gives what to send; `changed` is called when `status` may have changed. */
  constructor(
    private readonly selected: () => Selected,
    private readonly changed: () => void,
    private readonly open: (address: string) => Socket = (address) => new WebSocket(address),
    private readonly now: () => number = () => performance.now(),
  ) {}

  /** Spyglass's last answer, or null while it isn't answering. */
  get status(): BrowserStatus | null {
    return this.last;
  }

  /** Why there is no `status`, to show the user. */
  get problem(): string {
    return this.why;
  }

  /** Connects if there is no connection, and otherwise resends the selection as the heartbeat. */
  beat(): void {
    const now = this.now();
    if (this.socket?.readyState === WebSocket.OPEN && now - this.heardAt > SILENCE_MS) this.drop();
    if (this.socket) this.send();
    else if (now - this.triedAt >= RETRY_MS) this.connect(now);
  }

  /** Sends the selection now, if connected. */
  send(): void {
    if (this.socket?.readyState !== WebSocket.OPEN) return;
    const message: BrowserSelection = { v: linkVersion, type: 'browserSelection', seq: this.seq++, ...this.selected() };
    this.socket.send(JSON.stringify(message));
  }

  /** Sends what the user chose in the menu, once: Spyglass's next status shows what came of it. */
  request(choice: Choice): void {
    if (this.socket?.readyState !== WebSocket.OPEN) return;
    const none = { hold: null, load: null, save: null, autoZoom: null, label: null };
    const message: BrowserRequest = { v: linkVersion, type: 'browserRequest', seq: this.seq++, ...none, ...choice };
    this.socket.send(JSON.stringify(message));
  }

  /** Closes the connection, which tells Spyglass that the browser's selection is gone. */
  drop(): void {
    const socket = this.socket;
    this.socket = null;
    this.triedAt = -Infinity;
    socket?.close();
    this.take(null, LOOKING);
  }

  private connect(now: number): void {
    this.triedAt = now;
    const socket = this.open(ADDRESS);
    this.socket = socket;
    const current = (): boolean => this.socket === socket;
    socket.onopen = () => {
      if (!current()) return;
      this.heardAt = this.now();
      this.send();
    };
    socket.onmessage = (event: MessageEvent) => {
      if (!current()) return;
      this.heardAt = this.now();
      const status = parseStatus(event.data);
      if (status) this.take(status);
      else this.take(null, OTHER_VERSION);
    };
    socket.onclose = () => {
      if (!current()) return;
      this.socket = null;
      this.take(null, NOT_RUNNING);
    };
  }

  private take(status: BrowserStatus | null, why = ''): void {
    this.last = status;
    this.why = why;
    this.changed();
  }
}

// Nothing if it isn't one this version can read.
function parseStatus(data: unknown): BrowserStatus | null {
  try {
    const status = Convert.toBrowserStatus(String(data));
    if (status.v === linkVersion) return status;
    console.error(`[EXT-VERSION] Spyglass speaks version ${status.v}, not ${linkVersion}`);
  } catch (error) {
    console.error('[EXT-STATUS] dropped a message from Spyglass:', error);
  }
  return null;
}
