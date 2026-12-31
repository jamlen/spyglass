import assert from 'node:assert/strict';
import { test } from 'node:test';
import { strFromU8, unzipSync } from 'fflate';
import { actionIds, actionOf, actions, dialOf, dials, keyOf, keys, PLUGIN, TILE, type KeyId } from '../src/actions';
import { layouts, tileLayouts } from '../src/layouts';
import { deckFiles, dockFiles, pageFolder } from '../src/package';

const ICON = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><rect width="10" height="10"/></svg>';
const read = (file: string | Uint8Array | undefined) => JSON.parse(file as string);

test('every image and profile a manifest names is there', () => {
  const deck = deckFiles('1.2.3', ICON);
  const manifest = read(deck['manifest.json']);
  const listed = manifest.Actions.filter((a: { VisibleInActionsList?: boolean }) => a.VisibleInActionsList !== false);
  assert.equal(listed.length, actionIds.length);
  for (const action of manifest.Actions) assert.ok(`${action.States[0].Image}.svg` in deck && `${action.Icon}.svg` in deck, action.Name);
  for (const action of listed) {
    assert.ok(action.PropertyInspectorPath in deck);
  }
  for (const profile of manifest.Profiles) assert.ok(`${profile.Name}.streamDeckProfile` in deck, profile.Name);

  const dock = dockFiles('1.2.3', ICON);
  for (const action of read(dock['manifest.json']).Actions) assert.ok(action.Icon in dock, action.Icon);
});

test("each profile is for its device, with the plugin's own actions", () => {
  const files = deckFiles('1.2.3', ICON);
  for (const layout of layouts) {
    const inside = Object.entries(unzipSync(files[`profiles/${layout.file}.streamDeckProfile`] as Uint8Array));
    const top = JSON.parse(strFromU8(inside.find(([path]) => path.split('/').length === 2)![1]));
    assert.equal(top.Device.Model, layout.model);
    const page = JSON.parse(strFromU8(inside.find(([path]) => path.includes(pageFolder(top.Pages.Current)))![1]));
    const placed = page.Controllers.flatMap((c: { Actions: Record<string, { UUID: string; Settings: { does: string } }> }) => Object.values(c.Actions));
    assert.equal(placed.length, layout.keys.flat().length + (layout.dials?.length ?? 0));
    const wanted = [...layout.keys.flat(), ...(layout.dials ?? [])];
    placed.forEach((action: { UUID: string; Settings: { does: string } }, i: number) => {
      assert.equal(action.Settings.does, wanted[i]);
      assert.equal(action.UUID, `${PLUGIN}.${actionOf(wanted[i]! as KeyId)}`);
    });
  }
});

test('no two actions have the same picture, and none is black', () => {
  const deck = deckFiles('1.2.3', ICON);
  const faces = actionIds.map((id) => deck[`imgs/keys/${id}.svg`] as string);
  assert.equal(new Set(faces).size, actionIds.length);
  for (const face of faces) assert.ok(!face.includes('#000000'));
});

test('each key and dial is one choice of one action', () => {
  const all = <T>(lists: readonly (readonly T[])[]) => lists.flat().sort();
  assert.deepEqual(all<string>(actionIds.map((id) => actions[id].keys)), Object.keys(keys).sort());
  assert.deepEqual(all<string>(actionIds.map((id) => actions[id].dials)), Object.keys(dials).sort());
  assert.equal(keyOf('camera', { does: 'left' }), 'left');
  assert.equal(keyOf('camera', {}), 'camera');
  assert.equal(keyOf('camera', { does: 'zoom-in' }), 'camera');
  assert.equal(dialOf('camera', { does: 'dial-tilt' }), 'dial-tilt');
});

test('the layouts fill each device', () => {
  const size = (file: string) => {
    const { keys: rows, dials: turned } = layouts.find((l) => l.file === file)!;
    return [rows[0]!.length, rows.length, turned?.length ?? 0];
  };
  assert.deepEqual(size('Spyglass XL'), [8, 4, 0]);
  assert.deepEqual(size('Spyglass Plus XL'), [9, 4, 6]);
  assert.deepEqual(size('Spyglass Plus'), [4, 2, 4]);
  for (const { keys: rows } of layouts) assert.equal(new Set(rows.map((row) => row.length)).size, 1);
});

test('the profiles of tiles have a tile on every key, and are for the devices with room for a page', () => {
  assert.deepEqual(tileLayouts.map((l) => l.type), layouts.filter((l) => l.type !== 5).map((l) => l.type));
  for (const tiled of tileLayouts) {
    assert.ok(tiled.keys.flat().every((key) => key === TILE));
    assert.deepEqual(tiled.keys.map((row) => row.length), layouts.find((l) => l.type === tiled.type)!.keys.map((row) => row.length));
    const files = Object.values(unzipSync(deckFiles('1.2.3', ICON)[`profiles/${tiled.file}.streamDeckProfile`] as Uint8Array)).map((f) => strFromU8(f));
    assert.equal(files.join('').split(`"${PLUGIN}.${TILE}"`).length - 1, tiled.keys.flat().length);
  }
});
