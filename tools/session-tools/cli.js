#!/usr/bin/env node
/*
 * Session Tools on the command line.
 *
 *   session-tools report   <set.als | folder> [--json] [--csv out.csv]
 *   session-tools organise <set.als> [--no-rename] [--no-clips] [--keep-colors] [--dry-run]
 *   session-tools loudness <files or folders...> [--target spotify|apple|club|soundcloud|podcast|broadcast|premaster] [--mix name]
 *   session-tools template <base.als> --recipe beat|band|electronic|songwriting|mixing|podcast [--tempo 128] [--out file.als]
 *
 * Edits always write a new file next to the original; the original is never changed.
 */
'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');
const { DOMParser, XMLSerializer } = require('@xmldom/xmldom');
const als = require('./src/als.js');
const loud = require('./src/loudness.js');

function readSet(file) {
  const raw = fs.readFileSync(file);
  const xml = (als.isGzip(raw) ? zlib.gunzipSync(raw) : raw).toString('utf8');
  const doc = new DOMParser().parseFromString(xml, 'text/xml');
  if (!doc || !doc.documentElement || doc.documentElement.nodeName !== 'Ableton') throw new Error(`${file} is not a Live Set.`);
  return doc;
}

function writeSet(doc, file) {
  const xml = als.serialize(doc, XMLSerializer);
  fs.writeFileSync(file, zlib.gzipSync(Buffer.from(xml, 'utf8')));
}

function walk(dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    if (e.name.startsWith('.')) continue;
    const p = path.join(dir, e.name);
    if (e.isDirectory()) { if (e.name !== 'Backup') walk(p, out); } else out.push(p);
  }
  return out;
}

function uniquePath(p) {
  if (!fs.existsSync(p)) return p;
  const { dir, name, ext } = path.parse(p);
  for (let i = 2; ; i++) { const q = path.join(dir, `${name} ${i}${ext}`); if (!fs.existsSync(q)) return q; }
}

const fmtDb = (v, d = 1) => (Number.isFinite(v) ? v.toFixed(d) : '-inf');

function reportSet(file) {
  const doc = readSet(file);
  const dir = path.dirname(file);
  const report = als.inspect(doc, { projectDirName: path.basename(dir) });
  const rel = new Set(), names = new Map();
  for (const f of walk(dir)) { const r = path.relative(dir, f).split(path.sep).join('/'); rel.add(r); names.set(path.basename(f).toLowerCase(), r); }
  als.checkFiles(report, rel, names);
  report.file = file;
  return report;
}

function printReport(r) {
  const s = r.stats;
  console.log(`\n${r.file}`);
  console.log(`  ${r.version.creator} | ${r.tempo} BPM ${r.timeSignature ? r.timeSignature.label : ''}${r.key ? ` | key ${r.key.root} ${r.key.scale}` : ''}`);
  console.log(`  ${s.tracks} tracks (${s.midi} MIDI, ${s.audio} audio, ${s.groups} groups), ${s.returns} returns, ${s.clips} clips, ${s.devices} devices, ${s.files} samples`);
  console.log('\n  Tracks');
  for (const t of r.tracks) {
    const grp = t.groupName ? `  [in ${t.groupName}]` : '';
    console.log(`    ${t.kind.padEnd(6)} ${t.name.padEnd(24)} ${fmtDb(t.volumeDb).padStart(6)} dB  ${String(t.deviceCount).padStart(2)} dev  ${String(t.sessionClips + t.arrangementClips).padStart(3)} clips  ${t.role ? als.ROLE_BY_ID[t.role].label : ''}${grp}`);
  }
  if (r.plugins.length) {
    console.log('\n  Plug-ins');
    for (const p of r.plugins) console.log(`    ${p.name} (${p.format}) x${p.count}: ${p.tracks.join(', ')}`);
  }
  console.log('\n  Checks');
  if (!r.issues.length) console.log('    Nothing to flag.');
  for (const i of r.issues) {
    console.log(`    [${i.level}] ${i.msg}`);
    for (const it of i.items.slice(0, 8)) console.log(`        ${it}`);
    if (i.items.length > 8) console.log(`        and ${i.items.length - 8} more`);
  }
}

