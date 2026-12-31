// To read and write JSON:
//
//   import { Convert, UIRequest, UIState, UILog, PhoneHello, PhoneWelcome } from "./messages";
//   const uIRequest = Convert.toUIRequest(json);
//   const json = Convert.uIRequestToJson(uIRequest);
//   const uIState = Convert.toUIState(json);
//   const json = Convert.uIStateToJson(uIState);
//   const uILog = Convert.toUILog(json);
//   const json = Convert.uILogToJson(uILog);
//   const phoneHello = Convert.toPhoneHello(json);
//   const json = Convert.phoneHelloToJson(phoneHello);
//   const phoneWelcome = Convert.toPhoneWelcome(json);
//   const json = Convert.phoneWelcomeToJson(phoneWelcome);

/**
 * Window to app: one choice the user made there (ADR 0021 rule 4).
 */
export interface UIRequest {
    /**
     * A console command.
     */
    command: null | string;
    /**
     * For its answer to name: one more than the last, from 1 in the window and from anywhere on
     * a phone.
     */
    id: number;
    /**
     * How the map is to be, all of it; null: as it is.
     */
    map: UINewMap | null;
    /**
     * Presses of the look and zoom keys, as in the sim (ADR 0012).
     */
    press: UIPress | null;
    /**
     * The window's colours (ADR 0021 rule 11); system: as the computer is set; null: as they
     * are.
     */
    theme: UITheme | null;
    type:  "uiRequest";
    v:     number;
}

/**
 * The map (ADR 0021 rule 8).
 */
export interface UINewMap {
    /**
     * The one picked: one of `rangesNm`.
     */
    rangeNm: number;
    /**
     * The ranges to pick from, the shortest first, no two alike.
     */
    rangesNm: [number, number, number, number, ...number[]];
    shown:    boolean;
}

export interface UIPress {
    /**
     * Presses of look right; negative is left.
     */
    lookRight: number;
    /**
     * Presses of look up; negative is down.
     */
    lookUp: number;
    /**
     * Presses of zoom in; negative is out.
     */
    zoomIn: number;
}

/**
 * The window's colours (ADR 0021 rule 11); system: as the computer is set.
 */
export type UITheme = "system" | "light" | "dark";

/**
 * App to its window: everything the window shows but the log (ADR 0021 rule 4).
 */
export interface UIState {
    /**
     * The airport the camera is at, or null if that isn't known.
     */
    airport: null | string;
    /**
     * The last request answered, or null before any.
     */
    answer: UIAnswer | null;
    /**
     * The saved view the held camera is at, or null.
     */
    at:       BrowserView | null;
    autoZoom: EsAutoZoom;
    /**
     * Whether Spyglass holds the sim's camera, or is asking for it.
     */
    camera: BrowserCamera;
    /**
     * The held camera, for the map; null while it isn't held.
     */
    cameraAt: UICameraAt | null;
    /**
     * Whether the camera swings to a new aircraft, instead of jumping.
     */
    cinematic: boolean;
    /**
     * Whether EuroScope is connected.
     */
    euroScope: boolean;
    /**
     * The aircraft Spyglass is told to follow, or null.
     */
    following: UIFollowing | null;
    label:     BrowserLabel;
    labelLook: DeckLabelLook;
    /**
     * Why only the followed aircraft has a label though more were asked for, or null.
     */
    labelNote:  null | string;
    labelStyle: DeckLabelStyle;
    /**
     * Why the sim took the camera back, as in `you changed view in MSFS`, until it is taken
     * again; null otherwise.
     */
    lost: null | string;
    /**
     * The map (ADR 0021 rule 8).
     */
    map: UIMap;
    /**
     * Whether the look keys moved the aircraft off the centre.
     */
    moved: boolean;
    /**
     * The aircraft near the held camera, in any direction, the nearest first, and those on
     * stand after the others.
     */
    nearby: UIAircraft[];
    /**
     * The fastest it swings there.
     */
    panDegPerSecond: number;
    /**
     * Phones and tablets (ADR 0024); null on one of them.
     */
    phone: UIPhone | null;
    /**
     * How far from the camera an aircraft can be followed.
     */
    rangeNm: number;
    seq:     number;
    /**
     * The sim connected, or null.
     */
    sim: UISim | null;
    /**
     * The window's colours (ADR 0021 rule 11); system: as the computer is set.
     */
    theme: UITheme;
    type:  "uiState";
    v:     number;
    /**
     * The saved views, those of the airport in context first.
     */
    views: UIView[];
    /**
     * The zoom the camera shows, to 0.1, or null until it is held.
     */
    zoom: number | null;
}

