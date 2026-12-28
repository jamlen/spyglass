"use strict";

// The labels on aircraft, in MSFS's own picture (ADR 0015). Spyglass sends "SpyglassLabel" events with the
// followed aircraft's card, small tags for the others near the camera ("labels all"), or a controller's box
// for each ("labels radar"), and where each goes;
// this page draws them, and tells Spyglass how large the picture is
// with "SpyglassLabelPanel" events, once a second. spyglass/msfs/core's label_panel.cpp is the other end.
(function () {
    // Without word from Spyglass for this long, it has stopped: it repeats itself every second.
    const QUIET_MS = 3500;
    // Spyglass knows ten times a second where the aircraft are: the labels glide between.
    const GLIDE_MS = 100;
    // The card's and a tag's width in label.h's units.
    const WIDTH = 300, TAG_WIDTH = 170, BOX_WIDTH = 170;

    const byId = (id) => document.getElementById(id);
    const label = byId("label");
    const logo = byId("logo");
    const airline = logo.parentElement;
    const ui = byId("SpyglassLabel");

    let bus = null;
    let heardAt = 0;
    let drawn = "";
    // The tags shown, by callsign, and the controller's boxes.
    const tags = new Map(), boxes = new Map();

    // MSFS's panel window needs an element of its own round it.
    window.customElements.define("ingamepanel-spyglass-label", class extends HTMLElement {});
    if (typeof checkAutoload === "function") checkAutoload();

    // Moves a label to where Spyglass says its aircraft is.
    class Mover {
        constructor(element) {
            this.element = element;
            this.pointers = element.querySelectorAll(".pointer");
            this.to = null;
        }

        // Glides to `spot`, unless `jumps`, or it goes to the other side of the aircraft or was hidden.
        go(spot, jumps) {
            const now = performance.now();
            const next = { x: spot.x, y: spot.y, pointerX: spot.pointerX, below: spot.below };
            const glides = !jumps && this.to && this.to.below === next.below;
            this.from = glides ? this.at(now) : next;
            this.to = next;
            this.movedAt = now;
            this.element.classList.toggle("under", next.below);
            this.element.classList.toggle("above", !next.below);
            this.element.classList.remove("hidden");
            this.put(this.from);
        }

        at(now) {
            const share = Math.min(1, (now - this.movedAt) / GLIDE_MS);
            const mix = (name) => this.from[name] + (this.to[name] - this.from[name]) * share;
            return { x: mix("x"), y: mix("y"), pointerX: mix("pointerX") };
        }

        put(spot) {
            this.element.style.transform =
                "translate(" + Math.round(spot.x) + "px, " + Math.round(spot.y) + "px)";
            for (const pointer of this.pointers)
                pointer.style.marginLeft = spot.pointerX - pointer.offsetWidth / 2 + "px";
        }

        frame(now) {
            if (this.to) this.put(this.at(now));
        }

        hide() {
            this.element.classList.add("hidden");
            this.to = null;
        }
    }

    // Moves a controller's box, and the line from its corner to the aircraft.
    class BoxMover {
        constructor(element) {
            this.element = element;
            this.line = element.querySelector(".line");
            this.to = null;
        }

        // Glides to `box`, unless it goes to another side of the aircraft.
        go(box) {
            const now = performance.now();
            const next = [box.x, box.y].concat(box.line);
            const glides = this.to && this.to[2] === next[2] && this.to[3] === next[3];
            this.from = glides ? this.at(now) : next;
            this.to = next;
            this.movedAt = now;
            this.put(this.from);
        }

        at(now) {
            const share = Math.min(1, (now - this.movedAt) / GLIDE_MS);
            return this.from.map((v, i) => v + (this.to[i] - v) * share);
        }

        put([x, y, fromX, fromY, toX, toY]) {
            this.element.style.transform = "translate(" + Math.round(x) + "px, " + Math.round(y) + "px)";
            const across = toX - fromX, down = toY - fromY;
            this.line.style.width = Math.hypot(across, down) + "px";
            this.line.style.transform = "translate(" + fromX + "px, " + fromY + "px) rotate(" +
                Math.atan2(down, across) + "rad)";
        }

        frame(now) {
            if (this.to) this.put(this.at(now));
        }
    }
    const card = new Mover(label);
    let cardOf = "";

    // Puts `text` in the element, made smaller until it fits.
    function write(id, text, units, unit) {
        writeIn(byId(id), text, units, unit);
    }

    function writeIn(element, text, units, unit) {
        element.textContent = text;
        for (let size = units; ; size *= 0.94) {
            element.style.fontSize = size * unit + "px";
            if (element.scrollWidth <= element.clientWidth || size <= units * 0.7) return;
        }
    }

    function writeAirport(name, airport, unit) {
        write(name + "Code", airport ? airport.code : "?", 18, unit);
        write(name + "City", airport ? airport.city : "", 14, unit);
    }

    // The airline's name, until its logo loads. With neither, the callsign has the whole width.
    function writeAirline(card, unit) {
        const source = /^[A-Z]{3}$/.test(card.airlineCode) ? "logos/" + card.airlineCode + ".png" : "";
        if ((logo.getAttribute("src") || "") !== source) {
            airline.classList.remove("logo");
            if (source) logo.setAttribute("src", source);
            else logo.removeAttribute("src");
        }
        airline.classList.toggle("none", !card.airline && !airline.classList.contains("logo"));
        write("airline", card.airline, 17, unit);
    }
    // Only a picture that is really there counts: MSFS isn't sure to report a missing one as an error.
    logo.onload = () => {
        if (logo.naturalWidth === 0) return;
        airline.classList.add("logo");
        drawn = "";  // the callsign has less room now
    };

    function draw(m) {
        const unit = m.width / WIDTH;
        label.style.setProperty("--unit", String(unit));
        label.classList.toggle("noroute", !m.card.origin && !m.card.destination);
        writeAirline(m.card, unit);
        write("callsign", m.card.callsign, 22, unit);
        writeAirport("origin", m.card.origin, unit);
        writeAirport("destination", m.card.destination, unit);
        write("altitude", m.card.altitude, 17, unit);
        write("distance", m.card.distance, 15, unit);
        write("aircraft", m.card.aircraft, 17, unit);
    }

    function show(m) {
        card.go(m, m.card.callsign !== cardOf);
        cardOf = m.card.callsign;
        // Laid out only when it says something else, or is another size.
        const content = JSON.stringify([m.card, m.width]);
        if (content !== drawn) draw(m);
        drawn = content;
    }

    function newTag() {
        const element = document.createElement("div");
        element.className = "tag hidden";
        element.innerHTML = '<div class="pointer up"></div>' +
            '<div class="head"><span class="name"></span><b class="type"></b></div>' +
            '<div class="row"><b class="way"></b><span class="height"></span></div>' +
            '<div class="pointer down"></div>';
        document.body.appendChild(element);
        return { mover: new Mover(element), drawn: "" };
    }

    function drawTag(element, t) {
        const unit = t.width / TAG_WIDTH;
        const put = (name, text, units) => writeIn(element.querySelector("." + name), text, units, unit);
        element.style.setProperty("--unit", String(unit));
        put("name", t.callsign, 16);
        put("type", t.aircraft, 13);
        put("way", t.route, 13);
        put("height", t.altitude, 13);
    }

    // Removes those of `shown` that aren't in `wanted`.
    function removeOthers(shown, wanted) {
        const named = new Set(wanted.map((t) => t.callsign));
        for (const [callsign, tag] of shown)
            if (!named.has(callsign)) {
                tag.mover.element.remove();
                shown.delete(callsign);
            }
    }

    function showTags(others) {
        removeOthers(tags, others);
        for (const t of others) {
            if (!tags.has(t.callsign)) tags.set(t.callsign, newTag());
            const tag = tags.get(t.callsign);
            tag.mover.go(t, false);
            const content = JSON.stringify([t.callsign, t.aircraft, t.route, t.altitude, t.width]);
            if (content !== tag.drawn) drawTag(tag.mover.element, t);
            tag.drawn = content;
        }
    }

    function newBox() {
        const element = document.createElement("div");
        element.className = "box";
        // The arrow is drawn, as MSFS's font may have none.
        element.innerHTML = '<div class="line"></div><div class="text">' +
            '<div><span class="name"></span><span class="wake"></span></div>' +
            '<div><span class="height"></span>' +
            '<svg viewBox="-10 -10 20 20"><path d="M0 7 L0 -7 M-4 -2.5 L0 -7 L4 -2.5"/></svg>' +
            '<span class="type"></span></div>' +
            '<div><span class="range"></span><span>NM</span></div></div>';
        document.body.appendChild(element);
        return { mover: new BoxMover(element), drawn: "" };
    }

    function drawBox(element, b, width) {
        const put = (name, text) => { element.querySelector("." + name).textContent = text; };
        element.style.setProperty("--unit", String(width / BOX_WIDTH));
        element.classList.toggle("followed", Boolean(b.followed));
        element.classList.toggle("level", !b.trend || !b.altitude);
        element.classList.toggle("descending", b.trend < 0);
        put("name", b.callsign);
        put("wake", b.wake);
        put("height", b.altitude);
        put("type", b.aircraft);
        put("range", b.distance);
    }

    function showBoxes(radar) {
        removeOthers(boxes, radar.boxes);
        for (const b of radar.boxes) {
            if (!boxes.has(b.callsign)) boxes.set(b.callsign, newBox());
            const box = boxes.get(b.callsign);
            const content = JSON.stringify(
                [b.callsign, b.wake, b.altitude, b.trend, b.aircraft, b.distance, b.followed, radar.width]);
            if (content !== box.drawn) drawBox(box.mover.element, b, radar.width);
            box.drawn = content;
            box.mover.go(b);
        }
    }
    const NO_BOXES = { width: BOX_WIDTH, boxes: [] };

    function hide() {
        card.hide();
        showTags([]);
        showBoxes(NO_BOXES);
    }

    function onMessage(data) {
        const m = typeof data === "string" ? JSON.parse(data) : data;
        heardAt = Date.now();
        if (m.show) show(m);
        else card.hide();
        showTags(m.others || []);
        showBoxes(m.radar || NO_BOXES);
        label.classList.toggle("night", Boolean(m.night));
        for (const tag of [...tags.values(), ...boxes.values()])
            tag.mover.element.classList.toggle("night", Boolean(m.night));
    }

    // MSFS marks the window of a panel that isn't open.
    function isOpen() {
        return !ui.classList.contains("panelInvisible") && !ui.classList.contains("hide") &&
            window.innerWidth > 0 && window.innerHeight > 0;
    }

    function speak() {
        const open = isOpen();
        const size = { width: open ? window.innerWidth : 0, height: open ? window.innerHeight : 0 };
        bus.callSimConnect("SpyglassLabelPanel", JSON.stringify(size));
    }

    function connect() {
        if (typeof RegisterCommBusListener !== "function") return;
        bus = RegisterCommBusListener();
        bus.on("SpyglassLabel", onMessage);
    }

    function everySecond() {
        if (!bus) connect();
        if (bus) speak();
        if (Date.now() - heardAt > QUIET_MS) hide();
    }

    function frame(now) {
        card.frame(now);
        for (const tag of tags.values()) tag.mover.frame(now);
        for (const box of boxes.values()) box.mover.frame(now);
        window.requestAnimationFrame(frame);
    }

    window.addEventListener("resize", () => { if (bus) speak(); });
    window.requestAnimationFrame(frame);
    window.setInterval(everySecond, 1000);
    everySecond();
})();
