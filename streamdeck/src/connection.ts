// The WebSocket to Spyglass (ADR 0022 rule 2), driven by `beat` once a second.
import { Convert, linkVersion, type DeckRequest, type DeckStatus } from '../../protocol/generated/streamdeck/messages';

/** Spyglass's ports: a Stream Deck and a Stream Dock can be used at once. */
export const DECK_PORT = 52704;
export const DOCK_PORT = 52705;
export const ORIGIN = 'streamdeck://app.simspyglass.spyglass';
const RETRY_MS = 2000;
const SILENCE_MS = 3000;

/** What a press asks of Spyglass. */
export type Ask = Partial<Pick<DeckRequest, 'command' | 'press'>>;

/** What this uses of a WebSocket, so tests can stand in for one. */
export interface Socket {
  readonly readyState: number;
  send(text: string): void;
  close(): void;
  on(event: 'open' | 'close', listener: () => void): unknown;
  on(event: 'message', listener: (data: { toString(): string }) => void): unknown;
  on(event: 'error', listener: (error: Error) => void): unknown;
}

const OPEN = 1;

export class Connection {
  private socket: Socket | null = null;
  private triedAt = -Infinity;
  private heardAt = 0;
  private seq = 0;
  private last: DeckStatus | null = null;

  /** `nearby` says whether to ask for the aircraft near the camera; `changed` is called when `status` may have. */
  constructor(
    private readonly port: number,
    private readonly open: (address: string, origin: string) => Socket,
    private readonly nearby: () => boolean,
    private readonly changed: () => void,
    private readonly log: (problem: string) => void = () => {},
    private readonly now: () => number = () => performance.now(),
  ) {}

  /** Spyglass's last status, or null while it isn't answering. */
  get status(): DeckStatus | null {
    return this.last;
  }

  /** Connects if there is no connection, and otherwise tells Spyglass that the plugin is there. */
  beat(): void {
    const now = this.now();
    if (this.socket?.readyState === OPEN && now - this.heardAt > SILENCE_MS) this.drop(this.socket);
    if (this.socket) this.ask({});
    else if (now - this.triedAt >= RETRY_MS) this.connect(now);
  }

  /** Sends what was pressed, once. False if Spyglass isn't there. */
  ask(what: Ask): boolean {
    if (this.socket?.readyState !== OPEN) return false;
    const message: DeckRequest = {
      v: linkVersion,
      type: 'deckRequest',
      seq: this.seq++,
      nearby: this.nearby(),
      command: null,
      press: null,
      ...what,
    };
    this.socket.send(JSON.stringify(message));
    return true;
  }

  private connect(now: number): void {
    this.triedAt = now;
    const socket = this.open(`ws://127.0.0.1:${this.port}/`, ORIGIN);
    this.socket = socket;
    socket.on('open', () => {
      this.heardAt = this.now();
      this.ask({});
    });
    socket.on('message', (data) => this.received(socket, data.toString()));
    socket.on('close', () => this.drop(socket));
    // A close follows. Spyglass not running is no problem to report.
    socket.on('error', (error) => {
      if (!error.message.includes('ECONNREFUSED')) this.log(`[DECK-SOCKET] ${error.message}`);
    });
  }

  private received(socket: Socket, message: string): void {
    if (socket !== this.socket) return;
    this.heardAt = this.now();
    try {
      this.last = Convert.toDeckStatus(message);
    } catch (error) {
      this.last = null;
      this.log(`[DECK-STATUS] can't read Spyglass's status, so it may be another version: ${String(error)}`);
    }
    this.changed();
  }

  private drop(socket: Socket): void {
    if (socket !== this.socket) return;
    this.socket = null;
    this.last = null;
    socket.close();
    this.changed();
  }
}