export interface UIAnswer {
    /**
     * The request's id.
     */
    id: number;
    /**
     * What the terminal shows for it at once; none while the sim is still to confirm it. That
     * line comes in the log.
     */
    lines: string[];
}

/**
 * A saved view's airport and name (issue #44), as the browser extension's menu names it.
 */
export interface BrowserView {
    icao: string;
    name: string;
}

export type EsAutoZoom = "off" | "on" | "spotter";

/**
 * Whether Spyglass holds the sim's camera, or is asking for it.
 */
export type BrowserCamera = "free" | "asking" | "held";

export interface UICameraAt {
    /**
     * Where it looks now, to 1 degree, whatever it follows.
     */
    headingDeg: number;
    latDeg:     number;
    lonDeg:     number;
    /**
     * The angle its picture is wide, to 0.5 degrees: smaller when zoomed in.
     */
    widthDeg: number;
}

export interface UIFollowing {
    /**
     * Its ICAO type designator, or null if not known.
     */
    aircraftType: null | string;
    /**
     * Its height above mean sea level in feet, to 100, or null if not known.
     */
    altitudeFt: number | null;
    callsign:   string;
    /**
     * Where it flies to.
     */
    destination: null | string;
    /**
     * From the camera, or null until the sim finds it.
     */
    distanceNm: number | null;
    /**
     * Whether the camera is on it now.
     */
    found: boolean;
    /**
     * Where it flies from, an ICAO code, or null if not known.
     */
    origin: null | string;
    /**
     * Where it is in its flight, as in `nearby`, at any distance. Absent or null if not known.
     */
    phase?: AircraftPhase | null;
}

export type AircraftPhase = "stand" | "taxi" | "departing" | "approach" | "flying";

export type BrowserLabel = "off" | "on" | "active" | "all";

export type DeckLabelLook = "auto" | "day" | "night";

export type DeckLabelStyle = "card" | "radar";

/**
 * The map (ADR 0021 rule 8).
 */
export interface UIMap {
    /**
     * The one picked: one of `rangesNm`.
     */
    rangeNm: number;
    /**
     * The ranges to pick from, the shortest first, no two alike.
     */
    rangesNm: [number, number, number, number, ...number[]];
    shown:    boolean;
}

export interface UIAircraft {
    /**
     * Its ICAO type designator, or null if not known.
     */
    aircraftType: null | string;
    /**
     * Its height above mean sea level in feet, to 100, or null if not known.
     */
    altitudeFt: number | null;
    /**
     * Its true bearing from the camera.
     */
    bearingDeg: number;
    callsign:   string;
    /**
     * Where it flies to.
     */
    destination: null | string;
    distanceNm:  number;
    /**
     * Its true heading, or null if not known.
     */
    headingDeg: number | null;
    /**
     * Where it flies from, an ICAO code, or null if not known.
     */
    origin: null | string;
    /**
     * taxi: on the ground, and has moved in the last 5 minutes. stand: on the ground otherwise.
     * departing: on the ground, faster than 30 kt, and hasn't just landed. approach: coming
     * down below 4,000 ft above the ground, or levelled off since, and until it slows down once
     * landed. flying: any other in the air. Absent or null if its height isn't known.
     */
    phase: AircraftPhase | null;
}

export interface UIPhone {
    /**
     * What to open on one; null: this PC is on no home network.
     */
    address: null | string;
    /**
     * The six digits to type there, while a code works.
     */
    code:      null | string;
    connected: number;
    /**
     * Why it can't listen.
     */
    failure: null | string;
    /**
     * Whether Spyglass listens for them.
     */
    on:     boolean;
    paired: number;
}

export type UISim = "msfs" | "xplane";

export interface UIView {
    headingDeg: number;
    icao:       string;
    /**
     * Whether it is its airport's default view.
     */
    isDefault: boolean;
    latDeg:    number;
    lonDeg:    number;
    name:      string;
}

/**
 * App to its window: lines the terminal showed (ADR 0021 rule 4).
 */
export interface UILog {
    /**
     * Whether the page is to start its log again with these, as it has just loaded.
     */
    fresh: boolean;
    lines: UILogLine[];
    type:  "uiLog";
    v:     number;
}

