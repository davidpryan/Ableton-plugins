/*
 * Session Tools: Live Set (.als) reading and editing.
 *
 * A Live Set is gzip-compressed XML. This module works on an XML DOM, so the same
 * code runs in the browser (DOMParser) and in Node (@xmldom/xmldom). It never
 * touches the original file: every edit is made on a parsed copy that the caller
 * saves under a new name.
 *
 * Reading supports Live 9 to 12. Writing (organiser, template builder) supports
 * Live 10 to 12, which share the colour palette and the element layout we edit.
 */
(function (root) {
  'use strict';

  // ---------------------------------------------------------------- palette
  // Live's 70-colour clip and track palette, in the order of the colour picker.
  const PALETTE = [
    '#FF94A6', '#FFA529', '#CC9927', '#F7F47C', '#BFFB00', '#1AFF2F', '#25FFA8', '#5CFFE8', '#8BC5FF', '#5480E4',
    '#92A7FF', '#D86CE4', '#E553A0', '#FFFFFF', '#FF3636', '#F66C03', '#99724B', '#FFF034', '#87FF67', '#3DC300',
    '#00BFAF', '#19E9FF', '#10A4EE', '#007DC0', '#886CE4', '#B677C6', '#FF39D4', '#D0D0D0', '#E2675A', '#FFA374',
    '#D3AD71', '#EDFFAE', '#D2E498', '#BAD074', '#9BC48D', '#D4FDE1', '#CDF1F8', '#B9C1E3', '#CDBBE4', '#AE98E5',
    '#E5DCE1', '#A9A9A9', '#C6928B', '#B78256', '#99836A', '#BFBA69', '#A6BE00', '#7DB04D', '#88C2BA', '#9BB3C4',
    '#85A5C2', '#8393CC', '#A595B5', '#BF9FBE', '#BC7196', '#7B7B7B', '#AF3333', '#A95131', '#724F41', '#DBC300',
    '#85961F', '#539F31', '#0A9C8E', '#236384', '#1A2F96', '#2F52A2', '#624BAD', '#A34BAD', '#CC2E6E', '#3C3C3C',
  ];

  // Live 10 stores a track or scene colour shifted (140..199, then 278..287);
  // clips store the raw palette index. Live 11 and 12 store the raw index everywhere.
  function paletteFromV10Track(v) {
    if (v >= 140 && v <= 199) return v - 140;
    if (v >= 278 && v <= 287) return v - 218;
    return null;
  }
  function v10TrackFromPalette(i) { return i < 60 ? 140 + i : 218 + i; }

  // ---------------------------------------------------------------- roles
  // Roles drive the organiser's colours. Each has keywords matched against the track
  // name, its first clip, its samples and its instruments.
  const ROLES = [
    { id: 'drums', label: 'Drums', color: 14, words: ['drum', 'kick', 'kik', 'bd', 'snare', 'snr', 'sd', 'clap', 'hat', 'hihat', 'hh', 'oh', 'ch', 'cymbal', 'crash', 'ride', 'tom', 'break', 'beat', 'loop', '808', '909', 'kit', 'rim', 'hat roller', 'drum synth lab', 'live room drums', 'drumgroupdevice', 'drum rack'] },
    { id: 'perc', label: 'Percussion', color: 1, words: ['perc', 'shaker', 'tamb', 'conga', 'bongo', 'cowbell', 'clave', 'wood', 'tabla', 'snap', 'fill', 'groove lab'] },
    { id: 'bass', label: 'Bass', color: 15, words: ['bass', 'sub', '808 bass', 'reese', 'low', 'sub swell', 'low end lab', 'mono lab'] },
    { id: 'keys', label: 'Keys', color: 3, words: ['key', 'keys', 'piano', 'rhodes', 'wurli', 'epiano', 'ep', 'organ', 'clav', 'upright', 'grand', 'glass keys', 'room upright', 'tonewheel', 'electric', 'tine'] },
    { id: 'guitar', label: 'Guitar', color: 19, words: ['gtr', 'guitar', 'strat', 'acoustic', 'nylon', 'pluck', 'banjo', 'uke', 'strat atmos', 'physical strings'] },
    { id: 'synth', label: 'Synths and leads', color: 9, words: ['synth', 'lead', 'arp', 'seq', 'stab', 'saw', 'square', 'chip', 'pluck', 'bell', 'wavetable', 'operator', 'analog', 'drift', 'meld', 'serum', 'vital', 'massive', 'sylenth', 'va lead', 'chip synth', 'dream poly', 'seed synth', 'harmonic synth', 'tessera', 'wavetable flagship'] },
    { id: 'pad', label: 'Pads and textures', color: 24, words: ['pad', 'atmos', 'ambient', 'drone', 'texture', 'choir', 'swell', 'evolving', 'granular', 'granular mist', 'drift generator', 'field', 'noise', 'tape'] },
    { id: 'strings', label: 'Strings and orchestral', color: 20, words: ['string', 'violin', 'viola', 'cello', 'brass', 'horn', 'trumpet', 'sax', 'flute', 'orch', 'ensemble', 'harp', 'woodwind'] },
    { id: 'vocals', label: 'Vocals', color: 26, words: ['vox', 'vocal', 'voc', 'voice', 'lead vox', 'bv', 'bvs', 'backing', 'harmony', 'adlib', 'chop', 'acapella', 'acappella', 'sing', 'rap', 'verse', 'hook', 'vocal suite', 'vocal slicer', 'ghost voice', 'vox machine', 'formant space'] },
    { id: 'fx', label: 'FX and transitions', color: 21, words: ['fx', 'sfx', 'riser', 'rise', 'uplifter', 'downlifter', 'impact', 'hit', 'sweep', 'whoosh', 'reverse', 'transition', 'boom', 'riser and impact', 'foley'] },
    { id: 'ref', label: 'Reference and prints', color: 55, words: ['ref', 'reference', 'print', 'bounce', 'resample', 'master', 'mixdown', 'stem'] },
  ];
  const ROLE_BY_ID = Object.fromEntries(ROLES.map((r) => [r.id, r]));

  // ---------------------------------------------------------------- DOM helpers
  function kids(el) {
    const out = [];
    if (!el) return out;
    for (let n = el.firstChild; n; n = n.nextSibling) if (n.nodeType === 1) out.push(n);
    return out;
  }
  function child(el, tag) {
    if (!el) return null;
    for (let n = el.firstChild; n; n = n.nextSibling) if (n.nodeType === 1 && n.nodeName === tag) return n;
    return null;
  }
  function path(el, ...tags) {
    for (const t of tags) { el = child(el, t); if (!el) return null; }
    return el;
  }
  function val(el) { return el ? el.getAttribute('Value') : null; }
  function pathVal(el, ...tags) { return val(path(el, ...tags)); }
  function desc(el, tag) { return el ? Array.from(el.getElementsByTagName(tag)) : []; }
  function setVal(el, v) { if (el) el.setAttribute('Value', String(v)); }
  function ancestorNames(el, stop) {
    const names = [];
    for (let p = el.parentNode; p && p !== stop && p.nodeType === 1; p = p.parentNode) names.push(p.nodeName);
    return names;
  }
  function remove(el) {
    if (!el || !el.parentNode) return;
    const prev = el.previousSibling;
    if (prev && prev.nodeType === 3 && !prev.nodeValue.trim()) el.parentNode.removeChild(prev);
    el.parentNode.removeChild(el);
  }
  function num(v, d) { const x = parseFloat(v); return Number.isFinite(x) ? x : d; }
  const toDb = (lin) => (lin <= 0.00031623 ? -Infinity : 20 * Math.log10(lin));

  // ---------------------------------------------------------------- doc basics
  function liveSet(doc) { return child(doc.documentElement, 'LiveSet'); }

  function version(doc) {
    const r = doc.documentElement;
    const creator = r.getAttribute('Creator') || '';
    let major = 0;
    const m = /Ableton Live (\d+)/.exec(creator);
    if (m) major = +m[1];
    else {
      const mv = (r.getAttribute('MinorVersion') || '').split('.')[0];
      if (+mv) major = +mv;
    }
    return { creator: creator || 'Ableton Live (unknown version)', major, minor: r.getAttribute('MinorVersion') || '' };
  }

  const TRACK_KINDS = { MidiTrack: 'midi', AudioTrack: 'audio', GroupTrack: 'group', ReturnTrack: 'return' };

  function mainTrack(ls) { return child(ls, 'MainTrack') || child(ls, 'MasterTrack'); }
  function trackList(ls) { return kids(child(ls, 'Tracks')).filter((t) => TRACK_KINDS[t.nodeName]); }

  function trackName(t) {
    const n = child(t, 'Name');
    const user = pathVal(n, 'UserName') || '';
    const eff = pathVal(n, 'EffectiveName') || '';
    return { name: user || eff, user, effective: eff, firstClip: pathVal(n, 'MemorizedFirstClipName') || '' };
  }

  function trackColor(t, major) {
    const c = child(t, 'Color');
    if (c) { const i = +val(c); return { index: i, hex: PALETTE[i] || null }; }
    const ci = child(t, 'ColorIndex');
    if (ci) {
      const i = paletteFromV10Track(+val(ci));
      return { index: i, hex: i == null ? null : PALETTE[i] };
    }
    return { index: null, hex: null };
  }

  function setTrackColor(t, i) {
    const c = child(t, 'Color');
    if (c) return setVal(c, i);
    const ci = child(t, 'ColorIndex');
    if (ci) setVal(ci, v10TrackFromPalette(i));
  }

  function setClipColor(clip, i) {
    const c = child(clip, 'Color') || child(clip, 'ColorIndex');
    if (c) setVal(c, i); // clips store the raw palette index in Live 10 too
  }

  function trackDeviceList(t) { return path(t, 'DeviceChain', 'DeviceChain', 'Devices'); }
  function trackMixer(t) { return path(t, 'DeviceChain', 'Mixer'); }

  // ---------------------------------------------------------------- devices
  const DEVICE_NAMES = {
    OriginalSimpler: 'Simpler', MultiSampler: 'Sampler', InstrumentGroupDevice: 'Instrument Rack', DrumGroupDevice: 'Drum Rack',
    AudioEffectGroupDevice: 'Audio Effect Rack', MidiEffectGroupDevice: 'MIDI Effect Rack', Eq8: 'EQ Eight', Compressor2: 'Compressor',
    GlueCompressor: 'Glue Compressor', StereoGain: 'Utility', Reverb: 'Reverb', Delay: 'Delay', AutoFilter: 'Auto Filter', AutoFilter2: 'Auto Filter',
    Limiter: 'Limiter', Saturator: 'Saturator', InstrumentVector: 'Wavetable', UltraAnalog: 'Analog', Operator: 'Operator', Drift: 'Drift',
    InstrumentMeld: 'Meld', Collision: 'Collision', LoungeLizard: 'Electric', StringStudio: 'Tension', MidiArpeggiator: 'Arpeggiator',
    MidiChord: 'Chord', MidiScale: 'Scale', MidiNoteLength: 'Note Length', MidiPitcher: 'Pitch', MidiRandom: 'Random', MidiVelocity: 'Velocity',
    Tuner: 'Tuner', SpectrumAnalyzer: 'Spectrum', Gate: 'Gate', MultibandDynamics: 'Multiband Dynamics', ChannelEq: 'Channel EQ',
    DrumBuss: 'Drum Buss', Echo: 'Echo', Hybrid: 'Hybrid Reverb', Chorus2: 'Chorus-Ensemble', PhaserNew: 'Phaser-Flanger', Redux2: 'Redux',
    Vinyl: 'Vinyl Distortion', Overdrive: 'Overdrive', Pedal: 'Pedal', Amp: 'Amp', Cabinet: 'Cabinet', Corpus: 'Corpus', Resonator: 'Resonators',
    FilterDelay: 'Filter Delay', GrainDelay: 'Grain Delay', BeatRepeat: 'Beat Repeat', Looper: 'Looper', Shifter: 'Shifter', Roar: 'Roar',
    Transmute: 'Transmute', Erosion: 'Erosion', FrequencyShifter: 'Frequency Shifter', Vocoder: 'Vocoder', Impulse: 'Impulse', DrumCell: 'Drum Sampler',
    MxDeviceAudioEffect: 'Max Audio Effect', MxDeviceInstrument: 'Max Instrument', MxDeviceMidiEffect: 'Max MIDI Effect',
  };
  const INSTRUMENT_TAGS = new Set(['OriginalSimpler', 'MultiSampler', 'InstrumentGroupDevice', 'DrumGroupDevice', 'InstrumentVector', 'UltraAnalog', 'Operator', 'Drift', 'InstrumentMeld', 'Collision', 'LoungeLizard', 'StringStudio', 'Impulse', 'DrumCell', 'MxDeviceInstrument', 'Tension']);

  function pluginInfo(deviceEl) {
    const pd = child(deviceEl, 'PluginDesc');
    if (!pd) return null;
    const info = kids(pd)[0];
    if (!info) return null;
    const format = { VstPluginInfo: 'VST2', Vst3PluginInfo: 'VST3', AuPluginInfo: 'AU' }[info.nodeName] || info.nodeName.replace('PluginInfo', '');
    const name = pathVal(info, 'PlugName') || pathVal(info, 'Name') || pathVal(info, 'FileName') || 'Unknown plug-in';
    const vendor = pathVal(info, 'Manufacturer') || '';
    return { format, name, vendor };
  }

  function isDeviceEl(el) { return el.parentNode && el.parentNode.nodeName === 'Devices'; }

  function readDevice(el) {
    const tag = el.nodeName;
    const plugin = pluginInfo(el);
    const userName = pathVal(el, 'UserName') || '';
    const on = pathVal(el, 'On', 'Manual');
    const d = {
      tag,
      name: userName || (plugin ? plugin.name : DEVICE_NAMES[tag] || tag.replace(/Device$/, '')),
      on: on == null ? true : on === 'true',
      plugin,
      instrument: INSTRUMENT_TAGS.has(tag),
      children: [],
    };
    // Nested chains (racks): every Devices list whose nearest device ancestor is this device.
    for (const list of desc(el, 'Devices')) {
      let p = list.parentNode, owner = null;
      while (p && p !== el) { if (isDeviceEl(p)) { owner = p; break; } p = p.parentNode; }
      if (owner) continue;
      for (const c of kids(list)) d.children.push(readDevice(c));
    }
    return d;
  }

  function flattenDevices(list, out = []) {
    for (const d of list) { out.push(d); flattenDevices(d.children, out); }
    return out;
  }

  // ---------------------------------------------------------------- files
  function readFileRef(fr) {
    const name = pathVal(fr, 'Name') || '';
    let abs = pathVal(fr, 'Path') || '';
    let rel = '';
    const relEl = child(fr, 'RelativePath');
    if (relEl && relEl.getAttribute('Value') != null) rel = relEl.getAttribute('Value');
    else if (relEl) {
      // Live 9/10: a list of directory elements; an empty Dir means "..".
      const parts = kids(relEl).map((e) => e.getAttribute('Dir'));
      rel = parts.map((p) => (p === '' ? '..' : p)).concat(name ? [name] : []).join('/');
    }
    if (!abs) {
      const hint = path(fr, 'SearchHint', 'PathHint');
      if (hint) {
        const parts = kids(hint).map((e) => e.getAttribute('Dir'));
        if (parts.length) abs = '/' + parts.join('/') + (name ? '/' + name : '');
      }
    }
    const fileName = name || (abs || rel).split(/[\\/]/).pop() || '';
    const relType = +(pathVal(fr, 'RelativePathType') || 0);
    const pack = pathVal(fr, 'LivePackName') || '';
    const hasRel = pathVal(fr, 'HasRelativePath');
    return { fileName, path: abs, relativePath: rel, relType, pack, hasRelative: hasRel == null ? !!rel : hasRel === 'true' };
  }

  function fileLocation(f, projectDirName) {
    const p = (f.path || '').replace(/\\/g, '/');
    if (f.pack || /\/(Core Library|Factory Packs|Packs)\//i.test(p)) return 'library';
    if (/\/User Library\//i.test(p)) return 'user-library';
    if (projectDirName && p.includes('/' + projectDirName + '/')) return 'project';
    if (f.relType === 3) return 'project';
    if (f.relativePath && !f.relativePath.startsWith('..') && f.hasRelative) return 'project';
    if (!p && !f.relativePath) return 'unknown';
    return 'external';
  }

  // ---------------------------------------------------------------- inspect
  function defaultNameKind(name) {
    return /^\s*\d*\s*-?\s*(Audio|MIDI|Midi|Group|Return)\s*\d*\s*$/.test(name) || /^\s*[A-Z]-?\s*Return\s*$/i.test(name) || /^\s*\d+\s*$/.test(name);
  }

  function clipsOf(t) {
    const session = [], arrangement = [];
    for (const tag of ['AudioClip', 'MidiClip']) {
      for (const c of desc(t, tag)) {
        const anc = ancestorNames(c, t);
        if (anc.includes('FreezeSequencer') || anc.includes('TakeLanes')) continue;
        (anc.includes('ClipSlotList') ? session : arrangement).push(c);
      }
    }
    return { session, arrangement };
  }

  function timeSigFromCode(code) {
    // Live encodes a time signature as denominatorIndex * 99 + (numerator - 1).
    const c = +code;
    if (!Number.isFinite(c)) return null;
    const den = [1, 2, 4, 8, 16][Math.floor(c / 99)] || 4;
    return { numerator: (c % 99) + 1, denominator: den, label: `${(c % 99) + 1}/${den}` };
  }
  function timeSigCode(num, den) { return [1, 2, 4, 8, 16].indexOf(den) * 99 + (num - 1); }

  const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

  function inspect(doc, opts = {}) {
    const ls = liveSet(doc);
    if (!ls) throw new Error('This file does not look like a Live Set (no LiveSet element).');
    const ver = version(doc);
    const main = mainTrack(ls);
    const mainMixer = trackMixer(main);
    const tempo = num(pathVal(mainMixer, 'Tempo', 'Manual'), null);
    const ts = timeSigFromCode(pathVal(mainMixer, 'TimeSignature', 'Manual'));
    let key = null;
    const si = child(ls, 'ScaleInformation');
    if (si) {
      const root = +(pathVal(si, 'RootNote') || pathVal(si, 'Root') || 0);
      let scale = pathVal(si, 'Name') || '';
      if (/^\d+$/.test(scale)) scale = ''; // Live 12 stores an index into its scale list
      const inKey = pathVal(ls, 'InKey');
      key = { root: NOTE_NAMES[root % 12], scale, active: inKey == null ? null : inKey === 'true' };
    }

    const projectDirName = opts.projectDirName || '';
    const rawTracks = trackList(ls);
    const idToName = {};
    for (const t of rawTracks) idToName[t.getAttribute('Id')] = trackName(t).name;

    const tracks = [];
    const plugins = new Map();
    const files = new Map();
    const returnSendUse = [];

    const addTrack = (t, kind) => {
      const nm = trackName(t);
      const color = trackColor(t, ver.major);
      const mixer = trackMixer(t);
      const devList = trackDeviceList(t);
      const devices = kids(devList).map(readDevice);
      const flat = flattenDevices(devices);
      const clips = kind === 'main' ? { session: [], arrangement: [] } : clipsOf(t);
      const sends = kids(child(mixer, 'Sends')).map((h) => num(pathVal(h, 'Send', 'Manual'), 0));
      sends.forEach((s, i) => { if (kind !== 'return' && kind !== 'main' && s > 0.00031623) returnSendUse[i] = (returnSendUse[i] || 0) + 1; });
      const trackFiles = [];
      for (const fr of desc(t, 'FileRef')) {
        if (!fr.parentNode || fr.parentNode.nodeName !== 'SampleRef') continue;
        const f = readFileRef(fr);
        f.location = fileLocation(f, projectDirName);
        trackFiles.push(f);
        const k = f.path || f.relativePath || f.fileName;
        if (!files.has(k)) files.set(k, Object.assign({ tracks: [] }, f));
        const e = files.get(k);
        if (!e.tracks.includes(nm.name)) e.tracks.push(nm.name);
      }
      for (const d of flat) {
        if (!d.plugin) continue;
        const k = d.plugin.format + ':' + d.plugin.name;
        if (!plugins.has(k)) plugins.set(k, Object.assign({ tracks: [], count: 0 }, d.plugin));
        const p = plugins.get(k);
        p.count++;
        if (!p.tracks.includes(nm.name)) p.tracks.push(nm.name);
      }
      const groupId = pathVal(t, 'TrackGroupId');
      const speaker = pathVal(mixer, 'Speaker', 'Manual');
      const firstClip = clips.session[0] || clips.arrangement[0];
      const tr = {
        kind,
        id: t.getAttribute('Id'),
        name: nm.name || (kind === 'main' ? 'Main' : ''),
        userName: nm.user,
        effectiveName: nm.effective,
        firstClipName: nm.firstClip || (firstClip ? pathVal(firstClip, 'Name') : '') || '',
        color: color.hex,
        colorIndex: color.index,
        groupId: groupId && groupId !== '-1' ? groupId : null,
        groupName: groupId && groupId !== '-1' ? idToName[groupId] || null : null,
        frozen: pathVal(t, 'Freeze') === 'true',
        muted: speaker === 'false',
        volumeDb: toDb(num(pathVal(mixer, 'Volume', 'Manual'), 1)),
        pan: num(pathVal(mixer, 'Pan', 'Manual'), 0),
        sendsDb: sends.map(toDb),
        devices,
        deviceCount: flat.length,
        devicesOff: flat.filter((d) => !d.on).map((d) => d.name),
        instrument: (flat.find((d) => d.instrument || (d.plugin && kind === 'midi' && d === flat[0])) || {}).name || '',
        clipColors: Array.from(new Set(clips.session.concat(clips.arrangement).map((c) => +(pathVal(c, 'Color') || pathVal(c, 'ColorIndex') || -1)))),
        sessionClips: clips.session.length,
        arrangementClips: clips.arrangement.length,
        files: trackFiles,
      };
      tr.defaultName = defaultNameKind(tr.effectiveName) && !tr.userName;
      tr.role = classify(tr);
      tracks.push(tr);
      return tr;
    };

    for (const t of rawTracks) addTrack(t, TRACK_KINDS[t.nodeName]);
    const mainInfo = main ? addTrack(main, 'main') : null;

    const returns = tracks.filter((t) => t.kind === 'return');
    returns.forEach((r, i) => { r.sendUsers = returnSendUse[i] || 0; });

    const scenes = kids(child(ls, 'Scenes') || child(ls, 'SceneNames')).map((s, i) => pathVal(s, 'Name') || s.getAttribute('Value') || String(i + 1));
    const locators = kids(path(ls, 'Locators', 'Locators')).map((l) => ({ time: num(pathVal(l, 'Time'), 0), name: pathVal(l, 'Name') || '' }));

    const report = {
      version: ver,
      tempo,
      timeSignature: ts,
      key,
      tracks: tracks.filter((t) => t.kind !== 'main'),
      main: mainInfo,
      plugins: Array.from(plugins.values()).sort((a, b) => a.name.localeCompare(b.name)),
      files: Array.from(files.values()).sort((a, b) => a.fileName.localeCompare(b.fileName)),
      scenes,
      locators,
      stats: {},
      issues: [],
    };
    const content = report.tracks.filter((t) => t.kind !== 'return');
    report.stats = {
      tracks: content.length,
      midi: content.filter((t) => t.kind === 'midi').length,
      audio: content.filter((t) => t.kind === 'audio').length,
      groups: content.filter((t) => t.kind === 'group').length,
      returns: returns.length,
      devices: report.tracks.reduce((a, t) => a + t.deviceCount, 0) + (mainInfo ? mainInfo.deviceCount : 0),
      plugins: report.plugins.reduce((a, p) => a + p.count, 0),
      clips: content.reduce((a, t) => a + t.sessionClips + t.arrangementClips, 0),
      files: report.files.length,
      frozen: content.filter((t) => t.frozen).length,
    };
    report.issues = findIssues(report);
    return report;
  }

  function findIssues(r) {
    const out = [];
    const add = (level, area, msg, items) => out.push({ level, area, msg, items: items || [] });
    const ext = r.files.filter((f) => f.location === 'external');
    if (ext.length) add('warn', 'Files', `${ext.length} sample${ext.length > 1 ? 's live' : ' lives'} outside the project folder. Use File > Collect All and Save before you archive or move this set.`, ext.map((f) => f.path || f.fileName));
    const missing = r.files.filter((f) => f.status === 'missing');
    if (missing.length) add('error', 'Files', `${missing.length} sample${missing.length > 1 ? 's are' : ' is'} missing from the project folder.`, missing.map((f) => f.relativePath || f.fileName));
    if (r.main && r.main.volumeDb > 0.05) add('warn', 'Gain', `The Main fader is at +${r.main.volumeDb.toFixed(1)} dB. Leave it at 0 dB and turn tracks down instead, or the mix can clip on export.`);
    const hot = r.tracks.filter((t) => t.volumeDb > 3.05);
    if (hot.length) add('warn', 'Gain', `${hot.length} track fader${hot.length > 1 ? 's are' : ' is'} above +3 dB. Turning the clip or instrument down keeps more fader travel.`, hot.map((t) => `${t.name} (+${t.volumeDb.toFixed(1)} dB)`));
    const unused = r.tracks.filter((t) => t.kind === 'return' && !t.sendUsers);
    if (unused.length) add('info', 'Routing', `${unused.length} return track${unused.length > 1 ? 's get' : ' gets'} no send from any track.`, unused.map((t) => t.name));
    const dflt = r.tracks.filter((t) => t.defaultName && t.kind !== 'return');
    if (dflt.length) add('info', 'Names', `${dflt.length} track${dflt.length > 1 ? 's still have' : ' still has'} a default name. The organiser can name them after their first clip or instrument.`, dflt.map((t) => t.name));
    const empty = r.tracks.filter((t) => (t.kind === 'audio' || t.kind === 'midi') && !t.sessionClips && !t.arrangementClips);
    if (empty.length) add('info', 'Tracks', `${empty.length} track${empty.length > 1 ? 's have' : ' has'} no clips.`, empty.map((t) => t.name));
    const off = r.tracks.concat(r.main ? [r.main] : []).filter((t) => t.devicesOff.length);
    if (off.length) add('info', 'Devices', `${off.reduce((a, t) => a + t.devicesOff.length, 0)} device${off.length > 1 ? 's are' : ' is'} switched off and still loaded.`, off.map((t) => `${t.name}: ${t.devicesOff.join(', ')}`));
    const frozen = r.tracks.filter((t) => t.frozen);
    if (frozen.length) add('info', 'Tracks', `${frozen.length} track${frozen.length > 1 ? 's are' : ' is'} frozen.`, frozen.map((t) => t.name));
    const seen = {}, dup = new Set();
    for (const t of r.tracks) { const k = t.name.toLowerCase(); if (seen[k]) dup.add(t.name); seen[k] = 1; }
    if (dup.size) add('info', 'Names', `Some track names are used more than once, which makes automation and stems harder to tell apart.`, Array.from(dup));
    const muted = r.tracks.filter((t) => t.muted && t.kind !== 'return');
    if (muted.length) add('info', 'Tracks', `${muted.length} track${muted.length > 1 ? 's are' : ' is'} muted.`, muted.map((t) => t.name));
    return out;
  }

  // Check sample references against the files of a dropped project folder.
  // relFiles: Set of paths relative to the folder that holds the .als, with "/" separators.
  // allNames: Map of lowercase file name -> relative path, for anything in the dropped folder.
  function checkFiles(report, relFiles, allNames) {
    const norm = (p) => {
      const out = [];
      for (const s of p.replace(/\\/g, '/').split('/')) { if (!s || s === '.') continue; if (s === '..') out.pop(); else out.push(s); }
      return out.join('/');
    };
    for (const f of report.files) {
      if (f.location === 'library' || f.location === 'user-library') { f.status = 'library'; continue; }
      const rel = f.relativePath ? norm(f.relativePath) : '';
      if (rel && relFiles.has(rel)) { f.status = 'found'; continue; }
      if (f.location === 'external') { f.status = allNames.has(f.fileName.toLowerCase()) ? 'found-elsewhere' : 'outside'; continue; }
      f.status = allNames.has(f.fileName.toLowerCase()) ? 'found-elsewhere' : 'missing';
    }
    report.issues = findIssues(report);
    return report;
  }

  // ---------------------------------------------------------------- organiser
  function tokens(s) { return (s || '').toLowerCase().replace(/[_\-.()[\]#0-9]+/g, ' ').split(/\s+/).filter(Boolean); }

  function scoreRole(text, role) {
    const lc = ' ' + (text || '').toLowerCase().replace(/[_\-.()[\]#]+/g, ' ') + ' ';
    const tk = new Set(tokens(text));
    let s = 0;
    for (const w of role.words) {
      if (w.includes(' ')) { if (lc.includes(' ' + w + ' ')) s += 3; }
      else if (tk.has(w) || tk.has(w + 's')) s += 2;
      else if (w.length >= 4 && lc.includes(w)) s += 1;
    }
    return s;
  }

  function classify(tr) {
    if (tr.kind === 'return' || tr.kind === 'main') return null;
    const sources = [
      [tr.userName || tr.effectiveName, 4],
      [tr.firstClipName, 2],
      [flattenDevices(tr.devices).map((d) => d.tag + ' ' + d.name).join(' '), 2],
      [tr.files.map((f) => f.fileName).join(' '), 1],
    ];
    let best = null, bestScore = 0;
    for (const role of ROLES) {
      let s = 0;
      for (const [text, w] of sources) s += scoreRole(text, role) * w;
      if (role.id === 'drums' && flattenDevices(tr.devices).some((d) => d.tag === 'DrumGroupDevice')) s += 10;
      if (s > bestScore) { bestScore = s; best = role.id; }
    }
    return best;
  }

  function suggestName(tr) {
    const clean = (s) => (s || '').replace(/\.(wav|aif|aiff|flac|mp3|ogg|m4a)$/i, '').replace(/[_]+/g, ' ').replace(/\s+/g, ' ').trim();
    if (tr.firstClipName && !defaultNameKind(tr.firstClipName)) return clean(tr.firstClipName);
    if (tr.instrument) return tr.instrument;
    const f = tr.files[0];
    if (f) return clean(f.fileName);
    return '';
  }

  // Build a list of proposed edits. Nothing is changed until applyOrganise().
  function planOrganise(report, opts = {}) {
    const o = Object.assign({ colorTracks: true, colorClips: true, renameDefaults: true, keepExistingColors: false, groupsByRole: true }, opts);
    const roleColors = Object.assign({}, ...ROLES.map((r) => ({ [r.id]: r.color })), o.roleColors || {});
    const changes = [];
    for (const tr of report.tracks) {
      if (tr.kind === 'return') continue;
      const ch = { id: tr.id, kind: tr.kind, from: { name: tr.name, color: tr.colorIndex }, to: {}, role: tr.role };
      if (o.renameDefaults && tr.defaultName) {
        const n = suggestName(tr);
        if (n && n !== tr.name) ch.to.name = n;
      }
      if (o.colorTracks && tr.role && !(o.keepExistingColors && tr.colorIndex != null)) {
        const c = roleColors[tr.role];
        if (c !== tr.colorIndex) ch.to.color = c;
      }
      const target = ch.to.color != null ? ch.to.color : tr.colorIndex;
      if (o.colorClips && target != null && (tr.clipColors || []).some((c) => c !== target)) ch.to.clipColor = target;
      if (ch.to.name != null || ch.to.color != null || ch.to.clipColor != null) changes.push(ch);
    }
    // Groups take the colour of the role most of their children share.
    if (o.colorTracks && o.groupsByRole) {
      for (const g of report.tracks.filter((t) => t.kind === 'group')) {
        const counts = {};
        for (const t of report.tracks) if (t.groupId === g.id && t.role) counts[t.role] = (counts[t.role] || 0) + 1;
        const top = Object.entries(counts).sort((a, b) => b[1] - a[1])[0];
        if (!top) continue;
        const c = roleColors[top[0]];
        let ch = changes.find((x) => x.id === g.id);
        if (!ch) { ch = { id: g.id, kind: 'group', from: { name: g.name, color: g.colorIndex }, to: {}, role: top[0] }; changes.push(ch); }
        ch.role = top[0];
        if (c !== g.colorIndex) ch.to.color = c; else delete ch.to.color;
      }
    }
    return changes.filter((c) => c.to.name != null || c.to.color != null || c.to.clipColor != null);
  }

  function applyOrganise(doc, changes) {
    const ls = liveSet(doc);
    const byId = {};
    for (const t of trackList(ls)) byId[t.getAttribute('Id')] = t;
    let n = 0;
    for (const ch of changes) {
      const t = byId[ch.id];
      if (!t) continue;
      if (ch.to.name != null) { setVal(path(t, 'Name', 'UserName'), ch.to.name); setVal(path(t, 'Name', 'EffectiveName'), ch.to.name); n++; }
      if (ch.to.color != null) { setTrackColor(t, ch.to.color); n++; }
      if (ch.to.clipColor != null) {
        for (const tag of ['AudioClip', 'MidiClip']) for (const c of desc(t, tag)) setClipColor(c, ch.to.clipColor);
        n++;
      }
    }
    return n;
  }

  // ---------------------------------------------------------------- template builder
  // Pointee ids are global across the set: automation and modulation targets and
  // Pointee elements. Cloned XML must get fresh ones, starting at NextPointeeId.
  const POINTEE_RE = /(Target|Pointee)$/;
  function maxPointee(root) {
    let max = 0;
    const walk = (el) => {
      for (let n = el.firstChild; n; n = n.nextSibling) {
        if (n.nodeType !== 1) continue;
        if (POINTEE_RE.test(n.nodeName) && n.hasAttribute('Id')) max = Math.max(max, +n.getAttribute('Id') || 0);
        walk(n);
      }
    };
    walk(root);
    return max;
  }
  function renumberPointees(el, state) {
    const walk = (e) => {
      for (let n = e.firstChild; n; n = n.nextSibling) {
        if (n.nodeType !== 1) continue;
        if (POINTEE_RE.test(n.nodeName) && n.hasAttribute('Id')) n.setAttribute('Id', String(state.next++));
        walk(n);
      }
    };
    walk(el);
  }

  function stripTrackContent(t, keepDevices) {
    for (const tag of ['AudioClip', 'MidiClip']) for (const c of desc(t, tag)) remove(c);
    const env = path(t, 'AutomationEnvelopes', 'Envelopes');
    if (env) for (const e of kids(env)) remove(e);
    if (!keepDevices) { const d = trackDeviceList(t); if (d) for (const e of kids(d)) remove(e); }
    // Clip envelopes and take lanes are gone with their clips; reset the remembered name.
    setVal(path(t, 'Name', 'MemorizedFirstClipName'), '');
    setVal(child(t, 'Freeze'), 'false');
    setVal(child(t, 'TrackGroupId'), '-1');
    const mixer = trackMixer(t);
    if (mixer) {
      setVal(path(mixer, 'Volume', 'Manual'), 1);
      setVal(path(mixer, 'Pan', 'Manual'), 0);
      setVal(path(mixer, 'Speaker', 'Manual'), 'true');
      for (const h of kids(child(mixer, 'Sends'))) setVal(path(h, 'Send', 'Manual'), '0.0003162277571');
    }
  }

  const TEMPLATE_RECIPES = {
    beat: {
      label: 'Beat production', tempo: 140, sig: [4, 4],
      tracks: [
        { name: 'Drums', type: 'midi', role: 'drums' }, { name: 'Hats', type: 'midi', role: 'drums' }, { name: 'Perc', type: 'midi', role: 'perc' },
        { name: '808', type: 'midi', role: 'bass' }, { name: 'Keys', type: 'midi', role: 'keys' }, { name: 'Lead', type: 'midi', role: 'synth' },
        { name: 'Pad', type: 'midi', role: 'pad' }, { name: 'Samples', type: 'audio', role: 'fx' }, { name: 'Vox', type: 'audio', role: 'vocals' },
        { name: 'FX', type: 'audio', role: 'fx' }, { name: 'Reference', type: 'audio', role: 'ref' },
      ],
      returns: ['Reverb', 'Delay'],
      locators: [['Intro', 1], ['Hook', 9], ['Verse 1', 17], ['Hook', 33], ['Verse 2', 41], ['Hook', 57], ['Outro', 65]],
    },
    band: {
      label: 'Band recording', tempo: 120, sig: [4, 4],
      tracks: [
        { name: 'Kick', type: 'audio', role: 'drums' }, { name: 'Snare', type: 'audio', role: 'drums' }, { name: 'Overheads', type: 'audio', role: 'drums' },
        { name: 'Room', type: 'audio', role: 'drums' }, { name: 'Bass DI', type: 'audio', role: 'bass' }, { name: 'Guitar L', type: 'audio', role: 'guitar' },
        { name: 'Guitar R', type: 'audio', role: 'guitar' }, { name: 'Keys', type: 'audio', role: 'keys' }, { name: 'Lead Vox', type: 'audio', role: 'vocals' },
        { name: 'Backing Vox', type: 'audio', role: 'vocals' }, { name: 'Click', type: 'audio', role: 'ref' },
      ],
      returns: ['Room Verb', 'Plate'],
      locators: [['Intro', 1], ['Verse 1', 5], ['Chorus 1', 21], ['Verse 2', 29], ['Chorus 2', 45], ['Bridge', 53], ['Chorus 3', 61], ['Outro', 77]],
    },
    electronic: {
      label: 'Electronic and dance', tempo: 124, sig: [4, 4],
      tracks: [
        { name: 'Kick', type: 'midi', role: 'drums' }, { name: 'Clap', type: 'midi', role: 'drums' }, { name: 'Hats', type: 'midi', role: 'drums' },
        { name: 'Perc', type: 'midi', role: 'perc' }, { name: 'Bass', type: 'midi', role: 'bass' }, { name: 'Chords', type: 'midi', role: 'keys' },
        { name: 'Lead', type: 'midi', role: 'synth' }, { name: 'Pad', type: 'midi', role: 'pad' }, { name: 'Vocal Chops', type: 'audio', role: 'vocals' },
        { name: 'Risers', type: 'audio', role: 'fx' }, { name: 'Impacts', type: 'audio', role: 'fx' }, { name: 'Reference', type: 'audio', role: 'ref' },
      ],
      returns: ['Reverb', 'Delay'],
      locators: [['Intro', 1], ['Build', 17], ['Drop', 33], ['Break', 65], ['Build 2', 81], ['Drop 2', 97], ['Outro', 129]],
    },
    songwriting: {
      label: 'Songwriting sketch', tempo: 96, sig: [4, 4],
      tracks: [
        { name: 'Guide Vox', type: 'audio', role: 'vocals' }, { name: 'Acoustic', type: 'audio', role: 'guitar' }, { name: 'Piano', type: 'midi', role: 'keys' },
        { name: 'Drums', type: 'midi', role: 'drums' }, { name: 'Bass', type: 'midi', role: 'bass' }, { name: 'Ideas', type: 'audio', role: 'fx' },
      ],
      returns: ['Reverb', 'Delay'],
      locators: [['Verse', 1], ['Pre', 9], ['Chorus', 13], ['Verse 2', 21], ['Chorus 2', 33], ['Bridge', 41], ['Last Chorus', 49]],
    },
    mixing: {
      label: 'Mixing stems', tempo: 120, sig: [4, 4],
      tracks: [
        { name: 'Drums', type: 'audio', role: 'drums' }, { name: 'Perc', type: 'audio', role: 'perc' }, { name: 'Bass', type: 'audio', role: 'bass' },
        { name: 'Music', type: 'audio', role: 'keys' }, { name: 'Synths', type: 'audio', role: 'synth' }, { name: 'Vocals', type: 'audio', role: 'vocals' },
        { name: 'FX', type: 'audio', role: 'fx' }, { name: 'Reference', type: 'audio', role: 'ref' },
      ],
      returns: ['Short Verb', 'Long Verb'],
      locators: [],
    },
    podcast: {
      label: 'Podcast and voice-over', tempo: 120, sig: [4, 4],
      tracks: [
        { name: 'Host', type: 'audio', role: 'vocals' }, { name: 'Guest', type: 'audio', role: 'vocals' }, { name: 'Music Bed', type: 'audio', role: 'keys' },
        { name: 'Stings', type: 'audio', role: 'fx' }, { name: 'Room Tone', type: 'audio', role: 'ref' },
      ],
      returns: ['Room', 'Slap'],
      locators: [['Intro', 1], ['Segment 1', 9], ['Break', 65], ['Segment 2', 69], ['Outro', 129]],
    },
  };

  /*
   * spec = {
   *   tempo, sig: [num, den],
   *   tracks: [{ name, type: 'midi'|'audio', color (palette index) | role }],
   *   returns: [names...]  (renames the base set's returns, in order; extra names are ignored),
   *   locators: [[name, bar]],
   *   keepDevices: bool  (keep the devices on the tracks we copy from),
   * }
   * The base document must hold at least one MIDI track and one audio track that are
   * not inside a group; Live's own default set does. Returns, the Main track and scenes
   * come from the base set unchanged except for names.
   */
  function buildTemplate(doc, spec) {
    const ver = version(doc);
    if (ver.major && ver.major < 10) throw new Error('The template builder needs a set saved in Live 10, 11 or 12.');
    const ls = liveSet(doc);
    const tracksEl = child(ls, 'Tracks');
    const existing = trackList(ls);
    const pick = (tag) => existing.find((t) => t.nodeName === tag && pathVal(t, 'TrackGroupId') === '-1') || existing.find((t) => t.nodeName === tag);
    const seeds = { midi: pick('MidiTrack'), audio: pick('AudioTrack') };
    const needed = new Set(spec.tracks.map((t) => t.type));
    for (const k of needed) if (!seeds[k]) throw new Error(`The starting set has no ${k === 'midi' ? 'MIDI' : 'audio'} track to copy. Start from Live's default set, or any set with at least one ${k === 'midi' ? 'MIDI' : 'audio'} track.`);
    // Seeds are detached copies taken before we remove the originals.
    const seedCopies = {};
    for (const k of Object.keys(seeds)) if (seeds[k]) seedCopies[k] = seeds[k].cloneNode(true);

    const state = { next: Math.max(+pathVal(ls, 'NextPointeeId') || 0, maxPointee(doc.documentElement) + 1) };
    let nextTrackId = 0;
    for (const t of existing) nextTrackId = Math.max(nextTrackId, +t.getAttribute('Id') || 0);
    nextTrackId++;

    // Remove every content track (keep returns), then insert new ones before the first return.
    const returns = existing.filter((t) => t.nodeName === 'ReturnTrack');
    for (const t of existing) if (t.nodeName !== 'ReturnTrack') remove(t);
    const firstReturn = returns[0] || null;
    const indentNode = () => doc.createTextNode('\n\t\t\t');

    const roleColors = Object.fromEntries(ROLES.map((r) => [r.id, r.color]));
    for (const ts of spec.tracks) {
      const t = seedCopies[ts.type].cloneNode(true);
      stripTrackContent(t, !!spec.keepDevices);
      renumberPointees(t, state);
      t.setAttribute('Id', String(nextTrackId++));
      const name = ts.name || (ts.type === 'midi' ? 'MIDI' : 'Audio');
      setVal(path(t, 'Name', 'UserName'), name);
      setVal(path(t, 'Name', 'EffectiveName'), name);
      const color = ts.color != null ? ts.color : roleColors[ts.role];
      if (color != null) setTrackColor(t, color);
      if (firstReturn) { tracksEl.insertBefore(t, firstReturn); tracksEl.insertBefore(indentNode(), firstReturn); }
      else { tracksEl.appendChild(t); }
    }

    (spec.returns || []).forEach((n, i) => {
      const r = returns[i];
      if (!r || !n) return;
      setVal(path(r, 'Name', 'UserName'), n);
      setVal(path(r, 'Name', 'EffectiveName'), n);
    });

    const mixer = trackMixer(mainTrack(ls));
    if (spec.tempo) setVal(path(mixer, 'Tempo', 'Manual'), Math.max(20, Math.min(999, +spec.tempo)));
    if (spec.sig) setVal(path(mixer, 'TimeSignature', 'Manual'), timeSigCode(+spec.sig[0], +spec.sig[1]));

    if (spec.locators) {
      const outer = child(ls, 'Locators');
      const list = outer && child(outer, 'Locators');
      if (list) {
        for (const e of kids(list)) remove(e);
        while (list.firstChild) list.removeChild(list.firstChild);
        const beatsPerBar = spec.sig ? (+spec.sig[0] * 4) / +spec.sig[1] : 4;
        spec.locators.forEach(([name, bar], i) => {
          const l = doc.createElement('Locator');
          l.setAttribute('Id', String(i));
          const add = (tag, v) => { const e = doc.createElement(tag); e.setAttribute('Value', String(v)); l.appendChild(e); };
          add('LomId', 0);
          add('Time', (Math.max(1, +bar) - 1) * beatsPerBar);
          add('Name', name);
          add('Annotation', '');
          add('IsSongStart', 'false');
          list.appendChild(l);
        });
      }
    }

    const np = child(ls, 'NextPointeeId');
    if (np) setVal(np, state.next);
    return { tracks: spec.tracks.length, returnsRenamed: Math.min((spec.returns || []).length, returns.length), returnCount: returns.length };
  }

  // Structural checks a set must pass before we offer it for download.
  function validate(doc) {
    const problems = [];
    const ls = liveSet(doc);
    if (!ls) return ['No LiveSet element.'];
    const ids = new Set();
    let max = 0;
    const walk = (e) => {
      for (let n = e.firstChild; n; n = n.nextSibling) {
        if (n.nodeType !== 1) continue;
        if (POINTEE_RE.test(n.nodeName) && n.hasAttribute('Id')) {
          const id = n.getAttribute('Id');
          if (ids.has(id)) problems.push(`Duplicate automation id ${id} (${n.nodeName}).`);
          ids.add(id);
          max = Math.max(max, +id);
        }
        walk(n);
      }
    };
    walk(doc.documentElement);
    const np = +pathVal(ls, 'NextPointeeId');
    if (np && np <= max) problems.push(`NextPointeeId ${np} is not above the largest id ${max}.`);
    const tids = new Set();
    const tracks = trackList(ls);
    for (const t of tracks) {
      const id = t.getAttribute('Id');
      if (tids.has(id)) problems.push(`Duplicate track id ${id}.`);
      tids.add(id);
    }
    const returnsN = tracks.filter((t) => t.nodeName === 'ReturnTrack').length;
    for (const t of tracks) {
      const n = kids(child(trackMixer(t), 'Sends')).length;
      if (n !== returnsN) problems.push(`Track ${trackName(t).name} has ${n} sends for ${returnsN} returns.`);
      const g = pathVal(t, 'TrackGroupId');
      if (g && g !== '-1' && !tids.has(g) && !tracks.some((x) => x.getAttribute('Id') === g)) problems.push(`Track ${trackName(t).name} points at a missing group ${g}.`);
    }
    return problems;
  }

  // ---------------------------------------------------------------- (de)serialise
  function serialize(doc, XMLSerializerImpl) {
    let s = new XMLSerializerImpl().serializeToString(doc);
    if (!/^<\?xml/.test(s)) s = '<?xml version="1.0" encoding="UTF-8"?>\n' + s;
    // Match Live's own spacing for empty elements (<X Value="1" />) so diffs stay small.
    s = s.replace(/"\/>/g, '" />').replace(/<([A-Za-z][\w.]*)\/>/g, '<$1 />');
    if (!s.endsWith('\n')) s += '\n';
    return s;
  }

  function isGzip(bytes) { return bytes.length > 2 && bytes[0] === 0x1f && bytes[1] === 0x8b; }

  // ---------------------------------------------------------------- exports
  const api = {
    PALETTE, ROLES, ROLE_BY_ID, TEMPLATE_RECIPES, DEVICE_NAMES,
    version, inspect, checkFiles, planOrganise, applyOrganise, buildTemplate, validate, serialize, isGzip,
    classify, suggestName, timeSigFromCode, timeSigCode, toDb, flattenDevices,
    _internal: { kids, child, path, pathVal, desc, trackList, liveSet, maxPointee, paletteFromV10Track, v10TrackFromPalette },
  };
  root.SessionTools = Object.assign(root.SessionTools || {}, { als: api });
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
