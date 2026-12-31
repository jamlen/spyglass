// To read and write JSON:
//
//   import { Convert, BrowserSelection, BrowserRequest, BrowserStatus } from "./messages";
//   const browserSelection = Convert.toBrowserSelection(json);
//   const json = Convert.browserSelectionToJson(browserSelection);
//   const browserRequest = Convert.toBrowserRequest(json);
//   const json = Convert.browserRequestToJson(browserRequest);
//   const browserStatus = Convert.toBrowserStatus(json);
//   const json = Convert.browserStatusToJson(browserStatus);

/**
 * Browser extension to app: the aircraft selected on a supported website, or none while
 * following is switched off (ADR 0014 rule 3).
 */
export interface BrowserSelection {
    /**
     * The aircraft selected, or null for none.
     */
    callsign: null | string;
    /**
     * broken: an aircraft's panel is open but its callsign can't be read, so callsign means
     * nothing.
     */
    reader: BrowserReader;
    seq:    number;
    /**
     * The website's name in the extension's settings, to show the user; null before any site
     * was read.
     */
    site: null | string;
    type: "browserSelection";
    v:    number;
}

/**
 * broken: an aircraft's panel is open but its callsign can't be read, so callsign means
 * nothing.
 */
export type BrowserReader = "ok" | "broken";

/**
 * Browser extension to app: what the user chose in its menu, sent once; the parts not
 * chosen are null (ADR 0014 rule 11).
 */
export interface BrowserRequest {
    /**
     * The auto-zoom to use, or null to leave it. `on` is the wide one.
     */
    autoZoom: EsAutoZoom | null;
    /**
     * true to take the sim's camera, false to give it back.
     */
    hold: boolean | null;
    /**
     * Which aircraft to label, or null to leave it.
     */
    label: BrowserLabel | null;
    /**
     * The saved view to move the camera to.
     */
    load: BrowserView | null;
    /**
     * The name to save the camera's view under, over any saved there before.
     */
    save: BrowserView | null;
    seq:  number;
    type: "browserRequest";
    v:    number;
}

/**
 * The auto-zoom in use. `on` is the wide one, by the name it had up to 0.2.1, so that older
 * plugins and extensions can read it.
 */
export type EsAutoZoom = "off" | "on" | "spotter";

/**
 * Which aircraft have a label (ADR 0015).
 */
export type BrowserLabel = "off" | "on" | "active" | "all";

/**
 * A saved view's airport and name (issue #44), as the browser extension's menu names it.
 */
export interface BrowserView {
    icao: string;
    name: string;
}

/**
 * App to browser extension: whether the camera follows the browser's aircraft, and the
 * settings its menu shows (ADR 0014 rule 3).
 */
export interface BrowserStatus {
    /**
     * The airport in context, offered for saving a view.
     */
    airport: null | string;
    /**
     * What Spyglass said to the menu's last request, for a few seconds.
     */
    answer: null | string;
    /**
     * The saved view the held camera is at, or null.
     */
    at: BrowserView | null;
    /**
     * The auto-zoom in use. `on` is the wide one, by the name it had up to 0.2.1, so that older
     * plugins and extensions can read it.
     */
    autoZoom: EsAutoZoom;
    /**
     * Whether Spyglass holds the sim's camera, or is asking for it.
     */
    camera: BrowserCamera;
    /**
     * The held camera, for the extension to draw on the website's map; null while it isn't held.
     */
    cameraAt: BrowserCameraAt | null;
    /**
     * Which aircraft have a label (ADR 0015).
     */
    label: BrowserLabel;
    /**
     * Why only the followed aircraft has a label though more were asked for, or null.
     */
    labelNote: null | string;
    /**
     * Why the camera isn't following the browser's aircraft, to show the user; null while it is.
     */
    reason: null | string;
    seq:    number;
    /**
     * The browser's aircraft while the camera follows it, otherwise null.
     */
    tracking: null | string;
    type:     "browserStatus";
    v:        number;
    /**
     * The saved views, those of the airport in context first (issue #44).
     */
    views: BrowserSavedView[];
}

/**
 * Whether Spyglass holds the sim's camera, or is asking for it.
 */
export type BrowserCamera = "free" | "asking" | "held";

export interface BrowserCameraAt {
    /**
     * The aircraft the camera follows, whoever chose it.
     */
    following: null | string;
    /**
     * The view's heading when it follows no aircraft; following one, it faces the aircraft.
     */
    headingDeg: number;
    latDeg:     number;
    lonDeg:     number;
}

export interface BrowserSavedView {
    headingDeg: number;
    icao:       string;
    latDeg:     number;
    lonDeg:     number;
    name:       string;
}

