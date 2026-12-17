/*
 * Session Tools: loudness measurement (ITU-R BS.1770-4 / EBU R128) for exported
 * mixdowns and stems, plus WAV and AIFF readers so the numbers come from the exact
 * samples Live wrote, at the file's own sample rate.
 */
(function (root) {
  'use strict';

  // ---------------------------------------------------------------- file readers
  function ascii(dv, o, n) { let s = ''; for (let i = 0; i < n; i++) s += String.fromCharCode(dv.getUint8(o + i)); return s; }

  function decodeWav(buf) {
    const dv = new DataView(buf.buffer || buf, buf.byteOffset || 0, buf.byteLength);
    const riff = ascii(dv, 0, 4);
    if ((riff !== 'RIFF' && riff !== 'RF64') || ascii(dv, 8, 4) !== 'WAVE') return null;
    let o = 12, fmt = null, data = null, ds64Size = null;
    while (o + 8 <= dv.byteLength) {
      const id = ascii(dv, o, 4);
      let size = dv.getUint32(o + 4, true);
      if (id === 'ds64') ds64Size = Number(dv.getBigUint64(o + 16, true));
      if (id === 'data' && size === 0xffffffff && ds64Size != null) size = ds64Size;
      if (id === 'fmt ') {
        let format = dv.getUint16(o + 8, true);
        const channels = dv.getUint16(o + 10, true);
        const sampleRate = dv.getUint32(o + 12, true);
        const bits = dv.getUint16(o + 22, true);
        if (format === 0xfffe && size >= 40) format = dv.getUint16(o + 32, true);
        fmt = { format, channels, sampleRate, bits };
      } else if (id === 'data') {
        data = { offset: o + 8, size: Math.min(size, dv.byteLength - o - 8) };
        if (fmt) break;
      }
      o += 8 + size + (size & 1);
    }
    if (!fmt || !data) throw new Error('WAV file has no fmt or data chunk.');
    return readPcm(dv, data.offset, data.size, fmt.channels, fmt.bits, fmt.format === 3, true, fmt.sampleRate);
  }

  function readExtended(dv, o) {
    // 80-bit IEEE 754 extended, used by AIFF for the sample rate.
    const exp = dv.getUint16(o) & 0x7fff;
    const hi = dv.getUint32(o + 2), lo = dv.getUint32(o + 6);
    if (!exp && !hi && !lo) return 0;
    return (hi * 2 ** 32 + lo) * 2 ** (exp - 16383 - 63);
  }

  function decodeAiff(buf) {
    const dv = new DataView(buf.buffer || buf, buf.byteOffset || 0, buf.byteLength);
    if (ascii(dv, 0, 4) !== 'FORM') return null;
    const kind = ascii(dv, 8, 4);
    if (kind !== 'AIFF' && kind !== 'AIFC') return null;
    let o = 12, comm = null, ssnd = null;
    while (o + 8 <= dv.byteLength) {
      const id = ascii(dv, o, 4);
      const size = dv.getUint32(o + 4);
      if (id === 'COMM') {
        const channels = dv.getUint16(o + 8);
        const bits = dv.getUint16(o + 14);
        const sampleRate = readExtended(dv, o + 16);
        let comp = 'NONE';
        if (kind === 'AIFC' && size >= 22) comp = ascii(dv, o + 26, 4);
        comm = { channels, bits, sampleRate, comp };
      } else if (id === 'SSND') {
        const offset = dv.getUint32(o + 8);
        ssnd = { offset: o + 16 + offset, size: Math.min(size - 8 - offset, dv.byteLength - o - 16 - offset) };
      }
      o += 8 + size + (size & 1);
    }
    if (!comm || !ssnd) throw new Error('AIFF file has no COMM or SSND chunk.');
    const c = comm.comp.toLowerCase();
    const little = c === 'sowt';
    const float = c === 'fl32' || c === 'fl64';
    if (!['none', 'sowt', 'fl32', 'fl64', 'in24', 'in32', 'twos'].includes(c)) throw new Error(`AIFF compression "${comm.comp}" is not supported.`);
    return readPcm(dv, ssnd.offset, ssnd.size, comm.channels, c === 'fl64' ? 64 : c === 'fl32' ? 32 : comm.bits, float, little, comm.sampleRate);
  }

  function readPcm(dv, offset, size, channels, bits, float, little, sampleRate) {
    const bps = Math.ceil(bits / 8);
    const frames = Math.floor(size / (bps * channels));
    const out = [];
    for (let c = 0; c < channels; c++) out.push(new Float32Array(frames));
    let o = offset;
    for (let i = 0; i < frames; i++) {
      for (let c = 0; c < channels; c++) {
        let v;
        if (float) v = bps === 8 ? dv.getFloat64(o, little) : dv.getFloat32(o, little);
        else if (bps === 1) v = (dv.getUint8(o) - 128) / 128; // 8-bit WAV is unsigned
        else if (bps === 2) v = dv.getInt16(o, little) / 32768;
        else if (bps === 3) {
          const b0 = dv.getUint8(o), b1 = dv.getUint8(o + 1), b2 = dv.getUint8(o + 2);
          let x = little ? (b0 | (b1 << 8) | (b2 << 16)) : ((b0 << 16) | (b1 << 8) | b2);
          if (x & 0x800000) x -= 0x1000000;
          v = x / 8388608;
        } else v = dv.getInt32(o, little) / 2147483648;
        out[c][i] = v;
        o += bps;
      }
    }
    return { sampleRate, channels: out, bits, float };
  }

  function decode(buf) {
    return decodeWav(buf) || decodeAiff(buf);
  }

  // ---------------------------------------------------------------- filters
  // K-weighting for any sample rate (the same derivation libebur128 uses).
  function kWeighting(fs) {
    let f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    let K = Math.tan(Math.PI * f0 / fs);
    const Vh = Math.pow(10, G / 20), Vb = Math.pow(Vh, 0.4996667741545416);
    let a0 = 1 + K / Q + K * K;
    const pre = {
      b: [(Vh + Vb * K / Q + K * K) / a0, 2 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0],
      a: [2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0],
    };
    f0 = 38.13547087602444; Q = 0.5003270373238773;
    K = Math.tan(Math.PI * f0 / fs);
    a0 = 1 + K / Q + K * K;
    const rlb = { b: [1, -2, 1], a: [2 * (K * K - 1) / a0, (1 - K / Q + K * K) / a0] };
    return [pre, rlb];
  }

  // 4x oversampled true peak with a windowed-sinc interpolator (48 taps, 12 per phase).
  let tpCache = null;
  function truePeakTaps() {
    if (tpCache) return tpCache;
    const L = 4, N = 48, taps = [];
    for (let p = 0; p < L; p++) {
      const ph = [];
      for (let k = 0; k < N / L; k++) {
        const n = k * L + p - (N - 1) / 2 + 0.5;
        const t = n / L;
        const sinc = t === 0 ? 1 : Math.sin(Math.PI * t) / (Math.PI * t);
        const w = 0.5 * (1 - Math.cos((2 * Math.PI * (k * L + p + 0.5)) / N));
        ph.push(sinc * w);
      }
      const sum = ph.reduce((a, b) => a + b, 0);
      taps.push(ph.map((v) => v / sum));
    }
    tpCache = taps;
    return taps;
  }

  function truePeak(x) {
    const taps = truePeakTaps();
    const M = taps[0].length;
    let peak = 0;
    for (let i = 0; i < x.length; i++) {
      const a = Math.abs(x[i]);
      if (a > peak) peak = a;
    }
    // Only interpolate around loud samples: the oversampled peak can exceed a sample by
    // a few dB at most, so samples quieter than peak - 6 dB cannot hold it.
    const floor = peak * 0.5;
    let tp = peak;
    for (let i = M; i < x.length; i++) {
      if (Math.abs(x[i - (M >> 1)]) < floor) continue;
      for (let p = 0; p < 4; p++) {
        const h = taps[p];
        let s = 0;
        for (let k = 0; k < M; k++) s += h[k] * x[i - k];
        const a = Math.abs(s);
        if (a > tp) tp = a;
      }
    }
    return { samplePeak: peak, truePeak: tp };
  }

  // ---------------------------------------------------------------- measurement
  const lufs = (ms) => (ms > 0 ? -0.691 + 10 * Math.log10(ms) : -Infinity);
  const db = (v) => (v > 0 ? 20 * Math.log10(v) : -Infinity);

  // Energy of each 100 ms segment, K-weighted and summed over channels. Momentary
  // (400 ms) and short-term (3 s) blocks with a 100 ms hop are sums of these, so the
  // filtered signal never has to be stored.
  function segmentEnergies(chans, fs) {
    const [pre, rlb] = kWeighting(fs);
    const H = Math.round(0.1 * fs);
    const nSeg = Math.floor(chans[0].length / H);
    const seg = new Float64Array(nSeg);
    chans.forEach((x, c) => {
      const w = chans.length > 3 && c >= 3 ? 1.41 : 1;
      let x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
      const [b0, b1, b2] = pre.b, [a1, a2] = pre.a, [c1, c2] = rlb.a;
      for (let k = 0; k < nSeg; k++) {
        let e = 0;
        for (let i = k * H, end = i + H; i < end; i++) {
          const v = x[i];
          const y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
          x2 = x1; x1 = v; y2 = y1; y1 = y;
          const z = y - 2 * u1 + u2 - c1 * z1 - c2 * z2;
          u2 = u1; u1 = y; z2 = z1; z1 = z;
          e += z * z;
        }
        seg[k] += w * e;
      }
    });
    return { seg, H };
  }

  function blockPowers(segs, n) {
    const { seg, H } = segs;
    const out = [];
    let acc = 0;
    for (let k = 0; k < seg.length; k++) {
      acc += seg[k];
      if (k >= n) acc -= seg[k - n];
      if (k >= n - 1) out.push(Math.max(0, acc) / (n * H));
    }
    return out;
  }

  function gatedLoudness(powers) {
    const abs = powers.filter((z) => lufs(z) > -70);
    if (!abs.length) return -Infinity;
    const mean = abs.reduce((a, b) => a + b, 0) / abs.length;
    const rel = lufs(mean) - 10;
    const g = abs.filter((z) => lufs(z) > rel);
    return lufs(g.reduce((a, b) => a + b, 0) / g.length);
  }

  function loudnessRange(shortPowers) {
    const abs = shortPowers.filter((z) => lufs(z) > -70);
    if (abs.length < 2) return 0;
    const mean = abs.reduce((a, b) => a + b, 0) / abs.length;
    const rel = lufs(mean) - 20;
    const vals = abs.map(lufs).filter((l) => l > rel).sort((a, b) => a - b);
    if (vals.length < 2) return 0;
    const q = (p) => vals[Math.min(vals.length - 1, Math.max(0, Math.round(p * (vals.length - 1))))];
    return q(0.95) - q(0.10);
  }

  function analyse(audio) {
    const fs = audio.sampleRate;
    const chans = audio.channels.slice(0, 5);
    const segs = segmentEnergies(chans, fs);
    const momentary = blockPowers(segs, 4);
    const short = blockPowers(segs, 30);
    const integrated = gatedLoudness(momentary);
    let tp = 0, sp = 0, clipped = 0, dcMax = 0, rms = 0;
    for (const c of chans) {
      const r = truePeak(c);
      tp = Math.max(tp, r.truePeak); sp = Math.max(sp, r.samplePeak);
      let run = 0, sum = 0, sq = 0;
      for (let i = 0; i < c.length; i++) {
        const v = c[i];
        sum += v; sq += v * v;
        if (Math.abs(v) >= 0.9999) { run++; if (run === 3) clipped++; } else run = 0;
      }
      dcMax = Math.max(dcMax, Math.abs(sum / Math.max(1, c.length)));
      rms = Math.max(rms, Math.sqrt(sq / Math.max(1, c.length)));
    }
    let correlation = null;
    if (chans.length === 2) {
      let lr = 0, ll = 0, rr = 0;
      const [L, R] = chans;
      for (let i = 0; i < L.length; i++) { lr += L[i] * R[i]; ll += L[i] * L[i]; rr += R[i] * R[i]; }
      correlation = ll > 0 && rr > 0 ? lr / Math.sqrt(ll * rr) : null;
    }
    // Low-end mono check: correlation below 150 Hz, where phase problems hurt most.
    let lowCorrelation = null;
    if (chans.length === 2) {
      const lp = lowpass(150, fs);
      const [b0, b1, b2] = lp.b, [a1, a2] = lp.a;
      const [X, Y] = chans;
      let lr = 0, ll = 0, rr = 0, p1 = 0, p2 = 0, q1 = 0, q2 = 0, r1 = 0, r2 = 0, s1 = 0, s2 = 0;
      for (let i = 0; i < X.length; i++) {
        const l = b0 * X[i] + b1 * p1 + b2 * p2 - a1 * q1 - a2 * q2; p2 = p1; p1 = X[i]; q2 = q1; q1 = l;
        const r = b0 * Y[i] + b1 * r1 + b2 * r2 - a1 * s1 - a2 * s2; r2 = r1; r1 = Y[i]; s2 = s1; s1 = r;
        lr += l * r; ll += l * l; rr += r * r;
      }
      lowCorrelation = ll > 1e-9 && rr > 1e-9 ? lr / Math.sqrt(ll * rr) : null;
    }
    const intLufs = integrated;
    return {
      sampleRate: fs,
      channels: chans.length,
      seconds: chans[0].length / fs,
      bits: audio.bits,
      integrated: intLufs,
      momentaryMax: momentary.length ? Math.max(...momentary.map(lufs)) : -Infinity,
      shortTermMax: short.length ? Math.max(...short.map(lufs)) : -Infinity,
      range: loudnessRange(short),
      truePeak: db(tp),
      samplePeak: db(sp),
      plr: Number.isFinite(intLufs) ? db(tp) - intLufs : null,
      rms: db(rms),
      clippedRuns: clipped,
      dcOffset: dcMax,
      correlation,
      lowCorrelation,
      silent: !Number.isFinite(intLufs) || sp < 1e-4,
    };
  }

  function lowpass(fc, fs) {
    const w = 2 * Math.PI * fc / fs, c = Math.cos(w), al = Math.sin(w) / (2 * Math.SQRT1_2);
    const a0 = 1 + al;
    return { b: [(1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0], a: [-2 * c / a0, (1 - al) / a0] };
  }

  // ---------------------------------------------------------------- project assessment
  const TARGETS = {
    spotify: { label: 'Spotify, YouTube, Tidal', lufs: -14, tp: -1 },
    apple: { label: 'Apple Music', lufs: -16, tp: -1 },
    club: { label: 'Club and DJ masters', lufs: -9, tp: -0.3 },
    soundcloud: { label: 'SoundCloud and Bandcamp (loud)', lufs: -11, tp: -1 },
    podcast: { label: 'Podcast (spoken word)', lufs: -16, tp: -1.5 },
    broadcast: { label: 'Broadcast (EBU R128)', lufs: -23, tp: -1 },
    premaster: { label: 'Pre-master for a mastering engineer', lufs: null, tp: -6 },
  };

  const MIX_RE = /(master|mixdown|mix|final|bounce|print|full)/i;

  // results: [{ name, metrics }]. Picks the mixdown, then checks it against the
  // target and checks every stem for problems that show up across the project.
  function assess(results, targetId, mixName) {
    const target = TARGETS[targetId] || TARGETS.spotify;
    const ok = results.filter((r) => r.metrics);
    let mix = mixName ? ok.find((r) => r.name === mixName) : null;
    if (!mix) {
      const named = ok.filter((r) => MIX_RE.test(r.name));
      mix = (named.length ? named : ok.length === 1 ? ok : []).sort((a, b) => b.metrics.integrated - a.metrics.integrated)[0] || null;
    }
    const stems = ok.filter((r) => r !== mix);
    const notes = [];
    const add = (level, msg, who) => notes.push({ level, msg, who: who || null });

    if (mix) {
      const m = mix.metrics;
      if (target.lufs != null && Number.isFinite(m.integrated)) {
        const diff = m.integrated - target.lufs;
        if (diff > 1) add('info', `${mix.name} is ${diff.toFixed(1)} LU louder than ${target.label} (${target.lufs} LUFS). Those services turn it down by about ${diff.toFixed(1)} dB, so extra limiting buys nothing there.`, mix.name);
        else if (diff < -1) add('warn', `${mix.name} is ${(-diff).toFixed(1)} LU quieter than ${target.label} (${target.lufs} LUFS). Raise it by about ${(-diff).toFixed(1)} dB, keeping the true peak under ${target.tp} dBTP.`, mix.name);
        else add('ok', `${mix.name} sits on the ${target.label} target (${m.integrated.toFixed(1)} LUFS against ${target.lufs}).`, mix.name);
      }
      if (m.truePeak > target.tp) add('error', `${mix.name} peaks at ${m.truePeak.toFixed(1)} dBTP, above the ${target.tp} dBTP ceiling. Lower the limiter ceiling or the output.`, mix.name);
      if (targetId === 'premaster' && Number.isFinite(m.truePeak) && m.truePeak < -12) add('info', `${mix.name} peaks at ${m.truePeak.toFixed(1)} dBTP. A pre-master around -6 dBTP is easier to work with.`, mix.name);
      if (m.plr != null && m.plr < 6 && targetId !== 'club') add('warn', `${mix.name} has a peak-to-loudness ratio of ${m.plr.toFixed(1)} dB, which usually means heavy limiting. Above 8 dB keeps more punch.`, mix.name);
      if (m.lowCorrelation != null && m.lowCorrelation < 0.5) add('warn', `The low end of ${mix.name} is wide or out of phase below 150 Hz (correlation ${m.lowCorrelation.toFixed(2)}). It can thin out in mono and on club systems.`, mix.name);
    } else if (ok.length) {
      add('info', 'No mixdown found among these files. Name the full mix with "mix" or "master" in it, or pick it from the list, to check it against the target.');
    }

    for (const r of ok) {
      const m = r.metrics;
      if (m.clippedRuns) add('error', `${r.name} has ${m.clippedRuns} clipped section${m.clippedRuns > 1 ? 's' : ''} (3 or more samples at full scale in a row).`, r.name);
      if (m.silent) add('warn', `${r.name} is silent or nearly silent.`, r.name);
      if (m.dcOffset > 0.005) add('warn', `${r.name} has a DC offset of ${(m.dcOffset * 100).toFixed(2)}%. A high-pass filter or Utility's DC filter removes it.`, r.name);
      if (m.correlation != null && m.correlation < 0) add('warn', `${r.name} is mostly out of phase between left and right (correlation ${m.correlation.toFixed(2)}). It will cancel in mono.`, r.name);
    }
    if (mix) {
      for (const s of stems) {
        if (s.metrics.truePeak > 0) add('warn', `${s.name} peaks above 0 dBTP (${s.metrics.truePeak.toFixed(1)}). Stems for a mix engineer are safer peaking under -3 dBTP.`, s.name);
        if (Number.isFinite(s.metrics.integrated) && s.metrics.integrated > mix.metrics.integrated + 0.5) add('info', `${s.name} measures louder than the mixdown, which suggests the mix bus or a group is pulling it down a lot.`, s.name);
      }
    }
    const rates = new Set(ok.map((r) => r.metrics.sampleRate));
    if (rates.size > 1) add('warn', `The files use different sample rates (${Array.from(rates).join(', ')} Hz). Export everything from Live at one rate.`);
    const lens = ok.filter((r) => !r.metrics.silent).map((r) => r.metrics.seconds);
    if (lens.length > 1 && Math.max(...lens) - Math.min(...lens) > 0.05) add('info', 'The files are not all the same length. Stems exported together from Live line up from bar 1; different lengths usually mean they came from different exports.');

    // Stem balance: share of each stem in the summed loudness.
    const balance = stems.filter((s) => Number.isFinite(s.metrics.integrated)).map((s) => ({ name: s.name, lufs: s.metrics.integrated }));
    const total = balance.reduce((a, b) => a + Math.pow(10, b.lufs / 10), 0);
    for (const b of balance) b.share = total ? Math.pow(10, b.lufs / 10) / total : 0;
    balance.sort((a, b) => b.lufs - a.lufs);

    const gain = mix && target.lufs != null && Number.isFinite(mix.metrics.integrated) ? target.lufs - mix.metrics.integrated : null;
    const headroomAfterGain = gain != null ? target.tp - (mix.metrics.truePeak + gain) : null;
    return { target, mix: mix ? mix.name : null, gain, headroomAfterGain, notes, balance };
  }

  const api = { decode, decodeWav, decodeAiff, analyse, assess, TARGETS, kWeighting, truePeak };
  root.SessionTools = Object.assign(root.SessionTools || {}, { loudness: api });
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
})(typeof globalThis !== 'undefined' ? globalThis : this);
