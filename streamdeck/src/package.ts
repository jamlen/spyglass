// The files of the plugin that are made from its lists: the manifest, the icons and the profiles. build.mjs
// writes them.
import { createHash } from 'node:crypto';
import { Resvg } from '@resvg/resvg-js';
import { strToU8, zipSync, type Zippable } from 'fflate';
import { actionIds, actionOf, actions, PLUGIN, TILE, type ActionId, type DialId, type KeyId } from './actions';
import { aircraft, dot, keySvg, line, listSvg, ring, WHITE } from './art';
import { Deck } from './deck';
import { layouts, tileLayouts, type Layout } from './layouts';
import { settingsPage } from './settings';

const json = (value: unknown): string => JSON.stringify(value, null, 2) + '\n';

/** A new key's plain face, which Stream Deck shows until the plugin draws it. */
const faceOf = (action: ActionId): string => new Deck().plain(actions[action].keys[0]).art;

/** The art for the list of actions: no words, as it is drawn at 20 pixels. */
const ICONS: Record<ActionId, string> = {
  camera: ring(50, 34, WHITE) + dot(50, 14, WHITE),
  zoom: ring(42, 26, WHITE) + line('M62 62L84 84M42 32V52M32 42H52'),
  labels: line('M12 28H88V72H12ZM28 50H72'),
  views: line('M50 88C50 88 18 58 18 40A32 32 0 0 1 82 40C82 58 50 88 50 88Z'),
  aircraft: aircraft(50, 50, 0.4, 45),
};

/** Mirabox's software reads much the same manifest, but has no profiles for a plugin to bring. */
function dockManifest(version: string): string {
  return json({
    ...about(version),
    Version: version,
    Icon: 'imgs/plugin.png',
    CategoryIcon: 'imgs/plugin.png',
    Software: { MinimumVersion: '3.10.188.226' },
    Nodejs: { Version: '20' },
    Actions: actionIds.map((id) => ({
      UUID: `${PLUGIN}.${id}`,
      Name: actions[id].name,
      Tooltip: actions[id].tooltip,
      Icon: `imgs/${id}.png`,
      PropertyInspectorPath: 'settings.html',
      Controllers: ['Keypad'],
      States: [{ Image: `imgs/${id}.png` }],
      UserTitleEnabled: false,
      DisableAutomaticStates: true,
    })),
  });
}

const about = (version: string) => ({
  UUID: PLUGIN,
  Name: 'Spyglass',
  Version: `${version}.0`,
  Author: 'jamlen',
  Description:
    'Drive Spyglass, the tower and spotter camera for EuroScope and VATSIM: follow the aircraft near you, move between saved views, look, zoom and label.',
  URL: 'https://simspyglass.app',
  Category: 'Spyglass',
  CodePath: 'bin/plugin.js',
  SDKVersion: 3,
  OS: [
    { Platform: 'mac', MinimumVersion: '12' },
    { Platform: 'windows', MinimumVersion: '10' },
  ],
});

export function manifest(version: string): string {
  return json({
    $schema: 'https://schemas.elgato.com/streamdeck/plugins/manifest.json',
    ...about(version),
    CategoryIcon: 'imgs/category',
    Icon: 'imgs/plugin',
    Software: { MinimumVersion: '7.1' },
    Nodejs: { Version: '24' },
    Actions: [
      ...actionIds.map((id) => ({
        UUID: `${PLUGIN}.${id}`,
        Name: actions[id].name,
        Tooltip: actions[id].tooltip,
        Icon: `imgs/actions/${id}`,
        PropertyInspectorPath: 'settings.html',
        Controllers: ['Keypad', 'Encoder'],
        Encoder: { layout: 'layouts/dial.json', TriggerDescription: { Rotate: actions[id].turn, Push: actions[id].push, Touch: actions[id].push } },
        States: [{ Image: `imgs/keys/${id}` }],
        // The plugin draws the words itself.
        UserTitleEnabled: false,
        DisableAutomaticStates: true,
      })),
      {
        UUID: `${PLUGIN}.${TILE}`,
        Name: 'Tile',
        Icon: 'imgs/actions/aircraft',
        VisibleInActionsList: false,
        Controllers: ['Keypad'],
        States: [{ Image: `imgs/keys/${TILE}` }],
        UserTitleEnabled: false,
        DisableAutomaticStates: true,
      },
    ],
    Profiles: [
      ...layouts.map((l) => ({ Name: `profiles/${l.file}`, DeviceType: l.type, Readonly: false, DontAutoSwitchWhenInstalled: false })),
      // Installed the first time it is needed, which the software asks the user about.
      ...tileLayouts.map((l) => ({ Name: `profiles/${l.file}`, DeviceType: l.type, Readonly: true, DontAutoSwitchWhenInstalled: true, AutoInstall: false })),
    ],
  });
}

