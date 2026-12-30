import assert from 'node:assert/strict';
import { test } from 'node:test';
import { strFromU8, unzipSync } from 'fflate';
import { dials, keys, PLUGIN } from '../src/actions';
import { layouts } from '../src/layouts';
import { deckFiles, dockFiles, pageFolder } from '../src/package';

const ICON = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><rect width="10" height="10"/></svg>';
const read = (file: string | Uint8Array | undefined) => JSON.parse(file as string);

test('every image and profile a manifest names is there', () => {
  const deck = deckFiles('1.2.3', ICON);
  const manifest = read(deck['manifest.json']);
  assert.equal(manifest.Actions.length, Object.keys(keys).length + Object.keys(dials).length);
  for (const action of manifest.Actions) {
    assert.ok(`${action.Icon}.svg` in deck, action.Icon);
    assert.ok(`${action.States[0].Image}.svg` in deck, action.States[0].Image);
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
    const placed = page.Controllers.flatMap((c: { Actions: Record<string, { UUID: string }> }) => Object.values(c.Actions));
    assert.equal(placed.length, layout.keys.flat().length + (layout.dials?.length ?? 0));
    for (const action of placed) assert.ok(action.UUID.startsWith(`${PLUGIN}.`));
  }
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
