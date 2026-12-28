// To parse this data:
//
//   import { Convert, BrowserSelection, BrowserRequest, BrowserStatus } from "./messages";
//
//   const browserSelection = Convert.toBrowserSelection(json);
//   const browserRequest = Convert.toBrowserRequest(json);
//   const browserStatus = Convert.toBrowserStatus(json);
//
// These functions will throw an error if the JSON doesn't
// match the expected interface, even if the JSON is valid.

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
     * The auto-zoom to use, or null to leave it.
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
 * The auto-zoom in use.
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
     * The auto-zoom in use.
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
        const map: any = {};
        typ.props.forEach((p: any) => map[p.json] = { key: p.js, typ: p.typ });
        typ.jsonToJS = map;
    }
    return typ.jsonToJS;
}

function jsToJSONProps(typ: any): any {
    if (typ.jsToJSON === undefined) {
        const map: any = {};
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
        return val.map(el => transform(el, typ, getProps));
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

    function transformObject(props: { [k: string]: any }, additional: any, val: any): any {
        if (val === null || typeof val !== "object" || Array.isArray(val)) {
            return invalidValue(l(ref || "object"), val, key, parent);
        }
        const result: any = {};
        Object.getOwnPropertyNames(props).forEach(key => {
            const prop = props[key];
            const v = Object.prototype.hasOwnProperty.call(val, key) ? val[key] : undefined;
            result[prop.key] = transform(v, prop.typ, getProps, key, ref);
        });
        Object.getOwnPropertyNames(val).forEach(key => {
            if (!Object.prototype.hasOwnProperty.call(props, key)) {
                result[key] = transform(val[key], additional, getProps, key, ref);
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
        return typ.hasOwnProperty("unionMembers") ? transformUnion(typ.unionMembers, val)
            : typ.hasOwnProperty("arrayItems")    ? transformArray(typ.arrayItems, val)
            : typ.hasOwnProperty("props")         ? transformObject(getProps(typ), typ.additional, val)
            : invalidValue(typ, val, key, parent);
    }
    // Numbers can be parsed by Date but shouldn't be.
    if (typ === Date && typeof val !== "number") return transformDate(val);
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

function a(typ: any) {
    return { arrayItems: typ };
}

function u(...typs: any[]) {
    return { unionMembers: typs };
}

function o(props: any[], additional: any) {
    return { props, additional };
}

function m(additional: any) {
    return { props: [], additional };
}

function r(name: string) {
    return { ref: name };
}

const typeMap: any = {
    "BrowserSelection": o([
        { json: "callsign", js: "callsign", typ: u(null, "") },
        { json: "reader", js: "reader", typ: r("BrowserReader") },
        { json: "seq", js: "seq", typ: 0 },
        { json: "site", js: "site", typ: u(null, "") },
        { json: "type", js: "type", typ: r("BrowserSelectionType") },
        { json: "v", js: "v", typ: 0 },
    ], false),
    "BrowserRequest": o([
        { json: "autoZoom", js: "autoZoom", typ: u(r("EsAutoZoom"), null) },
        { json: "hold", js: "hold", typ: u(true, null) },
        { json: "label", js: "label", typ: u(r("BrowserLabel"), null) },
        { json: "load", js: "load", typ: u(r("BrowserView"), null) },
        { json: "save", js: "save", typ: u(r("BrowserView"), null) },
        { json: "seq", js: "seq", typ: 0 },
        { json: "type", js: "type", typ: r("BrowserRequestType") },
        { json: "v", js: "v", typ: 0 },
    ], false),
    "BrowserView": o([
        { json: "icao", js: "icao", typ: "" },
        { json: "name", js: "name", typ: "" },
    ], false),
    "BrowserStatus": o([
        { json: "airport", js: "airport", typ: u(null, "") },
        { json: "answer", js: "answer", typ: u(null, "") },
        { json: "at", js: "at", typ: u(r("BrowserView"), null) },
        { json: "autoZoom", js: "autoZoom", typ: r("EsAutoZoom") },
        { json: "camera", js: "camera", typ: r("BrowserCamera") },
        { json: "cameraAt", js: "cameraAt", typ: u(r("BrowserCameraAt"), null) },
        { json: "label", js: "label", typ: r("BrowserLabel") },
        { json: "labelNote", js: "labelNote", typ: u(null, "") },
        { json: "reason", js: "reason", typ: u(null, "") },
        { json: "seq", js: "seq", typ: 0 },
        { json: "tracking", js: "tracking", typ: u(null, "") },
        { json: "type", js: "type", typ: r("BrowserStatusType") },
        { json: "v", js: "v", typ: 0 },
        { json: "views", js: "views", typ: a(r("BrowserSavedView")) },
    ], false),
    "BrowserCameraAt": o([
        { json: "following", js: "following", typ: u(null, "") },
        { json: "headingDeg", js: "headingDeg", typ: 3.14 },
        { json: "latDeg", js: "latDeg", typ: 3.14 },
        { json: "lonDeg", js: "lonDeg", typ: 3.14 },
    ], false),
    "BrowserSavedView": o([
        { json: "headingDeg", js: "headingDeg", typ: 3.14 },
        { json: "icao", js: "icao", typ: "" },
        { json: "latDeg", js: "latDeg", typ: 3.14 },
        { json: "lonDeg", js: "lonDeg", typ: 3.14 },
        { json: "name", js: "name", typ: "" },
    ], false),
    "BrowserReader": [
        "broken",
        "ok",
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
        "active",
        "all",
        "off",
        "on",
    ],
    "BrowserRequestType": [
        "browserRequest",
    ],
    "BrowserCamera": [
        "asking",
        "free",
        "held",
    ],
    "BrowserStatusType": [
        "browserStatus",
    ],
};

/** The link protocol's version: the `v` const of the link schemas. */
export const linkVersion = 2;
