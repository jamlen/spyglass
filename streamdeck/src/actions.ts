// What the plugin puts on a deck. The manifest, the icons, the settings page and the profiles are made from these lists.
export const PLUGIN = 'app.simspyglass.spyglass';

/** Everything a key can be. */
export const keys = {
  camera: ['Take or give back', "Take the sim's camera, or give it back"],
  left: ['Look left', 'Turn the camera left; hold to keep turning'],
  right: ['Look right', 'Turn the camera right; hold to keep turning'],
  up: ['Look up', 'Turn the camera up; hold to keep turning'],
  down: ['Look down', 'Turn the camera down; hold to keep turning'],
  centre: ['Centre', 'Centre the aircraft again after looking round'],
  swing: ['New aircraft', 'Choose if the camera swings to a new aircraft, or jumps straight to it'],
  'zoom-in': ['In', 'Zoom in; hold to keep zooming'],
  'zoom-out': ['Out', 'Zoom out; hold to keep zooming'],
  autozoom: ['Auto-zoom', "Zoom with the aircraft's distance: off, wide or spotter"],
  labels: ['Which aircraft', 'Which aircraft have a label: off, on, active or all'],
  'label-style': ['Style', "An information card, or a controller's radar label"],
  'label-colour': ['Colour', 'Light, dark, or by the time in the sim'],
  view: ['One view', "One of the airport's saved views. Add several, and each shows the next one"],
  views: ['All views', 'Show every saved view on the keys'],
  'next-view': ['Next view', 'Move the camera to the next saved view'],
  save: ['Save view', "Save the camera's view under the next free name"],
  aircraft: ['One nearby', 'An aircraft near the camera and not on stand. Add several, and each shows the next nearest'],
  matching: ['All nearby, by callsign', 'A folder of the aircraft near the camera whose callsign starts with what you type, such as VCP'],
  following: ['Following', 'The aircraft the camera follows. Press for those nearby, hold to stop following'],
  nearby: ['All nearby', 'Show every aircraft near the camera on the keys'],
  'next-aircraft': ['Next nearby', 'Follow the next aircraft near the camera that is not on stand'],
  stop: ['Stop following', 'Stop following the aircraft'],
} as const satisfies Record<string, readonly [name: string, about: string]>;

export type KeyId = keyof typeof keys;

/** A key of the profiles that pages open on: blank until one does. Not in the software's list. */
export const TILE = 'tile';

/** Everything a dial can be. */
export const dials = {
  'dial-look': ['Look round', 'Turn to look left and right, push and turn for up and down, push to centre'],
  'dial-tilt': ['Look up and down', 'Turn to look up and down, push to centre'],
  'dial-zoom': ['Zoom', 'Turn to zoom, push for auto-zoom'],
  'dial-labels': ['Labels', 'Turn to choose which aircraft have a label, push to change its style'],
  'dial-view': ['View', 'Turn to pick a saved view, push to move the camera there'],
  'dial-aircraft': ['Aircraft', 'Turn to pick an aircraft near the camera, push to follow it'],
} as const satisfies Record<string, readonly [name: string, about: string]>;

export type DialId = keyof typeof dials;

export interface Action {
  name: string;
  tooltip: string;
  /** What a key or dial with it can be, by its `does` setting. The first is what it is until one is chosen. */
  keys: readonly [KeyId, ...KeyId[]];
  dials: readonly [DialId, ...DialId[]];
  /** What a turn and a push of a dial do, in a few words. */
  turn: string;
  push: string;
}

/** What the software's list has: a few, each with its settings, rather than one for everything. */
export const actions = {
  camera: {
    name: 'Camera',
    tooltip: "Take the sim's camera, look left, right, up or down, or centre it",
    keys: ['camera', 'left', 'right', 'up', 'down', 'centre', 'swing'],
    dials: ['dial-look', 'dial-tilt'],
    turn: 'Look',
    push: 'Centre',
  },
  zoom: { name: 'Zoom', tooltip: 'Zoom in or out, or with the aircraft', keys: ['zoom-in', 'zoom-out', 'autozoom'], dials: ['dial-zoom'], turn: 'Zoom', push: 'Auto-zoom' },
  labels: {
    name: 'Labels',
    tooltip: 'Which aircraft have a label, its style or its colour',
    keys: ['labels', 'label-style', 'label-colour'],
    dials: ['dial-labels'],
    turn: 'Which aircraft',
    push: 'Change style',
  },
  views: {
    name: 'Saved views',
    tooltip: 'Move the camera to a saved view, or save one',
    keys: ['view', 'views', 'next-view', 'save'],
    dials: ['dial-view'],
    turn: 'Pick a view',
    push: 'Go there',
  },
  aircraft: {
    name: 'Aircraft',
    tooltip: 'Follow an aircraft near the camera, or stop following',
    keys: ['aircraft', 'matching', 'following', 'nearby', 'next-aircraft', 'stop'],
    dials: ['dial-aircraft'],
    turn: 'Pick an aircraft',
    push: 'Follow it',
  },
} as const satisfies Record<string, Action>;

export type ActionId = keyof typeof actions;
export const actionIds = Object.keys(actions) as ActionId[];

/** A key's or dial's settings, as the software keeps them. */
export interface Settings {
  does?: string;
  /** The callsigns a `matching` key shows, as typed. */
  filter?: string;
}

const chosen = <T extends string>(all: readonly [T, ...T[]], settings: Settings | undefined): T => all.find((id) => id === settings?.does) ?? all[0];

export const keyOf = (action: ActionId, settings?: Settings): KeyId => chosen<KeyId>(actions[action].keys, settings);
export const dialOf = (action: ActionId, settings?: Settings): DialId => chosen<DialId>(actions[action].dials, settings);

/** The starts of callsigns in `filter`, such as `VCP, BAW`, in capitals. */
export const startsOf = (filter = ''): string[] => [...new Set(filter.toUpperCase().split(/[^A-Z0-9]+/).filter(Boolean))].sort();

/** The action a key or dial is one of. */
export const actionOf = (id: KeyId | DialId): ActionId =>
  actionIds.find((action) => ([...actions[action].keys, ...actions[action].dials] as string[]).includes(id))!;