function csvRow(cells) { return cells.map((c) => `"${String(c == null ? '' : c).replace(/"/g, '""')}"`).join(','); }

function cmdReport(args) {
  const targets = args.filter((a) => !a.startsWith('--'));
  const files = [];
  for (const t of targets) {
    if (fs.statSync(t).isDirectory()) files.push(...walk(t).filter((f) => f.endsWith('.als')));
    else files.push(t);
  }
  const reports = [];
  for (const f of files) {
    try { reports.push(reportSet(f)); } catch (e) { console.error(`${f}: ${e.message}`); }
  }
  if (args.includes('--json')) { console.log(JSON.stringify(reports, (k, v) => (v === -Infinity ? null : v), 2)); return; }
  const ci = args.indexOf('--csv');
  if (ci >= 0) {
    const rows = [csvRow(['Set', 'Live', 'Tempo', 'Time sig', 'Tracks', 'MIDI', 'Audio', 'Returns', 'Clips', 'Plug-ins', 'Samples outside project', 'Missing samples', 'Warnings'])];
    for (const r of reports) {
      rows.push(csvRow([r.file, r.version.creator, r.tempo, r.timeSignature && r.timeSignature.label, r.stats.tracks, r.stats.midi, r.stats.audio, r.stats.returns, r.stats.clips,
        r.plugins.map((p) => p.name).join('; '), r.files.filter((f) => f.location === 'external').length, r.files.filter((f) => f.status === 'missing').length,
        r.issues.filter((i) => i.level !== 'info').length]));
    }
    fs.writeFileSync(args[ci + 1], rows.join('\n') + '\n');
    console.log(`Wrote ${args[ci + 1]} (${reports.length} sets).`);
  }
  for (const r of reports) printReport(r);
}

function cmdOrganise(args) {
  const file = args.find((a) => !a.startsWith('--'));
  const doc = readSet(file);
  if (als.version(doc).major && als.version(doc).major < 10) throw new Error('The organiser writes Live 10, 11 and 12 sets. Re-save this set in a newer Live first.');
  const report = als.inspect(doc);
  const plan = als.planOrganise(report, { renameDefaults: !args.includes('--no-rename'), colorClips: !args.includes('--no-clips'), keepExistingColors: args.includes('--keep-colors') });
  if (!plan.length) { console.log('Nothing to change: the set is already tidy.'); return; }
  for (const c of plan) {
    const bits = [];
    if (c.to.name != null) bits.push(`rename to "${c.to.name}"`);
    if (c.to.color != null) bits.push(`colour ${als.PALETTE[c.to.color]} (${als.ROLE_BY_ID[c.role] ? als.ROLE_BY_ID[c.role].label : ''})`);
    if (c.to.clipColor != null) bits.push('match clip colours');
    console.log(`  ${c.from.name}: ${bits.join(', ')}`);
  }
  if (args.includes('--dry-run')) return;
  als.applyOrganise(doc, plan);
  const problems = als.validate(doc);
  if (problems.length) throw new Error('Refusing to save: ' + problems.join(' '));
  const out = uniquePath(file.replace(/\.als$/i, '') + ' (organised).als');
  writeSet(doc, out);
  console.log(`Saved ${out}`);
}

