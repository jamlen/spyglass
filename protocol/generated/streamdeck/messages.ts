// To read and write JSON:
//
//   import { Convert, DeckRequest, DeckStatus } from "./messages";
//   const deckRequest = Convert.toDeckRequest(json);
//   const json = Convert.deckRequestToJson(deckRequest);
//   const deckStatus = Convert.toDeckStatus(json);
//   const json = Convert.deckStatusToJson(deckStatus);

/**
 * Stream Deck plugin to app: what the user pressed, sent once, or neither as the heartbeat
 * (ADR 0022).
 */
export interface DeckRequest {
    /**
     * A console command, but quit.
     */
    command: null | string;
    /**
     * Whether a key or dial shows the aircraft near the camera, so the sim is to be asked for
     * them.
     */
    nearby: boolean;
    /**
     * Presses of the look and zoom keys, as in the sim (ADR 0012).
     */
    press: DeckPress | null;
    seq:   number;
    type:  "deckRequest";
    v:     number;
}

export interface DeckPress {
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
 * App to Stream Deck plugin: everything its keys show (ADR 0022).
 */
export interface DeckStatus {
    /**
     * The airport the camera is at, or null if that isn't known: the keys offer its views, and
     * save there.
     */
    airport: null | string;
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
     * Whether the camera swings to a new aircraft, instead of jumping.
     */
    cinematic: boolean;
    /**
     * The aircraft Spyglass is told to follow, or null.
     */
    following:  DeckFollowing | null;
    label:      BrowserLabel;
    labelLook:  DeckLabelLook;
    labelStyle: DeckLabelStyle;
    /**
     * Whether the look keys moved the aircraft off the centre.
     */
    moved: boolean;
    /**
     * The aircraft near the held camera, in any direction, the nearest first, and those on
     * stand after the others. Empty unless asked for.
     */
    nearby: DeckAircraft[];
    seq:    number;
    /**
     * Whether a sim is connected.
     */
    sim:  boolean;
    type: "deckStatus";
    v:    number;
    /**
     * The saved views, of every airport.
     */
    views: DeckView[];
    /**
     * The zoom the camera shows, to 0.1, or null until it is held.
     */
    zoom: number | null;
}

/**
 * A saved view's airport and name (issue #44), as the browser extension's menu names it.
 */
export interface BrowserView {
    icao: string;
    name: string;
}

export type EsAutoZoom = "off" | "on" | "wide" | "spotter";

/**
 * Whether Spyglass holds the sim's camera, or is asking for it.
 */
export type BrowserCamera = "free" | "asking" | "held";

export interface DeckFollowing {
    /**
     * Its ICAO type designator, or null if not known.
     */
    aircraftType: null | string;
    callsign:     string;
    /**
     * From the camera, or null until the sim finds it.
     */
    distanceNm: number | null;
    /**
     * Whether the camera is on it now.
     */
    found: boolean;
    /**
     * Where it is in its flight, as in `nearby`, at any distance. Absent or null if not known.
     */
    phase?: AircraftPhase | null;
}

export type AircraftPhase = "stand" | "taxi" | "departing" | "approach" | "flying";

export type BrowserLabel = "off" | "on" | "active" | "all";

export type DeckLabelLook = "auto" | "day" | "night";

export type DeckLabelStyle = "card" | "radar";

export interface DeckAircraft {
    /**
     * Its ICAO type designator, or null if not known.
     */
    aircraftType: null | string;
    callsign:     string;
    distanceNm:   number;
    /**
     * Its true heading, or null if not known.
     */
    headingDeg: number | null;
    /**
     * taxi: on the ground, and has moved in the last 5 minutes. stand: on the ground otherwise.
     * departing: on the ground, faster than 30 kt, and hasn't just landed. approach: coming
     * down below 4,000 ft above the ground, or levelled off since, and until it slows down once
     * landed. flying: any other in the air. Absent or null if its height isn't known.
     */
    phase: AircraftPhase | null;
}

export interface DeckView {
    headingDeg: number;
    icao:       string;
    name:       string;
}

// Converts JSON strings to/from your types
// and asserts the results of JSON.parse at runtime
export class Convert {
    public static toDeckRequest(json: string): DeckRequest {
        return cast(JSON.parse(json), r("DeckRequest"));
    }