export interface UILogLine {
    /**
     * When, in milliseconds since 1970 in UTC.
     */
    at:   number;
    text: string;
}

/**
 * Phone or tablet to app: its first message, with one of the two (ADR 0024 rule 7).
 */
export interface PhoneHello {
    /**
     * The code that Spyglass shows on the PC.
     */
    code: null | string;
    /**
     * The key it was given when it was paired.
     */
    key:  null | string;
    type: "phoneHello";
    v:    number;
}

/**
 * App to phone or tablet: the answer to its phoneHello. After a refusal the connection
 * closes.
 */
export interface PhoneWelcome {
    /**
     * The key it has from now on; null when it had one, or was refused.
     */
    key: null | string;
    /**
     * Why it was refused, to show the user; null: it wasn't.
     */
    refused: null | string;
    /**
     * Names this run of Spyglass: a page that met another has to load itself again.
     */
    run:  string;
    type: "phoneWelcome";
    v:    number;
}

// Converts JSON strings to/from your types
// and asserts the results of JSON.parse at runtime
export class Convert {
    public static toUIRequest(json: string): UIRequest {
        return cast(JSON.parse(json), r("UIRequest"));
    }

    public static uIRequestToJson(value: UIRequest): string {
        return JSON.stringify(uncast(value, r("UIRequest")), null, 2);
    }

    public static toUIState(json: string): UIState {
        return cast(JSON.parse(json), r("UIState"));
    }

    public static uIStateToJson(value: UIState): string {
        return JSON.stringify(uncast(value, r("UIState")), null, 2);
    }

    public static toUILog(json: string): UILog {
        return cast(JSON.parse(json), r("UILog"));
    }

    public static uILogToJson(value: UILog): string {
        return JSON.stringify(uncast(value, r("UILog")), null, 2);
    }

    public static toPhoneHello(json: string): PhoneHello {
        return cast(JSON.parse(json), r("PhoneHello"));
    }

    public static phoneHelloToJson(value: PhoneHello): string {
        return JSON.stringify(uncast(value, r("PhoneHello")), null, 2);
    }

    public static toPhoneWelcome(json: string): PhoneWelcome {
        return cast(JSON.parse(json), r("PhoneWelcome"));
    }

    public static phoneWelcomeToJson(value: PhoneWelcome): string {
        return JSON.stringify(uncast(value, r("PhoneWelcome")), null, 2);
    }
}

function invalidValue(typ: any, val: any, key: any, parent: any = ''): never {
    const prettyTyp = prettyTypeName(typ);
    const parentText = parent ? ` on ${parent}` : '';
    const keyText = key ? ` for key "${key}"` : '';
    throw Error(`Invalid value${keyText}${parentText}. Expected ${prettyTyp} but got ${JSON.stringify(val)}`);
}

function prettyTypeName(typ: any): string {
    if (Array.isArray(typ)) {
        if (typ.length === 2 && typ[0] === undefined) {
            return `an optional ${prettyTypeName(typ[1])}`;
        } else {
            return `one of [${typ.map(a => { return prettyTypeName(a); }).join(", ")}]`;
        }
    } else if (typeof typ === "object" && typ.literal !== undefined) {
        return typ.literal;
    } else {
        return typeof typ;
    }
}

function jsonToJSProps(typ: any): any {
    if (typ.jsonToJS === undefined) {
        const map: any = Object.create(null);
        typ.props.forEach((p: any) => map[p.json] = { key: p.js, typ: p.typ });
        typ.jsonToJS = map;
    }
    return typ.jsonToJS;
}

function jsToJSONProps(typ: any): any {
    if (typ.jsToJSON === undefined) {
        const map: any = Object.create(null);
        typ.props.forEach((p: any) => map[p.js] = { key: p.json, typ: p.typ });
        typ.jsToJSON = map;
    }
    return typ.jsToJSON;
}

