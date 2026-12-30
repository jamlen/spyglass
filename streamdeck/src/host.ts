// The software that runs the plugin: Elgato's Stream Deck, or Mirabox's Stream Dock and the ones made from it, such as
// SOOMFON's. They speak the same messages over a WebSocket (ADR 0022 rule 3):
// https://docs.elgato.com/streamdeck/sdk/references/websocket/plugin
import WebSocket from 'ws';
import type { Settings } from './actions';

/** What this reads of the software's events. Events about the software or a device have less. */
export interface HostEvent {
  event: string;
  action?: string;
  context?: string;
  device?: string;
  payload?: {
    settings?: Settings;
    /** `Encoder` for a dial. Mirabox's may leave it out. */
    controller?: string;
    coordinates?: { column: number; row: number };
    isInMultiAction?: boolean;
    ticks?: number;
    pressed?: boolean;
  };
}

/** The software starts the plugin with `-port`, `-pluginUUID`, `-registerEvent` and `-info`, each before its value. */
export function launchArguments(args: readonly string[]): { port: string; uuid: string; register: string } {
  const after = (name: string): string => {
    const at = args.indexOf(name);
    const value = at < 0 ? undefined : args[at + 1];
    if (value === undefined) throw new Error(`[DECK-ARGUMENTS] started without ${name}: only the Stream Deck's software can start this`);
    return value;
  };
  return { port: after('-port'), uuid: after('-pluginUUID'), register: after('-registerEvent') };
}

/** An SVG as an image the software takes. Mirabox's asks for it percent-encoded, and Elgato's takes that too. */
export const imageUrl = (svg: string): string => `data:image/svg+xml;charset=utf8,${encodeURIComponent(svg)}`;

export class Host {
  private readonly socket: WebSocket;

  /** Registers, then calls `received` with each event. The plugin ends when the software closes the connection. */
  constructor(args: readonly string[], received: (event: HostEvent) => void) {
    const { port, uuid, register } = launchArguments(args);
    this.socket = new WebSocket(`ws://127.0.0.1:${port}`);
    this.socket.on('open', () => this.send({ event: register, uuid }));
    this.socket.on('message', (data) => received(JSON.parse(data.toString()) as HostEvent));
    this.socket.on('close', () => process.exit(0));
    this.socket.on('error', () => process.exit(1));
  }

  setImage(context: string, svg: string): void {
    this.send({ event: 'setImage', context, payload: { image: imageUrl(svg), target: 0 } });
  }

  /** Draws a dial's part of the touch strip, with static/layouts/dial.json. */
  setDial(context: string, svg: string): void {
    this.send({ event: 'setFeedback', context, payload: { face: imageUrl(svg) } });
  }

  /** Flashes the key to say that nothing was done. */
  alert(context: string): void {
    this.send({ event: 'showAlert', context });
  }

  log(message: string): void {
    this.send({ event: 'logMessage', payload: { message } });
  }

  private send(message: object): void {
    if (this.socket.readyState === WebSocket.OPEN) this.socket.send(JSON.stringify(message));
  }
}