    public static deckRequestToJson(value: DeckRequest): string {
        return JSON.stringify(uncast(value, r("DeckRequest")), null, 2);
    }

    public static toDeckStatus(json: string): DeckStatus {
        return cast(JSON.parse(json), r("DeckStatus"));
    }

    public static deckStatusToJson(value: DeckStatus): string {
        return JSON.stringify(uncast(value, r("DeckStatus")), null, 2);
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
    "DeckRequest": o([
        { json: "command", js: "command", typ: u(null, s("", 1, 100)) },
        { json: "nearby", js: "nearby", typ: true },
        { json: "press", js: "press", typ: u(r("DeckPress"), null) },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "type", js: "type", typ: r("DeckRequestType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "DeckPress": o([
        { json: "lookRight", js: "lookRight", typ: n(i(0), -50, 50) },
        { json: "lookUp", js: "lookUp", typ: n(i(0), -50, 50) },
        { json: "zoomIn", js: "zoomIn", typ: n(i(0), -50, 50) },
    ], false),
    "DeckStatus": o([
        { json: "airport", js: "airport", typ: u(null, p("^[A-Z]{4}$")) },
        { json: "at", js: "at", typ: u(r("BrowserView"), null) },
        { json: "autoZoom", js: "autoZoom", typ: r("EsAutoZoom") },
        { json: "camera", js: "camera", typ: r("BrowserCamera") },
        { json: "cinematic", js: "cinematic", typ: true },
        { json: "following", js: "following", typ: u(r("DeckFollowing"), null) },
        { json: "label", js: "label", typ: r("BrowserLabel") },
        { json: "labelLook", js: "labelLook", typ: r("DeckLabelLook") },
        { json: "labelStyle", js: "labelStyle", typ: r("DeckLabelStyle") },
        { json: "moved", js: "moved", typ: true },
        { json: "nearby", js: "nearby", typ: a(r("DeckAircraft"), undefined, 60) },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "sim", js: "sim", typ: true },
        { json: "type", js: "type", typ: r("DeckStatusType") },
        { json: "v", js: "v", typ: i(0) },
        { json: "views", js: "views", typ: a(r("DeckView"), undefined, 200) },
        { json: "zoom", js: "zoom", typ: u(n(3.14, 0, undefined), null) },
    ], false),
    "BrowserView": o([
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "DeckFollowing": o([
        { json: "aircraftType", js: "aircraftType", typ: u(null, s("", undefined, 4)) },
        { json: "callsign", js: "callsign", typ: s("", 1, 16) },
        { json: "distanceNm", js: "distanceNm", typ: u(n(3.14, 0, undefined), null) },
        { json: "found", js: "found", typ: true },
        { json: "phase", js: "phase", typ: u(undefined, u(r("AircraftPhase"), null)) },
    ], false),
    "DeckAircraft": o([
        { json: "aircraftType", js: "aircraftType", typ: u(null, s("", undefined, 4)) },
        { json: "callsign", js: "callsign", typ: s("", 1, 16) },
        { json: "distanceNm", js: "distanceNm", typ: n(3.14, 0, undefined) },
        { json: "headingDeg", js: "headingDeg", typ: u(n(3.14, 0, 360), null) },
        { json: "phase", js: "phase", typ: u(r("AircraftPhase"), null) },
    ], false),
    "DeckView": o([
        { json: "headingDeg", js: "headingDeg", typ: n(3.14, 0, undefined) },
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "DeckRequestType": [
        "deckRequest",
    ],
    "EsAutoZoom": [
        "off",
        "on",
        "wide",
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
    "DeckStatusType": [
        "deckStatus",
    ],
};

// Generated by https://quicktype.io

/** The link protocol's version: the `v` const of the link schemas. */
export const linkVersion = 2;