function transform(val: any, typ: any, getProps: any, key: any = '', parent: any = ''): any {
    function transformPrimitive(typ: string, val: any): any {
        if (typeof typ === typeof val) return val;
        return invalidValue(typ, val, key, parent);
    }

    function transformUnion(typs: any[], val: any): any {
        // val must validate against one typ in typs
        const l = typs.length;
        for (let i = 0; i < l; i++) {
            const typ = typs[i];
            try {
                return transform(val, typ, getProps);
            } catch (_) {}
        }
        return invalidValue(typs, val, key, parent);
    }

    function transformEnum(cases: string[], val: any): any {
        if (cases.indexOf(val) !== -1) return val;
        return invalidValue(cases.map(a => { return l(a); }), val, key, parent);
    }

    function transformArray(typ: any, val: any): any {
        // val must be an array with no invalid elements
        if (!Array.isArray(val)) return invalidValue(l("array"), val, key, parent);
        if ((typ.min !== undefined && val.length < typ.min) || (typ.max !== undefined && val.length > typ.max)) return invalidValue(l("array"), val, key, parent);
        return val.map(el => transform(el, typ.arrayItems, getProps));
    }

    function transformDate(val: any): any {
        if (val === null) {
            return null;
        }
        const d = new Date(val);
        if (isNaN(d.valueOf())) {
            return invalidValue(l("Date"), val, key, parent);
        }
        return d;
    }

    function setProperty(obj: any, key: string, value: any) {
        if (key === "__proto__") {
            // Assigning to __proto__ would set the prototype instead
            Object.defineProperty(obj, key, { value, configurable: true, enumerable: true, writable: true });
        } else {
            obj[key] = value;
        }
    }

    function transformObject(props: { [k: string]: any }, additional: any, val: any): any {
        if (val === null || typeof val !== "object" || Array.isArray(val) || val instanceof Date) {
            return invalidValue(l(ref || "object"), val, key, parent);
        }
        const result: any = {};
        Object.getOwnPropertyNames(props).forEach(key => {
            const prop = props[key];
            const v = Object.prototype.hasOwnProperty.call(val, key) ? val[key] : undefined;
            setProperty(result, prop.key, transform(v, prop.typ, getProps, key, ref));
        });
        Object.getOwnPropertyNames(val).forEach(key => {
            if (!Object.prototype.hasOwnProperty.call(props, key)) {
                setProperty(result, key, transform(val[key], additional, getProps, key, ref));
            }
        });
        return result;
    }

    if (typ === "any") return val;
    if (typ === null) {
        if (val === null) return val;
        return invalidValue(typ, val, key, parent);
    }
    if (typ === false) return invalidValue(typ, val, key, parent);
    let ref: any = undefined;
    while (typeof typ === "object" && typ.ref !== undefined) {
        ref = typ.ref;
        typ = typeMap[typ.ref];
    }
    if (Array.isArray(typ)) return transformEnum(typ, val);
    if (typeof typ === "object") {
        return typ.hasOwnProperty("pattern")      ? typeof val === "string" && new RegExp(typ.pattern).test(val) ? val : invalidValue(typ, val, key, parent)
            : typ.hasOwnProperty("string")       ? typeof val === "string" && (typ.min === undefined || Array.from(val).length >= typ.min) && (typ.max === undefined || Array.from(val).length <= typ.max) ? transform(val, typ.string, getProps, key, parent) : invalidValue(typ, val, key, parent)
            : typ.hasOwnProperty("number")       ? typeof val === "number" && (typ.min === undefined || val >= typ.min) && (typ.max === undefined || val <= typ.max) ? transform(val, typ.number, getProps, key, parent) : invalidValue(typ, val, key, parent)
            : typ.hasOwnProperty("integer")      ? typeof val === "number" && val % 1 === 0 ? val : invalidValue(l("integer"), val, key, parent)
            : typ.hasOwnProperty("unionMembers") ? transformUnion(typ.unionMembers, val)
            : typ.hasOwnProperty("arrayItems")    ? transformArray(typ, val)
            : typ.hasOwnProperty("props")         ? transformObject(getProps(typ), typ.additional, val)
            : invalidValue(typ, val, key, parent);
    }
    // Numbers can be parsed by Date but shouldn't be.
    if (typ === Date && (typeof val === "string" || val instanceof Date)) return transformDate(val);
    return transformPrimitive(typ, val);
}

function cast<T>(val: any, typ: any): T {
    return transform(val, typ, jsonToJSProps);
}

function uncast<T>(val: T, typ: any): any {
    return transform(val, typ, jsToJSONProps);
}

function l(typ: any) {
    return { literal: typ };
}

function a(typ: any, min: any = undefined, max: any = undefined) {
    return { arrayItems: typ, min, max };
}

function i(typ: any) {
    return { integer: typ };
}

function p(pattern: any) {
    return { pattern };
}

function s(typ: any, min: any, max: any) {
    return { string: typ, min, max };
}

function n(typ: any, min: any, max: any) {
    return { number: typ, min, max };
}

