// Draws the cameras over VATSIM Radar's map (ADR 0014 rule 12), where map.ts says they are on the screen.
import type { AskMarks, ToOverlay } from './messages';
import { ASK, PLACED, askFor, shapes, type Marks, type Placed, type Shape } from './marks';

const SVG = 'http://www.w3.org/2000/svg';
const COLOUR = { camera: '#ffaa00', view: '#96b4c8', active: '#3ce678' } as const;
const SIZE = { camera: 5, view: 3, active: 5 } as const;

let marks: Marks | null = null;
let layer: SVGSVGElement | null = null;

function make(name: string, attributes: Record<string, string | number>): SVGElement {
  const element = document.createElementNS(SVG, name);
  for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, String(value));
  return element;
}

function drawn({ kind, at: [x, y], to: [x2, y2], toAircraft, text }: Shape): SVGElement[] {
  const colour = COLOUR[kind];
  const size = SIZE[kind];
  const line = { x1: x, y1: y, x2, y2 };
  const dots: Record<string, string> = toAircraft ? { 'stroke-dasharray': '2 4' } : {};
  const outline = { stroke: '#000', 'stroke-opacity': 0.55, 'stroke-width': 3.5, fill: 'none' };
  const pen = { stroke: colour, 'stroke-width': kind === 'view' ? 1.25 : 2, fill: kind === 'active' ? colour : 'none' };
  const body = (look: Record<string, string | number>): SVGElement =>
    kind === 'camera'
      ? make('circle', { cx: x, cy: y, r: size, ...look })
      : make('rect', { x: x - size, y: y - size, width: 2 * size, height: 2 * size, ...look });
  const out = [make('line', { ...line, ...outline, ...dots }), body(outline), make('line', { ...line, ...pen, ...dots }), body(pen)];
  if (text) {
    const words = make('text', {
      x: x + size + 4,
      y: y - size - 2,
      fill: colour,
      stroke: '#000',
      'stroke-opacity': 0.7,
      'stroke-width': 3,
      'paint-order': 'stroke',
      'font-size': 12,
      'font-family': 'system-ui, sans-serif',
    });
    words.textContent = text;
    out.push(words);
  }
  return out;
}

// Over the map's own layers, but under its controls and popups. It takes no clicks.
function layerIn(viewport: Element): SVGSVGElement {
  if (!layer) {
    layer = document.createElementNS(SVG, 'svg');
    layer.id = 'spyglass-cameras';
    layer.style.cssText = 'position:absolute;inset:0;width:100%;height:100%;pointer-events:none;overflow:hidden';
  }
  const before = viewport.querySelector(':scope > [class*="ol-overlaycontainer"]');
  if (layer.parentElement !== viewport) viewport.insertBefore(layer, before);
  return layer;
}

function clear(): void {
  layer?.remove();
  layer = null;
}

document.addEventListener(PLACED, (event) => {
  // After the extension is reloaded or removed, this copy's marks are old.
  if (!chrome.runtime?.id) return clear();
  if (!marks || !(event.target instanceof Element)) return;
  const placed = JSON.parse((event as CustomEvent<string>).detail) as Placed;
  layerIn(event.target).replaceChildren(...shapes(marks, placed).flatMap(drawn));
});

function show(now: Marks | null): void {
  marks = now;
  const ask = askFor(marks);
  if (!ask) clear();
  document.dispatchEvent(new CustomEvent(ASK, { detail: JSON.stringify(ask) }));
}

chrome.runtime.onMessage.addListener((message: ToOverlay, _sender, answer) => {
  if (message.kind !== 'marks') return;
  show(message.marks);
  answer(true);
});
chrome.runtime
  .sendMessage<AskMarks, Marks | null>({ kind: 'marks?' })
  .then(show, (error: unknown) => console.error("[EXT-MARKS] can't reach the extension:", error));
