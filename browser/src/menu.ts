// The toolbar button's menu (ADR 0014 rule 11). It shows what Spyglass says, and sends it what the user chooses.
import type { BrowserSavedView, BrowserStatus } from '../../protocol/generated/browser/messages';
import type { Choice } from './connection';
import { MENU, type FromMenu, type MenuState } from './messages';
import { keyOf, listViews, toSave, viewOf } from './views';

function get<T extends Element>(selector: string): T {
  const element = document.querySelector<T>(selector);
  if (!element) throw new Error(`[EXT-MENU] no ${selector} in the menu`);
  return element;
}

const line = get<HTMLElement>('#line');
const follow = get<HTMLInputElement>('#follow');
const controls = get<HTMLFieldSetElement>('#controls');
const camera = get<HTMLElement>('#camera');
const hold = get<HTMLButtonElement>('#hold');
const position = get<HTMLSelectElement>('#position');
const icao = get<HTMLInputElement>('#icao');
const viewName = get<HTMLInputElement>('#name');
const saveButton = get<HTMLButtonElement>('#save button');
const labelNote = get<HTMLElement>('#label-note');
const answer = get<HTMLElement>('#answer');

const CAMERA = {
  free: { text: 'Not held', button: 'Acquire' },
  asking: { text: 'Asking the sim', button: 'Cancel' },
  held: { text: 'Held', button: 'Release' },
} as const;

let status: BrowserStatus | null = null;
let listed = '';
let icaoTyped = false;
// Only what is said after the user chose something here is an answer to it.
let asked = false;

const port = chrome.runtime.connect({ name: MENU });
const send = (message: FromMenu): void => port.postMessage(message);

function choose(choice: Choice): void {
  asked = true;
  say(null);
  send({ kind: 'choose', choice });
}

function say(text: string | null): void {
  answer.textContent = text;
  answer.hidden = !text;
}

function show(state: MenuState): void {
  follow.checked = state.following;
  line.textContent = state.line;
  line.classList.toggle('good', state.tracking);
  status = state.status;
  controls.disabled = !status;
  if (!status) return;
  camera.textContent = CAMERA[status.camera].text;
  hold.textContent = CAMERA[status.camera].button;
  showPositions(status);
  check('autoZoom', status.autoZoom);
  check('label', status.label);
  labelNote.textContent = status.labelNote && status.labelNote.charAt(0).toUpperCase() + status.labelNote.slice(1);
  labelNote.hidden = !status.labelNote;
  if (!icaoTyped) icao.value = status.airport ?? '';
  showSaveButton();
  if (asked) say(status.answer);
}

function check(name: string, value: string): void {
  get<HTMLInputElement>(`input[name="${name}"][value="${value}"]`).checked = true;
}

function showPositions(now: BrowserStatus): void {
  // Rebuilt only when it changed, as that closes the list if the user has it open.
  const { airport, here, others } = listViews(now);
  const wanted = JSON.stringify([airport, here, others, now.at]);
  if (wanted === listed) return;
  listed = wanted;
  const prompt = new Option(now.views.length ? 'Choose a saved position' : 'No saved positions yet', '');
  prompt.disabled = true;
  position.replaceChildren(
    prompt,
    ...(airport ? [group(`Current airport: ${airport}`, here)] : []),
    ...(airport && others.length ? [group('Other airports, nearest first', others)] : others.map(option)),
  );
  position.value = now.at ? keyOf(now.at) : '';
}

const option = (view: BrowserSavedView): HTMLOptionElement => new Option(keyOf(view));

function group(label: string, views: BrowserSavedView[]): HTMLOptGroupElement {
  const element = document.createElement('optgroup');
  element.label = label;
  element.append(...views.map(option));
  return element;
}

function showSaveButton(): void {
  const view = toSave(icao.value, viewName.value);
  const exists = typeof view !== 'string' && status?.views.some((saved) => keyOf(saved) === keyOf(view));
  saveButton.textContent = exists ? 'Replace' : 'Save';
}

port.onMessage.addListener(show);
follow.addEventListener('change', () => send({ kind: 'follow', on: follow.checked }));
hold.addEventListener('click', () => choose({ hold: status?.camera === 'free' }));
position.addEventListener('change', () => {
  icaoTyped = false;
  choose({ load: viewOf(position.value) });
});
for (const input of document.querySelectorAll<HTMLInputElement>('input[name="autoZoom"]'))
  input.addEventListener('change', () => choose({ autoZoom: input.value as BrowserStatus['autoZoom'] }));
for (const input of document.querySelectorAll<HTMLInputElement>('input[name="label"]'))
  input.addEventListener('change', () => choose({ label: input.value as BrowserStatus['label'] }));
icao.addEventListener('input', () => {
  icaoTyped = true;
  showSaveButton();
});
viewName.addEventListener('input', showSaveButton);
get('#save').addEventListener('submit', (event) => {
  event.preventDefault();
  const view = toSave(icao.value, viewName.value);
  if (typeof view === 'string') {
    asked = false;
    return say(view);
  }
  icaoTyped = false;
  choose({ save: view });
  viewName.value = '';
  showSaveButton();
});
get('#settings').addEventListener('click', () => {
  void chrome.runtime.openOptionsPage();
  window.close();
});
