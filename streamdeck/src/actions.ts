// Every key and dial the plugin has. The manifest, the icons and the profiles are made from this list.
export const PLUGIN = 'app.simspyglass.spyglass';

export const keys = {
  camera: ['Camera', "Take the sim's camera, or give it back"],
  following: ['Following', 'The aircraft the camera follows. Press for those nearby, hold to stop following'],
  stop: ['Stop following', 'Stop following the aircraft'],
  autozoom: ['Auto-zoom', "Zoom with the aircraft's distance: off, on or spotter"],
  'zoom-in': ['Zoom in', 'Zoom in; hold to keep zooming'],
  'zoom-out': ['Zoom out', 'Zoom out; hold to keep zooming'],
  up: ['Look up', 'Turn the camera up; hold to keep turning'],
  down: ['Look down', 'Turn the camera down; hold to keep turning'],
  left: ['Look left', 'Turn the camera left; hold to keep turning'],
  right: ['Look right', 'Turn the camera right; hold to keep turning'],
  centre: ['Centre', 'Centre the aircraft again after looking round'],
  labels: ['Labels', "Which aircraft have a label: off, on, active or all"],
  'label-style': ['Label style', "An information card, or a controller's radar label"],
  'label-colour': ['Label colour', 'Light, dark, or by the time in the sim'],
  swing: ['New aircraft', 'Swing the camera to a new aircraft, or jump straight to it'],
  view: ['Saved view', "One of the airport's saved views. Add several, and each shows the next one"],
  views: ['All views', 'Show every saved view on the keys'],
  save: ['Save view', "Save the camera's view under the next free name"],
  'next-view': ['Next view', 'Move the camera to the next saved view'],
  aircraft: ['Nearby aircraft', 'An aircraft near the camera. Add several, and each shows the next nearest'],
  nearby: ['All nearby', 'Show every aircraft near the camera on the keys'],
  'next-aircraft': ['Next aircraft', 'Follow the next aircraft near the camera'],
} as const satisfies Record<string, readonly [name: string, tooltip: string]>;

export type KeyId = keyof typeof keys;

export const dials = {
  'dial-aircraft': ['Aircraft', 'Turn to pick an aircraft near the camera, push to follow it', 'Pick an aircraft', 'Follow it'],
  'dial-zoom': ['Zoom', 'Turn to zoom, push for auto-zoom', 'Zoom', 'Auto-zoom'],
  'dial-look': ['Look', 'Turn to look left and right, push and turn for up and down, push to centre', 'Look left or right', 'Centre'],
  'dial-tilt': ['Tilt', 'Turn to look up and down, push to centre', 'Look up or down', 'Centre'],
  'dial-view': ['View', 'Turn to pick a saved view, push to move the camera there', 'Pick a view', 'Go there'],
  'dial-labels': ['Labels', 'Turn to choose which aircraft have a label, push to change its style', 'Which aircraft', 'Change style'],
} as const satisfies Record<string, readonly [name: string, tooltip: string, turn: string, push: string]>;

export type DialId = keyof typeof dials;
