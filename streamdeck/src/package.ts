// The files of the plugin that are made from its lists: the manifest, the icons and the profiles. build.mjs
// writes them.
import { createHash } from 'node:crypto';
import { Resvg } from '@resvg/resvg-js';
import { strToU8, zipSync, type Zippable } from 'fflate';
import { dials, keys, PLUGIN, type DialId, type KeyId } from './actions';
import { aircraft, keySvg, line, listSvg, ring, WHITE } from './art';
import { Deck } from './deck';
import { layouts, type Layout } from './layouts';

const json = (value: unknown): string => JSON.stringify(value, null, 2) + '\n';

/** Its plain face, which Stream Deck shows until the plugin draws it. */
const faceOf = (key: KeyId): string => new Deck().draw([{ id: '', key, row: 0, column: 0 }], null).get('')!.art;

const DIAL_ICONS: Record<DialId, string> = {
  'dial-aircraft': aircraft(50, 50, 0.4, 45),
  'dial-zoom': line('M50 20V80M20 50H80'),
  'dial-look': line('M12 50H88M30 32L12 50L30 68M70 32L88 50L70 68'),
  'dial-tilt': line('M50 12V88M32 30L50 12L68 30M32 70L50 88L68 70'),
  'dial-view': line('M50 88C50 88 18 58 18 40A32 32 0 0 1 82 40C82 58 50 88 50 88Z'),
  'dial-labels': line('M12 28H88V72H12ZM28 50H72'),
};

/** The art for a list icon: a key's drawing without its words is still clear at 20 pixels. */
const listIcon = (key: KeyId): string => {
  const words: Partial<Record<KeyId, string>> = {
    autozoom: ring(42, 26, WHITE) + line('M62 62L84 84M42 32V52M32 42H52'),
    labels: DIAL_ICONS['dial-labels'],
    'label-style': line('M12 24H88V56H12ZM12 76H60'),
    'label-colour': ring(50, 32, WHITE) + `<path d="M50 18A32 32 0 0 1 50 82Z" fill="${WHITE}"/>`,
    swing: line('M14 70A40 40 0 0 1 84 58M84 58L88 36M84 58L62 52'),
  };
  // Words are the only groups with a fill of their own.
  return words[key] ?? faceOf(key).replace(/<g fill="[^"]*">.*?<\/g>/g, '');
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
    Actions: (Object.keys(keys) as KeyId[]).map((key) => ({
      UUID: `${PLUGIN}.${key}`,
      Name: keys[key][0],
      Tooltip: keys[key][1],
      Icon: `imgs/${key}.png`,
      Controllers: ['Keypad'],
      States: [{ Image: `imgs/${key}.png` }],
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
      ...(Object.keys(keys) as KeyId[]).map((key) => ({
        UUID: `${PLUGIN}.${key}`,
        Name: keys[key][0],
        Tooltip: keys[key][1],
        Icon: `imgs/actions/${key}`,
        Controllers: ['Keypad'],
        States: [{ Image: `imgs/keys/${key}` }],
        // The plugin draws the words itself.
        UserTitleEnabled: false,
        DisableAutomaticStates: true,
      })),
      ...(Object.keys(dials) as DialId[]).map((dial) => ({
        UUID: `${PLUGIN}.${dial}`,
        Name: dials[dial][0],
        Tooltip: dials[dial][1],
        Icon: `imgs/actions/${dial}`,
        Controllers: ['Encoder'],
        Encoder: { layout: 'layouts/dial.json', TriggerDescription: { Rotate: dials[dial][2], Push: dials[dial][3], Touch: dials[dial][3] } },
        States: [{ Image: `imgs/actions/${dial}` }],
        UserTitleEnabled: false,
        SupportedInMultiActions: false,
      })),
    ],
    Profiles: layouts.map((l) => ({ Name: `profiles/${l.file}`, DeviceType: l.type, Readonly: false, DontAutoSwitchWhenInstalled: false })),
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
  const action = (id: KeyId | DialId, name: string, place: string) => ({
    ActionID: uuid(`${layout.file}/${place}`),
    LinkedTitle: true,
    Name: name,
    Plugin: plugin,
    Settings: {},
    State: 0,
    States: [{}],
    UUID: `${PLUGIN}.${id}`,
  });
  // "column,row"
  const onKeys = Object.fromEntries(layout.keys.flatMap((row, r) => row.map((key, c) => [`${c},${r}`, action(key, keys[key][0], `key ${c},${r}`)])));
  const onDials = Object.fromEntries((layout.dials ?? []).map((dial, i) => [`${i},0`, action(dial, dials[dial][0], `dial ${i}`)]));
  const controllers = [{ Actions: onKeys, Type: 'Keypad' }, ...(layout.dials ? [{ Actions: onDials, Type: 'Encoder' }] : [])];

  const main = uuid(`${layout.file}/page`);
  const pinned = uuid(`${layout.file}/pinned`);
  const root = `${uuid(layout.file).toUpperCase()}.sdProfile`;
  const files: Zippable = {
    [`${root}/manifest.json`]: strToU8(
      json({ Device: { Model: layout.model, UUID: '' }, Name: 'Spyglass', Pages: { Current: main, Default: pinned, Pages: [main] }, Version: '2.0' }),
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
    'imgs/plugin.png': png(icon, 256),
    'imgs/plugin@2x.png': png(icon, 512),
    'imgs/category.svg': listSvg(ring(50, 38, WHITE) + aircraft(50, 51, 0.24, 45)),
  };
  for (const key of Object.keys(keys) as KeyId[]) {
    out[`imgs/keys/${key}.svg`] = keySvg(faceOf(key));
    out[`imgs/actions/${key}.svg`] = listSvg(listIcon(key));
  }
  for (const dial of Object.keys(dials) as DialId[]) out[`imgs/actions/${dial}.svg`] = listSvg(DIAL_ICONS[dial]);
  for (const layout of layouts) out[`profiles/${layout.file}.streamDeckProfile`] = profile(layout, version);
  return out;
}

/** The same for Mirabox's software. */
export function dockFiles(version: string, icon: string): Files {
  const out: Files = { 'manifest.json': dockManifest(version), 'imgs/plugin.png': png(icon, 128) };
  for (const key of Object.keys(keys) as KeyId[]) out[`imgs/${key}.png`] = png(keySvg(faceOf(key)), 144);
  return out;
}

/** The plugin's folder as one zip. As a .streamDeckPlugin, it is what installs it in Elgato's software. */
export const pack = (folder: Record<string, Uint8Array>): Uint8Array =>
  zipSync(Object.fromEntries(Object.entries(folder).map(([path, bytes]) => [`${PLUGIN}.sdPlugin/${path}`, bytes])), { mtime: '2027-01-01' });
export { PLUGIN };