function cmdLoudness(args) {
  const ti = args.indexOf('--target'), mi = args.indexOf('--mix');
  const target = ti >= 0 ? args[ti + 1] : 'spotify';
  const skip = new Set([ti, ti + 1, mi, mi + 1].filter((i) => i >= 0));
  const inputs = args.filter((a, i) => !skip.has(i) && !a.startsWith('--'));
  const files = [];
  for (const t of inputs) {
    if (fs.statSync(t).isDirectory()) files.push(...walk(t).filter((f) => /\.(wav|aiff?|aifc)$/i.test(f)));
    else files.push(t);
  }
  const results = files.map((f) => {
    try {
      const audio = loud.decode(fs.readFileSync(f));
      if (!audio) throw new Error('not a WAV or AIFF file');
      return { name: path.basename(f), metrics: loud.analyse(audio) };
    } catch (e) { return { name: path.basename(f), error: e.message }; }
  });
  console.log(`\n  ${'File'.padEnd(32)} ${'LUFS-I'.padStart(7)} ${'LRA'.padStart(5)} ${'Max S'.padStart(6)} ${'dBTP'.padStart(6)} ${'PLR'.padStart(5)}  Corr`);
  for (const r of results) {
    if (r.error) { console.log(`  ${r.name.padEnd(32)} ${r.error}`); continue; }
    const m = r.metrics;
    console.log(`  ${r.name.slice(0, 32).padEnd(32)} ${fmtDb(m.integrated).padStart(7)} ${m.range.toFixed(1).padStart(5)} ${fmtDb(m.shortTermMax).padStart(6)} ${fmtDb(m.truePeak).padStart(6)} ${(m.plr == null ? '' : m.plr.toFixed(1)).padStart(5)}  ${m.correlation == null ? 'mono' : m.correlation.toFixed(2)}`);
  }
  const a = loud.assess(results, target, mi >= 0 ? args[mi + 1] : null);
  console.log(`\n  Target: ${a.target.label}${a.target.lufs != null ? ` (${a.target.lufs} LUFS, ${a.target.tp} dBTP)` : ` (peaks under ${a.target.tp} dBTP)`}`);
  if (a.mix) console.log(`  Mixdown: ${a.mix}${a.gain != null ? `, gain to target ${a.gain >= 0 ? '+' : ''}${a.gain.toFixed(1)} dB` : ''}`);
  for (const n of a.notes) console.log(`  [${n.level}] ${n.msg}`);
  if (a.balance.length) {
    console.log('\n  Stem balance');
    for (const b of a.balance) console.log(`    ${b.name.slice(0, 30).padEnd(30)} ${fmtDb(b.lufs).padStart(7)} LUFS  ${'#'.repeat(Math.round(b.share * 40))}`);
  }
}

function cmdTemplate(args) {
  const file = args.find((a) => !a.startsWith('--') && /\.als$/i.test(a));
  const get = (k) => { const i = args.indexOf(k); return i >= 0 ? args[i + 1] : null; };
  const recipe = als.TEMPLATE_RECIPES[get('--recipe') || 'beat'];
  if (!recipe) throw new Error('Unknown recipe. Use one of: ' + Object.keys(als.TEMPLATE_RECIPES).join(', '));
  const doc = readSet(file);
  const spec = Object.assign({}, recipe, { tempo: +(get('--tempo') || recipe.tempo) });
  const res = als.buildTemplate(doc, spec);
  const problems = als.validate(doc);
  if (problems.length) throw new Error('Refusing to save: ' + problems.join(' '));
  const out = uniquePath(get('--out') || path.join(path.dirname(file), `${recipe.label} Template.als`));
  writeSet(doc, out);
  console.log(`Saved ${out}: ${res.tracks} tracks, ${res.returnCount} returns.`);
}

function main() {
  const [cmd, ...args] = process.argv.slice(2);
  const cmds = { report: cmdReport, organise: cmdOrganise, organize: cmdOrganise, loudness: cmdLoudness, template: cmdTemplate };
  if (!cmds[cmd]) {
    console.log(fs.readFileSync(__filename, 'utf8').split('\n').slice(2, 11).map((l) => l.replace(/^ \*\s?/, '')).join('\n'));
    process.exit(cmd ? 1 : 0);
  }
  try { cmds[cmd](args); } catch (e) { console.error(e.message); process.exit(1); }
}

if (require.main === module) main();
module.exports = { readSet, writeSet };
