/* Session Tools: browser front end. Uses SessionTools.als and SessionTools.loudness. */
{
  const ST = window.SessionTools;
  const A = ST.als, L = ST.loudness;
  const $ = (id) => document.getElementById(id);
  const esc = (s) => String(s == null ? '' : s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const fmt = (v, d = 1) => (Number.isFinite(v) ? v.toFixed(d) : '-inf');
  const sign = (v, d = 1) => (Number.isFinite(v) ? (v > 0 ? '+' : '') + v.toFixed(d) : '-inf');
  const plural = (n, w) => `${n} ${w}${n === 1 ? '' : 's'}`;

  // ------------------------------------------------------------ files in and out
  async function gunzip(u8) {
    const s = new Blob([u8]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Uint8Array(await new Response(s).arrayBuffer());
  }
  async function gzip(u8) {
    const s = new Blob([u8]).stream().pipeThrough(new CompressionStream('gzip'));
    return new Uint8Array(await new Response(s).arrayBuffer());
  }
  async function readSetText(file) {
    let u8 = new Uint8Array(await file.arrayBuffer());
    if (A.isGzip(u8)) u8 = await gunzip(u8);
    return new TextDecoder().decode(u8);
  }
  function parseXml(text) {
    const doc = new DOMParser().parseFromString(text, 'text/xml');
    if (doc.getElementsByTagName('parsererror').length || doc.documentElement.nodeName !== 'Ableton') throw new Error('Not a Live Set.');
    return doc;
  }

  // Minimal store-only zip, used where the viewer only accepts common file types.
  const crcTable = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
  function crc32(u8) { let c = 0xffffffff; for (let i = 0; i < u8.length; i++) c = crcTable[(c ^ u8[i]) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }
  function zip(name, data) {
    const nm = new TextEncoder().encode(name), crc = crc32(data);
    const loc = new DataView(new ArrayBuffer(30)), cen = new DataView(new ArrayBuffer(46)), end = new DataView(new ArrayBuffer(22));
    [[loc, 0, 0x04034b50]].forEach(([v, o, x]) => v.setUint32(o, x, true));
    loc.setUint16(4, 20, true); loc.setUint16(6, 0x800, true); loc.setUint32(14, crc, true); loc.setUint32(18, data.length, true); loc.setUint32(22, data.length, true); loc.setUint16(26, nm.length, true);
    cen.setUint32(0, 0x02014b50, true); cen.setUint16(4, 20, true); cen.setUint16(6, 20, true); cen.setUint16(8, 0x800, true); cen.setUint32(16, crc, true); cen.setUint32(20, data.length, true); cen.setUint32(24, data.length, true); cen.setUint16(28, nm.length, true);
    const cenOff = 30 + nm.length + data.length;
    end.setUint32(0, 0x06054b50, true); end.setUint16(8, 1, true); end.setUint16(10, 1, true); end.setUint32(12, 46 + nm.length, true); end.setUint32(16, cenOff, true);
    return new Blob([loc.buffer, nm, data, cen.buffer, nm, end.buffer]);
  }

  // In the Claude viewer, files go through its downloads prompt (which takes .zip but
  // not .als); opened as a local file, the browser downloads the .als directly.
  async function saveFile(name, data, statusEl) {
    const say = (t) => { if (statusEl) statusEl.textContent = t; };
    let dl = null;
    if (window.claude && window.claude.use) { try { dl = await window.claude.use('downloads'); } catch (e) { dl = null; } }
    if (dl) {
      const ok = /\.(csv|txt|json|zip)$/i.test(name);
      const fname = ok ? name : name + '.zip';
      const payload = ok ? new Blob([data]) : zip(name, data instanceof Uint8Array ? data : new TextEncoder().encode(data));
      try { await dl.save({ filename: fname, data: payload }); say(ok ? `Saved ${name}.` : `Saved ${fname}. Unzip it to get ${name}.`); }
      catch (e) { say(e && e.code === 'declined' ? 'Save cancelled.' : `Could not save here (${e && e.code ? e.code : 'unavailable'}). Open session-tools.html from the repository to save directly.`); }
      return;
    }
    if (window.claude) { say('Saving is not available in this view. Open the page in claude.ai, or session-tools.html from the repository.'); return; }
    const url = URL.createObjectURL(new Blob([data]));
    const a = document.createElement('a'); a.href = url; a.download = name; document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 2000);
    say(`Saved ${name} to your downloads.`);
  }

  // Dropped items, including folders, as [{ file, path }].
  async function dropped(e) {
    const out = [];
    const items = e.dataTransfer.items ? Array.from(e.dataTransfer.items).map((i) => i.webkitGetAsEntry && i.webkitGetAsEntry()).filter(Boolean) : [];
    if (!items.length) return Array.from(e.dataTransfer.files).map((f) => ({ file: f, path: f.name }));
    const walk = async (entry, prefix) => {
      if (entry.isFile) { const f = await new Promise((res, rej) => entry.file(res, rej)); out.push({ file: f, path: prefix + f.name }); return; }
      if (entry.name.startsWith('.')) return;
      const reader = entry.createReader();
      let batch;
      do { batch = await new Promise((res, rej) => reader.readEntries(res, rej)); for (const c of batch) await walk(c, prefix + entry.name + '/'); } while (batch.length);
    };
    for (const it of items) await walk(it, '');
    return out;
  }
  const picked = (input) => Array.from(input.files).map((f) => ({ file: f, path: f.webkitRelativePath || f.name }));

  function dropZone(id, onFiles) {
    const z = $(id);
    z.addEventListener('dragover', (e) => { e.preventDefault(); z.classList.add('over'); });
    z.addEventListener('dragleave', () => z.classList.remove('over'));
    z.addEventListener('drop', async (e) => { e.preventDefault(); z.classList.remove('over'); onFiles(await dropped(e)); });
  }

  // ------------------------------------------------------------ tabs
  const TABS = ['sets', 'loudness', 'templates'];
  function route() {
    const h = location.hash.slice(1);
    const cur = TABS.includes(h) ? h : 'sets';
    for (const t of TABS) { $(t).hidden = t !== cur; const a = $('tab-' + t); if (t === cur) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current'); }
  }
  addEventListener('hashchange', route);

  // ------------------------------------------------------------ sets
  const S = { sets: [], sel: 0, filter: '', opts: { colorTracks: true, colorClips: true, renameDefaults: true, keepExistingColors: false }, off: new Set(), example: true };

  async function loadSets(entries) {
    const als = entries.filter((e) => /\.als$/i.test(e.path) && !/(^|\/)Backup\//.test(e.path));
    if (!als.length) { $('setView').innerHTML = '<div class="panel">No Live Sets in what you dropped. Backups in Backup folders are skipped.</div>'; return; }
    if (S.example) { S.sets = []; S.example = false; }
    $('library').innerHTML = `<div class="panel">Reading ${plural(als.length, 'set')}...</div>`;
    for (const e of als) {
      const dir = e.path.includes('/') ? e.path.slice(0, e.path.lastIndexOf('/') + 1) : null;
      const entry = { name: e.path.split('/').pop(), path: e.path, text: null, report: null, error: null };
      try {
        entry.text = await readSetText(e.file);
        entry.report = A.inspect(parseXml(entry.text), { projectDirName: dir ? dir.split('/').slice(-2, -1)[0] : '' });
        if (dir) {
          const rel = new Set(), names = new Map();
          for (const x of entries) if (x.path.startsWith(dir)) { const r = x.path.slice(dir.length); rel.add(r); names.set(x.path.split('/').pop().toLowerCase(), r); }
          A.checkFiles(entry.report, rel, names);
          entry.checkedFolder = true;
        }
      } catch (err) { entry.error = err.message; }
      S.sets.push(entry);
    }
    S.sel = S.sets.length - als.length;
    S.off = new Set();
    renderSets();
  }

  function setMatches(s, q) {
    if (!q) return true;
    q = q.toLowerCase();
    if (s.name.toLowerCase().includes(q)) return true;
    const r = s.report;
    return !!r && (r.plugins.some((p) => p.name.toLowerCase().includes(q)) || r.files.some((f) => f.fileName.toLowerCase().includes(q)) || r.tracks.some((t) => t.name.toLowerCase().includes(q)));
  }

  function renderLibrary() {
    if (S.sets.length < 2) { $('library').innerHTML = ''; return; }
    const rows = S.sets.map((s, i) => {
      if (!setMatches(s, S.filter)) return '';
      const r = s.report;
      if (!r) return `<tr data-i="${i}" class="${i === S.sel ? 'sel' : ''}"><td>${esc(s.path)}</td><td colspan="5">${esc(s.error)}</td></tr>`;
      const warn = r.issues.filter((x) => x.level !== 'info').length;
      return `<tr data-i="${i}" class="${i === S.sel ? 'sel' : ''}"><td>${esc(s.path)}</td><td>${esc(r.version.creator.replace('Ableton ', ''))}</td><td class="n">${fmt(r.tempo, 0)}</td><td class="n">${r.stats.tracks}</td><td>${esc(r.plugins.map((p) => p.name).join(', '))}</td><td>${warn ? `<span class="tag warn">${plural(warn, 'warning')}</span>` : '<span class="tag ok">OK</span>'}</td></tr>`;
    }).join('');
    $('library').innerHTML = `<div class="panel"><div class="row" style="justify-content:space-between"><h2 style="margin:0">${plural(S.sets.length, 'set')}</h2>
      <div class="btns"><input type="text" id="libSearch" placeholder="Find a set, track, plug-in or sample" value="${esc(S.filter)}" style="min-width:min(320px,100%)"><button id="libCsv">Save as CSV</button></div></div>
      <div class="scroll"><table class="stack"><thead><tr><th>Set</th><th>Live</th><th class="n">BPM</th><th class="n">Tracks</th><th>Plug-ins</th><th>Checks</th></tr></thead><tbody>${rows}</tbody></table></div><div class="status" id="libStatus"></div></div>`;
  }

  function laneHtml(t, hot) {
    const devs = t.devices.map((d) => d.name + (d.children.length ? ` (${d.children.map((c) => c.name).join(', ')})` : '')).join(' / ');
    const role = t.role ? A.ROLE_BY_ID[t.role].label : '';
    const kind = { midi: 'MIDI', audio: 'Audio', group: 'Group', return: 'Return', main: 'Main' }[t.kind];
    const clips = t.sessionClips + t.arrangementClips;
    const cls = ['lane', t.groupId ? 'in' : '', t.kind === 'return' || t.kind === 'main' ? 'ret' : '', hot ? 'hot' : ''].join(' ');
    return `<div class="${cls}"><div class="sw" style="background:${esc(t.color || '#7b7b7b')}"></div>
      <div class="nm">${esc(t.name)}<small>${kind}${role ? ' · ' + esc(role) : ''}${clips ? ' · ' + plural(clips, 'clip') : ''}${t.frozen ? ' · frozen' : ''}${t.muted ? ' · muted' : ''}</small></div>
      <div class="dv">${esc(devs) || '<span style="opacity:.6">No devices</span>'}</div><div class="db">${sign(t.volumeDb)} dB</div></div>`;
  }

  function currentPlan() {
    const s = S.sets[S.sel];
    if (!s || !s.report) return [];
    return A.planOrganise(s.report, S.opts);
  }

  function renderSetView() {
    const s = S.sets[S.sel];
    if (!s) { $('setView').innerHTML = ''; return; }
    if (!s.report) { $('setView').innerHTML = `<div class="panel"><h2>${esc(s.name)}</h2><p>${esc(s.error)}</p></div>`; return; }
    const r = s.report;
    const lanes = r.tracks.map((t) => laneHtml(t, t.kind !== 'main' && t.volumeDb > 3.05)).join('') + (r.main ? laneHtml(r.main, r.main.volumeDb > 0.05) : '');
    const issues = r.issues.length ? r.issues.map((i) => `<li class="${i.level}">${esc(i.msg)}${i.items.length ? `<details><summary>Show ${plural(i.items.length, 'item')}</summary>${i.items.map(esc).join('<br>')}</details>` : ''}</li>`).join('') : '<li class="ok">Nothing to flag.</li>';
    const plan = currentPlan();
    const canWrite = !r.version.major || r.version.major >= 10;
    const chg = plan.map((c) => {
      const bits = [];
      if (c.to.name != null) bits.push(`rename to <b>${esc(c.to.name)}</b>`);
      if (c.to.color != null) bits.push(`colour <span class="dot" style="background:${esc(c.from.color != null ? A.PALETTE[c.from.color] : 'transparent')}"></span>to<span class="dot" style="background:${A.PALETTE[c.to.color]}"></span>${esc(A.ROLE_BY_ID[c.role] ? A.ROLE_BY_ID[c.role].label : '')}`);
      if (c.to.clipColor != null) bits.push('clips to match');
      return `<label class="chg"><input type="checkbox" data-c="${esc(c.id)}" ${S.off.has(c.id) ? '' : 'checked'}><span><b>${esc(c.from.name)}</b>: ${bits.join(', ')}</span></label>`;
    }).join('');
    const statusTag = { found: ['ok', 'In project'], 'found-elsewhere': ['warn', 'Found in folder, moved'], missing: ['error', 'Missing'], outside: ['warn', 'Outside project'], library: ['', 'Library'] };
    const locTag = { project: ['ok', 'In project'], external: ['warn', 'Outside project'], library: ['', 'Live library'], 'user-library': ['', 'User Library'], unknown: ['', 'Unknown'] };
    const files = r.files.map((f) => {
      const [cls, label] = f.status ? statusTag[f.status] : locTag[f.location];
      return `<tr><td>${esc(f.fileName)}</td><td><span class="tag ${cls}">${label}</span></td><td>${esc(f.tracks.join(', '))}</td><td style="word-break:break-all">${esc(f.path || f.relativePath)}</td></tr>`;
    }).join('');
    const plugins = r.plugins.map((p) => `<tr><td>${esc(p.name)}</td><td>${esc(p.format)}</td><td>${esc(p.vendor)}</td><td class="n">${p.count}</td><td>${esc(p.tracks.join(', '))}</td></tr>`).join('');
    $('setView').innerHTML = `
      ${S.example ? '<p class="sample">Example set, made up to show the tool. Drop your own sets above to replace it.</p>' : ''}
      <div class="grid">
        <div class="panel">
          <h2>${esc(s.name.replace(/\.als$/i, ''))}</h2>
          <div class="facts">
            <div><b>${fmt(r.tempo, r.tempo % 1 ? 2 : 0)}</b><span>BPM${r.timeSignature ? ', ' + r.timeSignature.label : ''}</span></div>
            <div><b>${r.stats.tracks}</b><span>${r.stats.midi} MIDI, ${r.stats.audio} audio${r.stats.groups ? ', ' + plural(r.stats.groups, 'group') : ''}</span></div>
            <div><b>${r.stats.returns}</b><span>returns</span></div>
            <div><b>${r.stats.plugins}</b><span>plug-in instances</span></div>
            <div><b>${r.stats.files}</b><span>samples</span></div>
            <div><b>${esc(r.version.creator.replace('Ableton Live ', 'Live '))}</b><span>${r.key && r.key.root ? 'key ' + esc(r.key.root + ' ' + r.key.scale) : 'saved with'}</span></div>
          </div>
          <div class="lanes">${lanes}</div>
        </div>
        <div>
          <div class="panel"><h2>Checks</h2><ul class="issues">${issues}</ul>
            ${s.checkedFolder ? '' : '<p class="note">Drop the whole project folder to check for missing samples as well.</p>'}</div>
          <div class="panel"><h2>Organise</h2>
            <label class="chk"><input type="checkbox" id="oColor" ${S.opts.colorTracks ? 'checked' : ''}> Colour tracks by role</label>
            <label class="chk"><input type="checkbox" id="oKeep" ${S.opts.keepExistingColors ? 'checked' : ''}> Only colour tracks that have no colour yet</label>
            <label class="chk"><input type="checkbox" id="oClips" ${S.opts.colorClips ? 'checked' : ''}> Make clips match their track</label>
            <label class="chk"><input type="checkbox" id="oName" ${S.opts.renameDefaults ? 'checked' : ''}> Name "1-Audio" style tracks after their clip or instrument</label>
            <div style="margin:10px 0">${chg || '<p class="note">Nothing to change with these options.</p>'}</div>
            ${canWrite ? `<button class="primary" id="oSave" ${plan.length ? '' : 'disabled'}>Save organised copy</button>` : '<p class="note">Re-save this set in Live 10 or later to organise it.</p>'}
            <div class="status" id="oStatus"></div>
          </div>
        </div>
      </div>
      ${plugins ? `<div class="panel"><h2>Plug-ins</h2><div class="scroll"><table class="stack"><thead><tr><th>Plug-in</th><th>Format</th><th>Maker</th><th class="n">Uses</th><th>Tracks</th></tr></thead><tbody>${plugins}</tbody></table></div></div>` : ''}
      ${files ? `<div class="panel"><h2>Samples</h2><div class="scroll"><table class="stack"><thead><tr><th>File</th><th>Where</th><th>Tracks</th><th>Path</th></tr></thead><tbody>${files}</tbody></table></div></div>` : ''}`;
  }

  function renderSets() { renderLibrary(); renderSetView(); }

  $('library').addEventListener('click', (e) => {
    const tr = e.target.closest('tr[data-i]');
    if (tr) { S.sel = +tr.dataset.i; S.off = new Set(); renderSets(); return; }
    if (e.target.id === 'libCsv') {
      const q = (v) => `"${String(v == null ? '' : v).replace(/"/g, '""')}"`;
      const rows = [['Set', 'Live', 'Tempo', 'Time signature', 'Tracks', 'MIDI', 'Audio', 'Returns', 'Clips', 'Plug-ins', 'Samples outside project', 'Missing samples', 'Warnings'].map(q).join(',')];
      for (const s of S.sets) if (s.report) { const r = s.report; rows.push([s.path, r.version.creator, r.tempo, r.timeSignature && r.timeSignature.label, r.stats.tracks, r.stats.midi, r.stats.audio, r.stats.returns, r.stats.clips, r.plugins.map((p) => p.name).join('; '), r.files.filter((f) => f.location === 'external').length, r.files.filter((f) => f.status === 'missing').length, r.issues.filter((i) => i.level !== 'info').length].map(q).join(',')); }
      saveFile('Live sets.csv', rows.join('\n') + '\n', $('libStatus'));
    }
  });
  $('library').addEventListener('input', (e) => {
    if (e.target.id !== 'libSearch') return;
    S.filter = e.target.value;
    const pos = e.target.selectionStart;
    renderLibrary();
    const el = $('libSearch'); el.focus(); el.setSelectionRange(pos, pos);
  });
  $('setView').addEventListener('change', (e) => {
    const t = e.target;
    const map = { oColor: 'colorTracks', oKeep: 'keepExistingColors', oClips: 'colorClips', oName: 'renameDefaults' };
    if (map[t.id]) { S.opts[map[t.id]] = t.checked; renderSetView(); return; }
    if (t.dataset.c) { if (t.checked) S.off.delete(t.dataset.c); else S.off.add(t.dataset.c); }
  });
  $('setView').addEventListener('click', async (e) => {
    if (e.target.id !== 'oSave') return;
    const s = S.sets[S.sel];
    const st = $('oStatus');
    try {
      const doc = parseXml(s.text);
      const plan = currentPlan().filter((c) => !S.off.has(c.id));
      A.applyOrganise(doc, plan);
      const problems = A.validate(doc);
      if (problems.length) throw new Error(problems.join(' '));
      const out = await gzip(new TextEncoder().encode(A.serialize(doc, XMLSerializer)));
      await saveFile(s.name.replace(/\.als$/i, '') + ' (organised).als', out, st);
    } catch (err) { st.textContent = 'Could not save: ' + err.message; }
  });
  dropZone('setDrop', loadSets);
  $('setFiles').addEventListener('change', (e) => loadSets(picked(e.target)));
  $('setFolder').addEventListener('change', (e) => loadSets(picked(e.target)));

  // ------------------------------------------------------------ loudness
  const Q = { files: [], target: 'spotify', mix: '', example: true };
  let worker = null, jobId = 0;
  const pending = new Map();
  function getWorker() {
    if (worker) return worker;
    const src = $('loudness-src').textContent + `
      onmessage = (e) => {
        const { id, buf, channels, sampleRate } = e.data;
        try {
          let audio = null;
          if (buf) { audio = SessionTools.loudness.decode(new Uint8Array(buf)); if (!audio) { postMessage({ id, needsDecode: true }); return; } }
          else audio = { sampleRate, channels, bits: null };
          postMessage({ id, metrics: SessionTools.loudness.analyse(audio) });
        } catch (err) { postMessage({ id, error: err.message }); }
      };`;
    worker = new Worker(URL.createObjectURL(new Blob([src], { type: 'text/javascript' })));
    worker.onmessage = (e) => { const p = pending.get(e.data.id); pending.delete(e.data.id); if (p) p(e.data); };
    return worker;
  }
  const run = (msg, transfer) => new Promise((res) => { const id = ++jobId; pending.set(id, res); getWorker().postMessage(Object.assign({ id }, msg), transfer || []); });

  async function measure(file) {
    const buf = await file.arrayBuffer();
    const copy = buf.slice(0);
    let r = await run({ buf }, [buf]);
    if (r.needsDecode) {
      try {
        const ctx = new (window.OfflineAudioContext || window.webkitOfflineAudioContext)(2, 48000, 48000);
        const ab = await ctx.decodeAudioData(copy);
        const channels = []; for (let c = 0; c < ab.numberOfChannels; c++) channels.push(ab.getChannelData(c).slice());
        r = await run({ channels, sampleRate: ab.sampleRate }, channels.map((c) => c.buffer));
        if (r.metrics) r.metrics.note = 'Decoded by the browser at ' + ab.sampleRate + ' Hz';
      } catch (e) { r = { error: 'This browser cannot read this file. Export WAV or AIFF from Live.' }; }
    }
    return r;
  }

  async function loadAudio(entries) {
    const files = entries.filter((e) => /\.(wav|aif|aiff|aifc|mp3|flac|m4a|ogg)$/i.test(e.path));
    if (!files.length) { $('loudView').innerHTML = '<div class="panel">No audio files in what you dropped.</div>'; return; }
    if (Q.example) { Q.files = []; Q.example = false; Q.mix = ''; }
    for (const f of files) Q.files.push({ name: f.path.split('/').pop(), pending: true });
    renderLoud();
    let i = Q.files.length - files.length;
    for (const f of files) {
      const r = await measure(f.file);
      Object.assign(Q.files[i++], { pending: false, metrics: r.metrics || null, error: r.error || null });
      renderLoud();
    }
  }

  function renderTargets() {
    $('target').innerHTML = Object.entries(L.TARGETS).map(([k, t]) => `<option value="${k}" ${k === Q.target ? 'selected' : ''}>${esc(t.label)}${t.lufs != null ? ` (${t.lufs} LUFS)` : ''}</option>`).join('');
  }

  function renderLoud() {
    const done = Q.files.filter((f) => f.metrics);
    const a = L.assess(done, Q.target, Q.mix || null);
    $('mixPick').innerHTML = `<option value="">Pick automatically</option>` + done.map((f) => `<option ${f.name === Q.mix ? 'selected' : ''}>${esc(f.name)}</option>`).join('');
    const mix = done.find((f) => f.name === a.mix);
    let head = '';
    if (mix) {
      const m = mix.metrics, t = a.target;
      const lo = -30, hi = -4, pos = (v) => Math.max(0, Math.min(100, ((v - lo) / (hi - lo)) * 100));
      head = `<div class="panel"><div class="big"><div><b>${fmt(m.integrated)}</b> <span style="font-size:20px">LUFS</span></div>
        <div><div style="font-weight:600">${esc(mix.name)}</div><div style="color:var(--dim)">${t.lufs != null ? `${sign(a.gain)} dB to reach ${esc(t.label)}` : esc(t.label)}${a.headroomAfterGain != null && a.headroomAfterGain < 0 ? `, which would push the peak ${fmt(-a.headroomAfterGain)} dB over the ceiling` : ''}</div>
        <div style="color:var(--dim)">True peak ${fmt(m.truePeak)} dBTP · range ${fmt(m.range)} LU · loudest 3 s ${fmt(m.shortTermMax)} LUFS</div></div></div>
        <div class="meter"><i style="width:${pos(m.integrated)}%"></i>${t.lufs != null ? `<u style="left:${pos(t.lufs)}%" title="Target"></u>` : ''}</div>
        <div class="scale">${[-30, -23, -16, -9, -4].map((v) => `<span style="left:${pos(v)}%">${v}</span>`).join('')}</div></div>`;
    }
    const rows = Q.files.map((f) => {
      if (f.pending) return `<tr><td>${esc(f.name)}</td><td colspan="7">Measuring...</td></tr>`;
      if (f.error) return `<tr><td>${esc(f.name)}</td><td colspan="7">${esc(f.error)}</td></tr>`;
      const m = f.metrics;
      return `<tr><td>${esc(f.name)}${f.name === a.mix ? ' <span class="tag ok">mixdown</span>' : ''}</td><td class="n">${fmt(m.integrated)}</td><td class="n">${fmt(m.shortTermMax)}</td><td class="n">${fmt(m.range)}</td><td class="n">${fmt(m.truePeak)}</td><td class="n">${m.plr == null ? '' : fmt(m.plr)}</td><td class="n">${m.correlation == null ? 'mono' : fmt(m.correlation, 2)}</td><td class="n">${fmt(m.seconds, 1)} s, ${(m.sampleRate / 1000).toFixed(1)} kHz</td></tr>`;
    }).join('');
    const notes = a.notes.map((n) => `<li class="${n.level}">${esc(n.msg)}</li>`).join('');
    const max = a.balance.length ? Math.max(...a.balance.map((b) => b.share)) : 1;
    const bal = a.balance.map((b) => `<div class="bar"><span>${esc(b.name)}</span><div><i style="width:${(b.share / max) * 100}%"></i></div><span style="text-align:right">${Math.round(b.share * 100)}%</span></div>`).join('');
    $('loudView').innerHTML = `${Q.example ? '<p class="sample">Example files, synthesised in your browser to show the tool. Drop your own exports above to replace them.</p>' : ''}${head}
      <div class="grid"><div class="panel"><h2>Files</h2><div class="scroll"><table class="stack"><thead><tr><th>File</th><th class="n">LUFS</th><th class="n">Max 3 s</th><th class="n">Range</th><th class="n">dBTP</th><th class="n">PLR</th><th class="n">Stereo</th><th class="n">Length</th></tr></thead><tbody>${rows}</tbody></table></div>
      ${bal ? `<h3 style="margin-top:18px">Stem balance</h3><p class="note" style="margin:0 0 8px">Each stem's share of the summed loudness.</p>${bal}` : ''}</div>
      <div class="panel"><h2>Checks</h2><ul class="issues">${notes || '<li class="ok">Nothing to flag.</li>'}</ul></div></div>`;
  }
  $('target').addEventListener('change', (e) => { Q.target = e.target.value; renderLoud(); });
  $('mixPick').addEventListener('change', (e) => { Q.mix = e.target.value; renderLoud(); });
  dropZone('audDrop', loadAudio);
  $('audFiles').addEventListener('change', (e) => loadAudio(picked(e.target)));
  $('audFolder').addEventListener('change', (e) => loadAudio(picked(e.target)));

  // A short synthesised example: drums, bass and pad stems and their mix.
  async function exampleAudio() {
    const fs = 44100, sec = 12, n = fs * sec, bpm = 124, beat = 60 / bpm;
    const mk = () => [new Float32Array(n), new Float32Array(n)];
    const drums = mk(), bass = mk(), pad = mk(), mix = mk();
    for (let i = 0; i < n; i++) {
      const t = i / fs, tb = t % beat, bar = Math.floor(t / beat);
      const kick = Math.exp(-tb * 18) * Math.sin(2 * Math.PI * (50 + 120 * Math.exp(-tb * 40)) * tb) * 0.9;
      const hat = ((t + beat / 2) % beat) < 0.03 ? (Math.random() * 2 - 1) * 0.18 * Math.exp(-((t + beat / 2) % beat) * 120) : 0;
      drums[0][i] = kick + hat; drums[1][i] = kick + hat * 0.8;
      const note = [41, 41, 44, 39][Math.floor(bar / 4) % 4], f = 440 * 2 ** ((note - 69) / 12);
      const b = Math.sin(2 * Math.PI * f * t) * 0.35 * (1 - Math.exp(-tb * 30)) * (0.6 + 0.4 * Math.exp(-tb * 3));
      bass[0][i] = b; bass[1][i] = b;
      const p = [60, 63, 67].reduce((s, m) => s + Math.sin(2 * Math.PI * 440 * 2 ** ((m - 69) / 12) * t + m), 0) * 0.06;
      pad[0][i] = p * (1 + 0.3 * Math.sin(t * 1.3)); pad[1][i] = p * (1 - 0.3 * Math.sin(t * 1.3));
      for (const c of [0, 1]) mix[c][i] = Math.tanh((drums[c][i] + bass[c][i] + pad[c][i]) * 1.6) * 0.98;
    }
    const files = [['Night Drive - Mixdown.wav', mix], ['Drums.wav', drums], ['Bass.wav', bass], ['Pad.wav', pad]];
    Q.files = files.map(([name]) => ({ name, pending: true }));
    renderLoud();
    for (let k = 0; k < files.length; k++) {
      const r = await run({ channels: files[k][1], sampleRate: fs });
      if (!Q.example) return;
      Object.assign(Q.files[k], { pending: false, metrics: r.metrics, error: r.error || null });
      renderLoud();
    }
  }

  // ------------------------------------------------------------ templates
  const T = { base: null, recipe: 'beat', tempo: 140, num: 4, den: 4, tracks: [], returns: [], markers: [], keep: false };
  function applyRecipe(id) {
    const r = A.TEMPLATE_RECIPES[id];
    T.recipe = id; T.tempo = r.tempo; T.num = r.sig[0]; T.den = r.sig[1];
    T.tracks = r.tracks.map((t) => Object.assign({}, t));
    T.returns = r.returns.slice();
    T.markers = r.locators.map((m) => m.slice());
    renderTpl();
  }
  function setBase(name, text) {
    const report = A.inspect(parseXml(text));
    T.base = { name, text, report };
    renderTpl();
  }
  function renderTpl() {
    $('recipes').innerHTML = Object.entries(A.TEMPLATE_RECIPES).map(([k, r]) => `<button data-r="${k}" aria-pressed="${k === T.recipe}">${esc(r.label)}</button>`).join('');
    $('tplTempo').value = T.tempo; $('tplNum').value = T.num; $('tplDen').value = String(T.den);
    const roleOpts = (sel) => A.ROLES.map((r) => `<option value="${r.id}" ${r.id === sel ? 'selected' : ''}>${esc(r.label)}</option>`).join('');
    $('tplTracks').innerHTML = T.tracks.map((t, i) => `<div class="trk"><div class="sw" style="background:${A.PALETTE[A.ROLE_BY_ID[t.role] ? A.ROLE_BY_ID[t.role].color : 55]}"></div>
      <input type="text" id="tn${i}" data-i="${i}" data-k="name" value="${esc(t.name)}" aria-label="Track name">
      <select id="tt${i}" data-i="${i}" data-k="type" aria-label="Track type"><option value="midi" ${t.type === 'midi' ? 'selected' : ''}>MIDI</option><option value="audio" ${t.type === 'audio' ? 'selected' : ''}>Audio</option></select>
      <select id="tr${i}" class="role" data-i="${i}" data-k="role" aria-label="Role and colour">${roleOpts(t.role)}</select>
      <button data-del="${i}" aria-label="Remove ${esc(t.name)}">×</button></div>`).join('');
    const nRet = T.base ? T.base.report.stats.returns : 0;
    $('tplReturns').innerHTML = Array.from({ length: nRet }, (_, i) => `<div style="margin-bottom:6px"><input type="text" id="rt${i}" data-ret="${i}" value="${esc(T.returns[i] || (T.base.report.tracks.filter((t) => t.kind === 'return')[i] || {}).name || '')}" style="width:100%" aria-label="Return ${i + 1} name"></div>`).join('');
    $('tplReturnNote').textContent = T.base ? `The starting set has ${plural(nRet, 'return')}; they keep their devices.` : '';
    $('tplMarkers').innerHTML = T.markers.map((m, i) => `<div class="mk"><input type="text" id="mn${i}" data-m="${i}" data-k="0" value="${esc(m[0])}" aria-label="Marker name"><input type="number" id="mb${i}" data-m="${i}" data-k="1" value="${m[1]}" min="1" aria-label="Bar"><button data-mdel="${i}" aria-label="Remove marker">×</button></div>`).join('') || '<p class="note">No markers.</p>';
    $('tplKeep').checked = T.keep;
    const b = T.base;
    $('tplBaseText').innerHTML = b ? `Starting from <b>${esc(b.name)}</b> (${esc(b.report.version.creator)}, ${plural(b.report.stats.midi, 'MIDI track')}, ${plural(b.report.stats.audio, 'audio track')}). Its tracks are replaced; returns, the Main track, scenes and settings carry over. Drop another set to change it.` : 'Drop the set to start from.';
  }
  $('recipes').addEventListener('click', (e) => { const b = e.target.closest('[data-r]'); if (b) applyRecipe(b.dataset.r); });
  $('tplTracks').addEventListener('input', (e) => {
    const t = e.target; if (t.dataset.i == null) return;
    T.tracks[+t.dataset.i][t.dataset.k] = t.value;
    if (t.dataset.k === 'role') renderTpl();
  });
  $('tplTracks').addEventListener('change', (e) => { if (e.target.dataset.k === 'type') T.tracks[+e.target.dataset.i].type = e.target.value; });
  $('tplTracks').addEventListener('click', (e) => { const b = e.target.closest('[data-del]'); if (b) { T.tracks.splice(+b.dataset.del, 1); renderTpl(); } });
  $('addMidi').addEventListener('click', () => { T.tracks.push({ name: 'MIDI ' + (T.tracks.length + 1), type: 'midi', role: 'synth' }); renderTpl(); });
  $('addAudio').addEventListener('click', () => { T.tracks.push({ name: 'Audio ' + (T.tracks.length + 1), type: 'audio', role: 'vocals' }); renderTpl(); });
  $('tplReturns').addEventListener('input', (e) => { if (e.target.dataset.ret != null) T.returns[+e.target.dataset.ret] = e.target.value; });
  $('tplMarkers').addEventListener('input', (e) => { const t = e.target; if (t.dataset.m != null) T.markers[+t.dataset.m][+t.dataset.k] = t.dataset.k === '1' ? Math.max(1, +t.value || 1) : t.value; });
  $('tplMarkers').addEventListener('click', (e) => { const b = e.target.closest('[data-mdel]'); if (b) { T.markers.splice(+b.dataset.mdel, 1); renderTpl(); } });
  $('addMarker').addEventListener('click', () => { const last = T.markers[T.markers.length - 1]; T.markers.push(['Section', last ? +last[1] + 8 : 1]); renderTpl(); });
  $('tplTempo').addEventListener('input', (e) => { T.tempo = +e.target.value; });
  $('tplNum').addEventListener('input', (e) => { T.num = Math.max(1, Math.min(99, +e.target.value || 4)); });
  $('tplDen').addEventListener('change', (e) => { T.den = +e.target.value; });
  $('tplKeep').addEventListener('change', (e) => { T.keep = e.target.checked; });
  $('tplBuild').addEventListener('click', async () => {
    const st = $('tplStatus');
    if (!T.base) { st.textContent = 'Drop a starting set first.'; return; }
    if (!T.tracks.length) { st.textContent = 'Add at least one track.'; return; }
    try {
      const doc = parseXml(T.base.text);
      A.buildTemplate(doc, { tempo: T.tempo, sig: [T.num, T.den], tracks: T.tracks, returns: T.returns, locators: T.markers.filter((m) => m[0]), keepDevices: T.keep });
      const problems = A.validate(doc);
      if (problems.length) throw new Error(problems.join(' '));
      const out = await gzip(new TextEncoder().encode(A.serialize(doc, XMLSerializer)));
      await saveFile(`${A.TEMPLATE_RECIPES[T.recipe] ? A.TEMPLATE_RECIPES[T.recipe].label : 'My'} template.als`, out, st);
    } catch (err) { st.textContent = 'Could not build it: ' + err.message; }
  });
  async function tplLoad(entries) {
    const e = entries.find((x) => /\.als$/i.test(x.path));
    if (!e) { $('tplStatus').textContent = 'That was not a Live Set.'; return; }
    try { setBase(e.path.split('/').pop(), await readSetText(e.file)); $('tplStatus').textContent = ''; }
    catch (err) { $('tplStatus').textContent = err.message; }
  }
  dropZone('tplDrop', tplLoad);
  $('tplFile').addEventListener('change', (e) => tplLoad(picked(e.target)));

  // ------------------------------------------------------------ start
  route();
  renderTargets();
  applyRecipe('beat');
  if (ST.sampleSet) {
    try {
      const report = A.inspect(parseXml(ST.sampleSet));
      S.sets = [{ name: 'Night Drive.als', path: 'Night Drive.als', text: ST.sampleSet, report }];
      setBase('Night Drive.als (example)', ST.sampleSet);
    } catch (e) { /* no example */ }
  }
  renderSets();
  exampleAudio();
}
