'use strict';
const test = require('node:test');
const assert = require('node:assert');
const L = require('../src/loudness.js');

const sine = (fs, f, amp, sec, ph = 0) => {
  const n = Math.round(sec * fs), a = new Float32Array(n);
  for (let i = 0; i < n; i++) a[i] = amp * Math.sin(2 * Math.PI * f * i / fs + ph);
  return a;
};
const near = (a, b, tol, msg) => assert.ok(Math.abs(a - b) <= tol, `${msg}: ${a} vs ${b}`);

test('EBU 3341 case 1: stereo 1 kHz at -23 dBFS reads -23 LUFS', () => {
  for (const fs of [44100, 48000, 96000]) {
    const A = 10 ** (-23 / 20);
    const m = L.analyse({ sampleRate: fs, channels: [sine(fs, 1000, A, 20), sine(fs, 1000, A, 20)] });
    near(m.integrated, -23, 0.1, `integrated at ${fs}`);
    near(m.shortTermMax, -23, 0.1, 'short-term max');
    near(m.range, 0, 0.1, 'range');
  }
});

test('EBU 3342 style range: 20 s at -20 then 20 s at -30 gives LRA 10', () => {
  const fs = 48000;
  const a = sine(fs, 1000, 10 ** (-20 / 20), 20), b = sine(fs, 1000, 10 ** (-30 / 20), 20);
  const c = new Float32Array(a.length * 2); c.set(a); c.set(b, a.length);
  near(L.analyse({ sampleRate: fs, channels: [c, c] }).range, 10, 0.2, 'LRA');
});

test('true peak finds the inter-sample peak a sample meter misses', () => {
  const fs = 48000;
  const m = L.analyse({ sampleRate: fs, channels: [sine(fs, fs / 4, 1, 2, Math.PI / 4)] });
  near(m.samplePeak, -3.01, 0.05, 'sample peak');
  near(m.truePeak, 0, 0.3, 'true peak');
});

function wav(channels, fs, bits, float) {
  const n = channels[0].length, bps = bits / 8, size = n * channels.length * bps;
  const b = Buffer.alloc(44 + size);
  b.write('RIFF', 0); b.writeUInt32LE(36 + size, 4); b.write('WAVE', 8); b.write('fmt ', 12);
  b.writeUInt32LE(16, 16); b.writeUInt16LE(float ? 3 : 1, 20); b.writeUInt16LE(channels.length, 22); b.writeUInt32LE(fs, 24);
  b.writeUInt32LE(fs * channels.length * bps, 28); b.writeUInt16LE(channels.length * bps, 32); b.writeUInt16LE(bits, 34);
  b.write('data', 36); b.writeUInt32LE(size, 40);
  let o = 44;
  for (let i = 0; i < n; i++) for (const ch of channels) {
    const v = ch[i];
    if (float) b.writeFloatLE(v, o);
    else if (bits === 16) b.writeInt16LE(Math.round(v * 32767), o);
    else if (bits === 24) b.writeIntLE(Math.round(v * 8388607), o, 3);
    o += bps;
  }
  return b;
}

function aiff(ch, fs) {
  const n = ch.length, size = n * 2;
  const b = Buffer.alloc(12 + 26 + 16 + size);
  b.write('FORM', 0); b.writeUInt32BE(b.length - 8, 4); b.write('AIFF', 8);
  b.write('COMM', 12); b.writeUInt32BE(18, 16); b.writeUInt16BE(1, 20); b.writeUInt32BE(n, 22); b.writeUInt16BE(16, 26);
  // 80-bit extended sample rate
  const e = Math.floor(Math.log2(fs)); b.writeUInt16BE(16383 + e, 28); b.writeUInt32BE(Math.round(fs / 2 ** e * 2 ** 31) >>> 0, 30); b.writeUInt32BE(0, 34);
  b.write('SSND', 38); b.writeUInt32BE(8 + size, 42); b.writeUInt32BE(0, 46); b.writeUInt32BE(0, 50);
  for (let i = 0; i < n; i++) b.writeInt16BE(Math.round(ch[i] * 32767), 54 + i * 2);
  return b;
}

test('WAV (16, 24, float) and AIFF readers give the same loudness', () => {
  const fs = 44100, A = 10 ** (-18 / 20);
  const s = sine(fs, 1000, A, 5);
  const results = [wav([s, s], fs, 16), wav([s, s], fs, 24), wav([s, s], fs, 32, true)].map((buf) => L.analyse(L.decode(buf)));
  for (const m of results) { near(m.integrated, -18, 0.1, 'wav'); assert.strictEqual(m.sampleRate, 44100); }
  const a = L.decode(aiff(s, fs));
  assert.strictEqual(Math.round(a.sampleRate), 44100);
  near(L.analyse(a).integrated, -18 - 3.01, 0.1, 'mono aiff');
});

test('project assessment: target gain, clipping, phase and stem balance', () => {
  const fs = 48000;
  const mix = sine(fs, 1000, 10 ** (-10 / 20), 10);
  const clip = sine(fs, 100, 1.5, 10).map((v) => Math.max(-1, Math.min(1, v)));
  const quiet = sine(fs, 300, 0.05, 10);
  const inv = quiet.map((v) => -v);
  const res = [
    { name: 'Song - Master.wav', metrics: L.analyse({ sampleRate: fs, channels: [mix, mix] }) },
    { name: 'Bass.wav', metrics: L.analyse({ sampleRate: fs, channels: [clip, clip] }) },
    { name: 'Pad.wav', metrics: L.analyse({ sampleRate: fs, channels: [quiet, inv] }) },
  ];
  const a = L.assess(res, 'spotify');
  assert.strictEqual(a.mix, 'Song - Master.wav');
  near(a.gain, -14 - (-10), 0.2, 'gain to target');
  const text = a.notes.map((n) => n.msg).join('\n');
  assert.match(text, /louder than Spotify/);
  assert.match(text, /Bass\.wav has \d+ clipped/);
  assert.match(text, /Pad\.wav is mostly out of phase/);
  assert.deepStrictEqual(a.balance.map((b) => b.name), ['Bass.wav', 'Pad.wav']);
});
