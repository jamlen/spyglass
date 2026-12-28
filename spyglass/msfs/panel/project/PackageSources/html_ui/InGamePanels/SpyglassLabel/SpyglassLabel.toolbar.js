// Opens the label panel when Spyglass asks, so the user needn't click its icon (ADR 0015 rule 13). A panel
// can't open itself, as its page only runs once it is open. MSFS's toolbar always runs in a flight, and this
// runs in it: the icon loads it, by the onerror of an image without a source. MSFS has no documented way.
//
// The toolbar of MSFS 2024 is a page of modules: it has `engine`, but not the Coherent, CommBus.js and
// common.js globals that a panel's page has (seen on 2026-12-28).
import { RegisterViewListener } from "/Global/shared/common.js";

const PANEL = "PANEL_SPYGLASS_LABEL";
const bus = RegisterViewListener("JS_LISTENER_COMM_BUS");

function tell(what) {
    bus.call("COMM_BUS_SIMCONNECT_CALLBACK", "SpyglassLabelPanel", JSON.stringify({ toolbar: what }));
}

bus.on("SpyglassLabelOpen", () => {
    try {
        engine.call("TOOLBAR_BUTTON_TOGGLE", PANEL, true);
        tell("asked MSFS to open the label panel");
    } catch (error) {
        tell("can't ask MSFS to open it: " + error);
    }
});