function u(...typs: any[]) {
    return { unionMembers: typs };
}

function o(props: any[], additional: any) {
    return { props, additional };
}

function m(additional: any) {
    const props: any[] = [];
    return { props, additional };
}

function r(name: string) {
    return { ref: name };
}

const typeMap: any = {
    "UIRequest": o([
        { json: "command", js: "command", typ: u(null, s("", 1, 100)) },
        { json: "id", js: "id", typ: n(i(0), 1, undefined) },
        { json: "map", js: "map", typ: u(r("UINewMap"), null) },
        { json: "press", js: "press", typ: u(r("UIPress"), null) },
        { json: "theme", js: "theme", typ: u(r("UITheme"), null) },
        { json: "type", js: "type", typ: r("UIRequestType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "UINewMap": o([
        { json: "rangeNm", js: "rangeNm", typ: n(3.14, 0.5, 40) },
        { json: "rangesNm", js: "rangesNm", typ: a(n(3.14, 0.5, 40), 4, 4) },
        { json: "shown", js: "shown", typ: true },
    ], false),
    "UIPress": o([
        { json: "lookRight", js: "lookRight", typ: n(i(0), -50, 50) },
        { json: "lookUp", js: "lookUp", typ: n(i(0), -50, 50) },
        { json: "zoomIn", js: "zoomIn", typ: n(i(0), -50, 50) },
    ], false),
    "UIState": o([
        { json: "airport", js: "airport", typ: u(null, p("^[A-Z]{4}$")) },
        { json: "answer", js: "answer", typ: u(r("UIAnswer"), null) },
        { json: "at", js: "at", typ: u(r("BrowserView"), null) },
        { json: "autoZoom", js: "autoZoom", typ: r("EsAutoZoom") },
        { json: "camera", js: "camera", typ: r("BrowserCamera") },
        { json: "cameraAt", js: "cameraAt", typ: u(r("UICameraAt"), null) },
        { json: "cinematic", js: "cinematic", typ: true },
        { json: "euroScope", js: "euroScope", typ: true },
        { json: "following", js: "following", typ: u(r("UIFollowing"), null) },
        { json: "label", js: "label", typ: r("BrowserLabel") },
        { json: "labelLook", js: "labelLook", typ: r("DeckLabelLook") },
        { json: "labelNote", js: "labelNote", typ: u(null, s("", undefined, 300)) },
        { json: "labelStyle", js: "labelStyle", typ: r("DeckLabelStyle") },
        { json: "lost", js: "lost", typ: u(null, s("", undefined, 100)) },
        { json: "map", js: "map", typ: r("UIMap") },
        { json: "moved", js: "moved", typ: true },
        { json: "nearby", js: "nearby", typ: a(r("UIAircraft"), undefined, 60) },
        { json: "panDegPerSecond", js: "panDegPerSecond", typ: 3.14 },
        { json: "phone", js: "phone", typ: u(r("UIPhone"), null) },
        { json: "rangeNm", js: "rangeNm", typ: 3.14 },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "sim", js: "sim", typ: u(r("UISim"), null) },
        { json: "theme", js: "theme", typ: r("UITheme") },
        { json: "type", js: "type", typ: r("UIStateType") },
        { json: "v", js: "v", typ: i(0) },
        { json: "views", js: "views", typ: a(r("UIView"), undefined, 200) },
        { json: "zoom", js: "zoom", typ: u(n(3.14, 0, undefined), null) },
    ], false),
    "UIAnswer": o([
        { json: "id", js: "id", typ: n(i(0), 1, undefined) },
        { json: "lines", js: "lines", typ: a("", undefined, 100) },
    ], false),
    "BrowserView": o([
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "UICameraAt": o([
        { json: "headingDeg", js: "headingDeg", typ: n(3.14, 0, undefined) },
        { json: "latDeg", js: "latDeg", typ: n(3.14, -90, 90) },
        { json: "lonDeg", js: "lonDeg", typ: n(3.14, -180, 180) },
        { json: "widthDeg", js: "widthDeg", typ: n(3.14, undefined, 180) },
    ], false),
    "UIFollowing": o([
        { json: "aircraftType", js: "aircraftType", typ: u(null, s("", undefined, 4)) },
        { json: "altitudeFt", js: "altitudeFt", typ: u(i(0), null) },
        { json: "callsign", js: "callsign", typ: s("", 1, 16) },
        { json: "destination", js: "destination", typ: u(null, s("", undefined, 4)) },
        { json: "distanceNm", js: "distanceNm", typ: u(n(3.14, 0, undefined), null) },
        { json: "found", js: "found", typ: true },
        { json: "origin", js: "origin", typ: u(null, s("", undefined, 4)) },
        { json: "phase", js: "phase", typ: u(undefined, u(r("AircraftPhase"), null)) },
    ], false),
    "UIMap": o([
        { json: "rangeNm", js: "rangeNm", typ: n(3.14, 0.5, 40) },
        { json: "rangesNm", js: "rangesNm", typ: a(n(3.14, 0.5, 40), 4, 4) },
        { json: "shown", js: "shown", typ: true },
    ], false),
    "UIAircraft": o([
        { json: "aircraftType", js: "aircraftType", typ: u(null, s("", undefined, 4)) },
        { json: "altitudeFt", js: "altitudeFt", typ: u(i(0), null) },
        { json: "bearingDeg", js: "bearingDeg", typ: n(3.14, 0, 360) },
        { json: "callsign", js: "callsign", typ: s("", 1, 16) },
        { json: "destination", js: "destination", typ: u(null, s("", undefined, 4)) },
        { json: "distanceNm", js: "distanceNm", typ: n(3.14, 0, undefined) },
        { json: "headingDeg", js: "headingDeg", typ: u(n(3.14, 0, 360), null) },
        { json: "origin", js: "origin", typ: u(null, s("", undefined, 4)) },
        { json: "phase", js: "phase", typ: u(r("AircraftPhase"), null) },
    ], false),
    "UIPhone": o([
        { json: "address", js: "address", typ: u(null, "") },
        { json: "code", js: "code", typ: u(null, "") },
        { json: "connected", js: "connected", typ: n(i(0), 0, undefined) },
        { json: "failure", js: "failure", typ: u(null, "") },
        { json: "on", js: "on", typ: true },
        { json: "paired", js: "paired", typ: n(i(0), 0, undefined) },
    ], false),
    "UIView": o([
        { json: "headingDeg", js: "headingDeg", typ: n(3.14, 0, undefined) },
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "isDefault", js: "isDefault", typ: true },
        { json: "latDeg", js: "latDeg", typ: n(3.14, -90, 90) },
        { json: "lonDeg", js: "lonDeg", typ: n(3.14, -180, 180) },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "UILog": o([
        { json: "fresh", js: "fresh", typ: true },
        { json: "lines", js: "lines", typ: a(r("UILogLine")) },
        { json: "type", js: "type", typ: r("UILogType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "UILogLine": o([
        { json: "at", js: "at", typ: n(i(0), 0, undefined) },
        { json: "text", js: "text", typ: "" },
    ], false),
    "PhoneHello": o([
        { json: "code", js: "code", typ: u(null, p("^[0-9]{6}$")) },
        { json: "key", js: "key", typ: u(null, p("^[0-9a-f]{32}$")) },
        { json: "type", js: "type", typ: r("PhoneHelloType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "PhoneWelcome": o([
        { json: "key", js: "key", typ: u(null, p("^[0-9a-f]{32}$")) },
        { json: "refused", js: "refused", typ: u(null, "") },
        { json: "run", js: "run", typ: "" },
        { json: "type", js: "type", typ: r("PhoneWelcomeType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "UITheme": [
        "system",
        "light",
        "dark",
    ],
    "UIRequestType": [
        "uiRequest",
    ],
    "EsAutoZoom": [
        "off",
        "on",
        "spotter",
    ],
    "BrowserCamera": [
        "free",
        "asking",
        "held",
    ],
    "AircraftPhase": [
        "stand",
        "taxi",
        "departing",
        "approach",
        "flying",
    ],
    "BrowserLabel": [
        "off",
        "on",
        "active",
        "all",
    ],
    "DeckLabelLook": [
        "auto",
        "day",
        "night",
    ],
    "DeckLabelStyle": [
        "card",
        "radar",
    ],
    "UISim": [
        "msfs",
        "xplane",
    ],
    "UIStateType": [
        "uiState",
    ],
    "UILogType": [
        "uiLog",
    ],
    "PhoneHelloType": [
        "phoneHello",
    ],
    "PhoneWelcomeType": [
        "phoneWelcome",
    ],
};

// Generated by https://quicktype.io

/** The link protocol's version: the `v` const of the link schemas. */
export const linkVersion = 2;
