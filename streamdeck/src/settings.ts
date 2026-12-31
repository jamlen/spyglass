// The page the software shows under the deck for the key or dial selected in it, where the user chooses what it does.
import { actionIds, actions, dials, keys, PLUGIN } from './actions';

/** What the page offers for each action, on a key and on a dial: [setting, name, about]. */
const choices = Object.fromEntries(
  actionIds.map((id) => [
    `${PLUGIN}.${id}`,
    { Keypad: actions[id].keys.map((key) => [key, ...keys[key]]), Encoder: actions[id].dials.map((dial) => [dial, ...dials[dial]]) },
  ]),
);

// Runs in the page. The software calls the function by this name, Mirabox's too.
const SCRIPT = `
window.connectElgatoStreamDeckSocket = (port, uuid, event, info, actionInfo) => {
  const { action, payload } = JSON.parse(actionInfo);
  const offered = CHOICES[action][payload.controller === 'Encoder' ? 'Encoder' : 'Keypad'];
  const select = document.querySelector('select');
  const about = document.querySelector('p');
  const typed = document.querySelector('input');
  const settings = payload.settings || {};
  for (const [id, name] of offered) select.add(new Option(name, id));
  select.value = (offered.find(([id]) => id === settings.does) || offered[0])[0];
  typed.value = settings.filter || '';
  const show = () => {
    about.textContent = offered.find(([id]) => id === select.value)[2];
    typed.parentElement.hidden = select.value !== 'matching';
  };
  show();
  document.querySelector('label').hidden = offered.length < 2;
  const socket = new WebSocket('ws://127.0.0.1:' + port);
  socket.onopen = () => socket.send(JSON.stringify({ event, uuid }));
  const save = () => socket.send(JSON.stringify({ event: 'setSettings', action, context: uuid, payload: settings }));
  select.onchange = () => {
    settings.does = select.value;
    show();
    save();
  };
  typed.oninput = () => {
    settings.filter = typed.value;
    save();
  };
};`;

export const settingsPage = (): string => `<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Spyglass</title>
<style>
  body { margin: 8px 12px; background: #2d2d2d; color: #d8d8d8; font: 12px system-ui, sans-serif; }
  label { display: flex; align-items: center; gap: 12px; margin-bottom: 8px; }
  span { width: 72px; }
  label[hidden] { display: none; }
  select, input { box-sizing: border-box; flex: 1; max-width: 240px; padding: 5px; border: 0; background: #3d3d3d; color: inherit; font: inherit; }
  p { max-width: 320px; line-height: 1.4; }
</style>
<label><span>What it does</span><select></select></label>
<label hidden><span>Callsigns</span><input placeholder="VCP, or VCP, BAW" spellcheck="false"></label>
<p></p>
<script>
const CHOICES = ${JSON.stringify(choices)};${SCRIPT}
</script>
</html>
`;