// The same id for the same name in each build.
function uuid(name: string): string {
  const h = createHash('sha256').update(`${PLUGIN}/${name}`).digest('hex');
  return `${h.slice(0, 8)}-${h.slice(8, 12)}-4${h.slice(13, 16)}-8${h.slice(17, 20)}-${h.slice(20, 32)}`;
}

/** The folder Stream Deck keeps the page `id` in: its hex digits in base 32, with letters it can't mistake. */
export function pageFolder(id: string): string {
  const fives = (id.replaceAll('-', '') + '000').match(/.{5}/g)!;
  const digits = fives.map((five) => parseInt(five, 16).toString(32).padStart(4, '0')).join('');
  return digits.slice(0, 26).toUpperCase().replaceAll('V', 'W').replaceAll('U', 'V') + 'Z';
}

/**
 * A `.streamDeckProfile`: a zip with a manifest and one for each page. Elgato doesn't document the format; this is
 * what its app exports.
 */
export function profile(layout: Layout, version: string): Uint8Array {
  const plugin = { Name: 'Spyglass', UUID: PLUGIN, Version: `${version}.0` };
  const name = (id: KeyId | DialId | typeof TILE) => (id === TILE ? TILE : actionOf(id));
  const action = (id: KeyId | DialId | typeof TILE, place: string) => ({
    ActionID: uuid(`${layout.file}/${place}`),
    LinkedTitle: true,
    Name: id === TILE ? 'Tile' : actions[actionOf(id)].name,
    Plugin: plugin,
    Settings: id === TILE ? {} : { does: id },
    State: 0,
    States: [{}],
    UUID: `${PLUGIN}.${name(id)}`,
  });
  // "column,row"
  const onKeys = Object.fromEntries(layout.keys.flatMap((row, r) => row.map((key, c) => [`${c},${r}`, action(key, `key ${c},${r}`)])));
  const onDials = Object.fromEntries((layout.dials ?? []).map((dial, i) => [`${i},0`, action(dial, `dial ${i}`)]));
  const controllers = [{ Actions: onKeys, Type: 'Keypad' }, ...(layout.dials ? [{ Actions: onDials, Type: 'Encoder' }] : [])];

  const main = uuid(`${layout.file}/page`);
  const pinned = uuid(`${layout.file}/pinned`);
  const root = `${uuid(layout.file).toUpperCase()}.sdProfile`;
  const files: Zippable = {
    [`${root}/manifest.json`]: strToU8(
      json({ Device: { Model: layout.model, UUID: '' }, Name: layout.keys.flat().includes(TILE) ? 'Spyglass tiles' : 'Spyglass', Pages: { Current: main, Default: pinned, Pages: [main] }, Version: '2.0' }),
    ),
    [`${root}/Profiles/${pageFolder(main)}/manifest.json`]: strToU8(json({ Controllers: controllers, Icon: '', Name: '' })),
    [`${root}/Profiles/${pageFolder(pinned)}/manifest.json`]: strToU8(json({ Controllers: [{ Actions: null, Type: 'Keypad' }], Icon: '', Name: '' })),
  };
  return zipSync(files, { mtime: '2027-01-01' });
}

const png = (svg: string, width: number): Uint8Array => new Resvg(svg, { fitTo: { mode: 'width', value: width } }).render().asPng();

type Files = Record<string, string | Uint8Array>;

/** Elgato's plugin: every made file, by its path in the plugin's folder. `icon` is Spyglass's, as SVG. */
export function deckFiles(version: string, icon: string): Files {
  const out: Files = {
    'manifest.json': manifest(version),
    'settings.html': settingsPage(),
    'imgs/plugin.png': png(icon, 256),
    'imgs/plugin@2x.png': png(icon, 512),
    'imgs/category.svg': listSvg(ring(50, 38, WHITE) + aircraft(50, 51, 0.24, 45)),
  };
  for (const id of actionIds) {
    out[`imgs/keys/${id}.svg`] = keySvg(faceOf(id));
    out[`imgs/actions/${id}.svg`] = listSvg(ICONS[id]);
  }
  out[`imgs/keys/${TILE}.svg`] = keySvg('');
  for (const layout of [...layouts, ...tileLayouts]) out[`profiles/${layout.file}.streamDeckProfile`] = profile(layout, version);
  return out;
}

/** The same for Mirabox's software. */
export function dockFiles(version: string, icon: string): Files {
  const out: Files = { 'manifest.json': dockManifest(version), 'settings.html': settingsPage(), 'imgs/plugin.png': png(icon, 128) };
  for (const id of actionIds) out[`imgs/${id}.png`] = png(keySvg(faceOf(id)), 144);
  return out;
}

/** The plugin's folder as one zip. As a .streamDeckPlugin, it is what installs it in Elgato's software. */
export const pack = (folder: Record<string, Uint8Array>): Uint8Array =>
  zipSync(Object.fromEntries(Object.entries(folder).map(([path, bytes]) => [`${PLUGIN}.sdPlugin/${path}`, bytes])), { mtime: '2027-01-01' });
export { PLUGIN };
