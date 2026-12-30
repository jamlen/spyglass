// The settings under the lists: what each can be, and the command that sets it.
import type { UIState } from '../../protocol/generated/ui/messages';

export interface Choice {
  label: string;
  /** What it does, for its tooltip and in its menu. */
  tip: string;
  command: string;
  on: (s: UIState) => boolean;
}
export interface Amount {
  label: string;
  tip?: string;
  unit: string;
  from: number;
  to: number;
  step: number;
  value: (s: UIState) => number;
  command: (value: number) => string;
  /** Whether it matters now; always, if left out. */
  shown?: (s: UIState) => boolean;
}
export interface Setting {
  name: string;
  choices: Choice[];
  amount?: Amount;
}

export const settings: Setting[] = [
  {
    name: 'Auto-zoom',
    choices: [
      { label: 'Off', tip: 'Keep the view’s own zoom', command: 'autozoom off', on: (s) => s.autoZoom === 'off' },
      { label: 'On', tip: 'Keep the aircraft in view with room around it', command: 'autozoom on', on: (s) => s.autoZoom === 'on' },
      { label: 'Close up', tip: 'Fill more of the picture', command: 'autozoom spotter', on: (s) => s.autoZoom === 'spotter' },
    ],
  },
  {
    name: 'Labels',
    choices: [
      { label: 'Off', tip: 'No labels', command: 'labels off', on: (s) => s.label === 'off' },
      { label: 'Followed', tip: 'Only the aircraft you follow', command: 'labels on', on: (s) => s.label === 'on' },
      { label: 'Moving', tip: 'Aircraft nearby, without the parked ones', command: 'labels active', on: (s) => s.label === 'active' },
      { label: 'All', tip: 'Every aircraft nearby', command: 'labels all', on: (s) => s.label === 'all' },
    ],
  },
  {
    name: 'Drawn as',
    choices: [
      { label: 'Card', tip: 'Airline, route, type, altitude and distance', command: 'labels card', on: (s) => s.labelStyle === 'card' },
      { label: 'Radar', tip: 'A controller’s label', command: 'labels radar', on: (s) => s.labelStyle === 'radar' },
    ],
  },
  {
    name: 'Follow to',
    choices: [],
    amount: {
      label: 'Follow aircraft to',
      tip: '1 to 20. An aircraft further away than this is let go once it is leaving. One that is coming closer is still followed.',
      unit: 'NM', from: 1, to: 20, step: 1,
      value: (s) => s.rangeNm,
      command: (value) => `range ${value}`,
    },
  },
  {
    name: 'New aircraft',
    choices: [
      { label: 'Jump', tip: 'Jump straight to it', command: 'cinematic off', on: (s) => !s.cinematic },
      { label: 'Swing', tip: 'Swing the camera across', command: 'cinematic on', on: (s) => s.cinematic },
    ],
    amount: {
      label: 'Fastest swing',
      unit: '°/s', from: 10, to: 120, step: 5,
      value: (s) => s.panDegPerSecond,
      command: (value) => `cinematic ${value}`,
      shown: (s) => s.cinematic,
    },
  },
];

/** What a setting is now, for its menu's button. */
export const current = (setting: Setting, s: UIState) =>
  setting.choices.find((c) => c.on(s))?.label ?? (setting.amount ? `${setting.amount.value(s)} ${setting.amount.unit}` : '');
