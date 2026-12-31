// States for the tests, as Spyglass sends them.
import type { UIAircraft, UIFollowing, UIState, UIView } from '../../protocol/generated/ui/messages';

export const view = (icao: string, name: string, isDefault = false): UIView => ({ icao, name, isDefault, latDeg: 51.47, lonDeg: -0.46, headingDeg: 90 });

export const aircraft = (callsign: string, extra: Partial<UIAircraft> = {}): UIAircraft => ({
  callsign, aircraftType: 'A320', altitudeFt: 1400, distanceNm: 2.2, bearingDeg: 90, headingDeg: 90, origin: 'EGLL', destination: 'EIDW', phase: 'flying', ...extra,
});

export const following = (extra: Partial<UIFollowing> = {}): UIFollowing => ({
  callsign: 'BAW178', aircraftType: 'B77W', altitudeFt: 700, distanceNm: 1.9, found: true, origin: 'KJFK', destination: 'EGLL', phase: 'approach', ...extra,
});

export const state = (extra: Partial<UIState> = {}): UIState => ({
  v: 2, type: 'uiState', seq: 0, sim: 'msfs', euroScope: false, camera: 'held', cameraAt: null, lost: null, phone: null, theme: 'light', following: null,
  autoZoom: 'on', zoom: 1, label: 'on', labelLook: 'auto', labelStyle: 'card', labelNote: null, cinematic: true, panDegPerSecond: 30, rangeNm: 5,
  moved: false, airport: 'EGLL', at: { icao: 'EGLL', name: 'tower' }, nearby: [], answer: null, map: { shown: true, rangesNm: [1, 3, 5, 10], rangeNm: 3 },
  views: [view('EGLL', 'tower', true), view('EGLL', 't5-apron'), view('EGKK', 'pier')], ...extra,
});
