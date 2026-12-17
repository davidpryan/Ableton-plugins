'use strict';
const test = require('node:test');
const assert = require('node:assert');
const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { DOMParser, XMLSerializer } = require('@xmldom/xmldom');
const als = require('../src/als.js');
const { build } = require('./fixture.js');

const parse = (xml) => new DOMParser().parseFromString(xml, 'text/xml');
const roundTrip = (doc) => parse(als.serialize(doc, XMLSerializer));

test('reads a Live 12 set: tempo, key, tracks, groups, devices, plug-ins', () => {
  const r = als.inspect(parse(build()));
  assert.strictEqual(r.version.major, 12);
  assert.strictEqual(r.tempo, 92);
  assert.strictEqual(r.timeSignature.label, '4/4');
  assert.deepStrictEqual([r.key.root, r.key.scale], ['A', 'Minor']);
  assert.deepStrictEqual(r.stats.tracks, 6);
  assert.strictEqual(r.stats.returns, 2);
  const drums = r.tracks.find((t) => t.id === '11');
  assert.strictEqual(drums.groupName, 'Group');
  assert.strictEqual(drums.role, 'drums');
  assert.strictEqual(drums.sessionClips, 1);
  const keys = r.tracks.find((t) => t.name === 'Glass Keys');
  assert.strictEqual(keys.deviceCount, 3, 'rack plus its two nested devices');
  assert.deepStrictEqual(r.plugins.map((p) => p.name), ['Glass Keys', 'Limiter and Meters']);
  assert.strictEqual(r.main.volumeDb.toFixed(1), '1.6');
  assert.deepStrictEqual(r.scenes, ['Intro', '2']);
  assert.deepStrictEqual(r.locators, [{ time: 32, name: 'Drop' }]);
});

test('flags samples outside the project, hot faders, unused returns and default names', () => {
  const r = als.inspect(parse(build()));
  const msgs = r.issues.map((i) => i.msg).join('\n');
  assert.match(msgs, /1 sample lives outside the project folder/);
  assert.match(msgs, /Main fader is at \+1\.6 dB/);
  assert.match(msgs, /Lead Vox \(\+5\.1 dB\)|1 track fader is above \+3 dB/);
  assert.match(msgs, /1 return track gets no send/);
  assert.match(msgs, /default name/);
  assert.match(msgs, /switched off/);
});

test('checks samples against a dropped project folder', () => {
  const r = als.inspect(parse(build()), { projectDirName: 'Night Drive Project' });
  als.checkFiles(r, new Set(), new Map());
  const take = r.files.find((f) => f.fileName === 'take 3.wav');
  assert.strictEqual(take.status, 'missing');
  assert.match(r.issues.map((i) => i.msg).join('\n'), /missing from the project folder/);
  als.checkFiles(r, new Set(['Samples/Recorded/take 3.wav']), new Map());
  assert.strictEqual(take.status, 'found');
});

test('organiser colours by role, renames default tracks and keeps the file valid', () => {
  const doc = parse(build());
  const plan = als.planOrganise(als.inspect(doc));
  const byName = Object.fromEntries(plan.map((c) => [c.from.name, c]));
  assert.strictEqual(byName['3-Audio'].to.name, 'Amen Break');
  assert.strictEqual(byName['Lead Vox'].to.color, als.ROLE_BY_ID.vocals.color);
  assert.strictEqual(byName['Group'].to.color, als.ROLE_BY_ID.drums.color, 'group takes its children\'s role');
  assert.ok(!byName['5-MIDI'], 'nothing to go on, so left alone');
  als.applyOrganise(doc, plan);
  const after = als.inspect(roundTrip(doc));
  const vox = after.tracks.find((t) => t.name === 'Lead Vox');
  assert.strictEqual(vox.colorIndex, als.ROLE_BY_ID.vocals.color);
  assert.deepStrictEqual(vox.clipColors, [als.ROLE_BY_ID.vocals.color]);
  assert.ok(after.tracks.some((t) => t.name === 'Amen Break'));
  assert.deepStrictEqual(als.validate(doc), []);
});