// Converts JSON strings to/from your types
// and asserts the results of JSON.parse at runtime
export class Convert {
    public static toBrowserSelection(json: string): BrowserSelection {
        return cast(JSON.parse(json), r("BrowserSelection"));
    }

    public static browserSelectionToJson(value: BrowserSelection): string {
        return JSON.stringify(uncast(value, r("BrowserSelection")), null, 2);
    }

    public static toBrowserRequest(json: string): BrowserRequest {
        return cast(JSON.parse(json), r("BrowserRequest"));
    }

    public static browserRequestToJson(value: BrowserRequest): string {
        return JSON.stringify(uncast(value, r("BrowserRequest")), null, 2);
    }

    public static toBrowserStatus(json: string): BrowserStatus {
        return cast(JSON.parse(json), r("BrowserStatus"));
    }

    public static browserStatusToJson(value: BrowserStatus): string {
        return JSON.stringify(uncast(value, r("BrowserStatus")), null, 2);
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
    "BrowserSelection": o([
        { json: "callsign", js: "callsign", typ: u(null, s("", 1, 16)) },
        { json: "reader", js: "reader", typ: r("BrowserReader") },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "site", js: "site", typ: u(null, s("", 1, 60)) },
        { json: "type", js: "type", typ: r("BrowserSelectionType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "BrowserRequest": o([
        { json: "autoZoom", js: "autoZoom", typ: u(r("EsAutoZoom"), null) },
        { json: "hold", js: "hold", typ: u(true, null) },
        { json: "label", js: "label", typ: u(r("BrowserLabel"), null) },
        { json: "load", js: "load", typ: u(r("BrowserView"), null) },
        { json: "save", js: "save", typ: u(r("BrowserView"), null) },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "type", js: "type", typ: r("BrowserRequestType") },
        { json: "v", js: "v", typ: i(0) },
    ], false),
    "BrowserView": o([
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "BrowserStatus": o([
        { json: "airport", js: "airport", typ: u(null, p("^[A-Z]{4}$")) },
        { json: "answer", js: "answer", typ: u(null, s("", undefined, 300)) },
        { json: "at", js: "at", typ: u(r("BrowserView"), null) },
        { json: "autoZoom", js: "autoZoom", typ: r("EsAutoZoom") },
        { json: "camera", js: "camera", typ: r("BrowserCamera") },
        { json: "cameraAt", js: "cameraAt", typ: u(r("BrowserCameraAt"), null) },
        { json: "label", js: "label", typ: r("BrowserLabel") },
        { json: "labelNote", js: "labelNote", typ: u(null, s("", undefined, 300)) },
        { json: "reason", js: "reason", typ: u(null, s("", undefined, 200)) },
        { json: "seq", js: "seq", typ: n(i(0), 0, undefined) },
        { json: "tracking", js: "tracking", typ: u(null, s("", 1, 16)) },
        { json: "type", js: "type", typ: r("BrowserStatusType") },
        { json: "v", js: "v", typ: i(0) },
        { json: "views", js: "views", typ: a(r("BrowserSavedView"), undefined, 200) },
    ], false),
    "BrowserCameraAt": o([
        { json: "following", js: "following", typ: u(null, s("", undefined, 16)) },
        { json: "headingDeg", js: "headingDeg", typ: n(3.14, 0, undefined) },
        { json: "latDeg", js: "latDeg", typ: n(3.14, -90, 90) },
        { json: "lonDeg", js: "lonDeg", typ: n(3.14, -180, 180) },
    ], false),
    "BrowserSavedView": o([
        { json: "headingDeg", js: "headingDeg", typ: n(3.14, 0, undefined) },
        { json: "icao", js: "icao", typ: p("^[A-Z]{4}$") },
        { json: "latDeg", js: "latDeg", typ: n(3.14, -90, 90) },
        { json: "lonDeg", js: "lonDeg", typ: n(3.14, -180, 180) },
        { json: "name", js: "name", typ: p("^[a-z0-9_-]{1,32}$") },
    ], false),
    "BrowserReader": [
        "ok",
        "broken",
    ],
    "BrowserSelectionType": [
        "browserSelection",
    ],
    "EsAutoZoom": [
        "off",
        "on",
        "spotter",
    ],
    "BrowserLabel": [
        "off",
        "on",
        "active",
        "all",
    ],
    "BrowserRequestType": [
        "browserRequest",
    ],
    "BrowserCamera": [
        "free",
        "asking",
        "held",
    ],
    "BrowserStatusType": [
        "browserStatus",
    ],
};

// Generated by https://quicktype.io

/** The link protocol's version: the `v` const of the link schemas. */
export const linkVersion = 2;