test('template builder makes fresh tracks with unique ids and sets tempo, metre and markers', () => {
  const doc = parse(build());
  const spec = Object.assign({}, als.TEMPLATE_RECIPES.beat, { tempo: 140, sig: [6, 8] });
  als.buildTemplate(doc, spec);
  assert.deepStrictEqual(als.validate(doc), []);
  const r = als.inspect(roundTrip(doc));
  const content = r.tracks.filter((t) => t.kind !== 'return');
  assert.deepStrictEqual(content.map((t) => t.name), spec.tracks.map((t) => t.name));
  assert.ok(content.every((t) => t.sessionClips + t.arrangementClips === 0 && t.deviceCount === 0));
  assert.strictEqual(new Set(content.map((t) => t.id)).size, content.length);
  assert.deepStrictEqual(r.tracks.filter((t) => t.kind === 'return').map((t) => t.name), ['Reverb', 'Delay']);
  assert.strictEqual(r.tempo, 140);
  assert.strictEqual(r.timeSignature.label, '6/8');
  assert.strictEqual(r.locators[1].name, 'Hook');
  assert.strictEqual(r.locators[1].time, 8 * 3, 'bar 9 in 6/8 is 24 beats in');
  assert.strictEqual(content[0].colorIndex, als.ROLE_BY_ID.drums.color);
  // Automation that pointed at the old tracks is gone with them.
  assert.ok(!als.serialize(doc, XMLSerializer).includes('<PointeeId Value="110"'));
});

test('time signature codes round trip', () => {
  for (const [n, d] of [[4, 4], [3, 4], [6, 8], [7, 8], [5, 4], [12, 16], [2, 2]]) {
    assert.strictEqual(als.timeSigFromCode(als.timeSigCode(n, d)).label, `${n}/${d}`);
  }
  assert.strictEqual(als.timeSigFromCode(201).label, '4/4');
});

test('Live 10 colours map to and from the palette', () => {
  const { paletteFromV10Track, v10TrackFromPalette } = als._internal;
  for (let i = 0; i < 70; i++) assert.strictEqual(paletteFromV10Track(v10TrackFromPalette(i)), i);
});

// Real sets written by Live 9 and 10, fetched by CI from published npm packages
// (see the workflow). Skipped when they are not present.
const REAL = process.env.REAL_SETS_DIR;
const realSets = REAL && fs.existsSync(REAL) ? fs.readdirSync(REAL).filter((f) => f.endsWith('.als')).map((f) => path.join(REAL, f)) : [];

test('real Live sets: parse, report, and survive an unchanged round trip byte for byte', { skip: !realSets.length && 'no real sets found' }, () => {
  for (const f of realSets) {
    const xml = zlib.gunzipSync(fs.readFileSync(f)).toString('utf8');
    if (!/^<\?xml[^>]*>\s*<Ableton [^>]*Creator=/.test(xml)) continue;
    const doc = parse(xml);
    const r = als.inspect(doc);
    assert.ok(r.tracks.length > 0, f);
    assert.strictEqual(als.serialize(doc, XMLSerializer).trimEnd(), xml.trimEnd(), `${f} changed on a plain round trip`);
    if (r.version.major >= 10) {
      const d2 = parse(xml);
      als.applyOrganise(d2, als.planOrganise(als.inspect(d2)));
      assert.deepStrictEqual(als.validate(d2), [], f);
      const d3 = parse(xml);
      const kinds = new Set(r.tracks.map((t) => t.kind));
      const recipe = Object.assign({}, als.TEMPLATE_RECIPES.mixing);
      if (kinds.has('audio')) { als.buildTemplate(d3, recipe); assert.deepStrictEqual(als.validate(d3), [], f); }
    }
  }
});
