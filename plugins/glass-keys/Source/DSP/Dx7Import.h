// Glass Keys - DX-style patch import (no JUCE). Reads DX7 voice data and maps it onto a Glass Keys Patch.
//
// Accepted input: single-voice SysEx (VCED, 155 data bytes), 32-voice bank SysEx (VMEM, 4096 data bytes),
// several SysEx messages in one file, or the same data without the SysEx framing (155, 128 or 4096 bytes).
// The mapping is an approximation of the sound, not a bit-exact DX7 emulation: see the README for what carries over.
#pragma once
#include "Patch.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gk
{
// One DX voice in unpacked form (the VCED layout, values as stored in the synth).
struct DxOp
{
    int r[4] {}, l[4] {};
    int bp = 0, ld = 0, rd = 0, lc = 0, rc = 0, rs = 0, ams = 0, kvs = 0, ol = 0, mode = 0, fc = 0, ff = 0, det = 7;
};
struct DxVoice
{
    DxOp op[6];            // op[0] is operator 1 (our A) ... op[5] is operator 6 (our F)
    int pr[4] {}, pl[4] {};
    int alg = 0, fb = 0, oks = 0, lfs = 0, lfd = 0, lpmd = 0, lamd = 0, lks = 0, lfw = 0, lpms = 0, trnsp = 24;
    std::string name;
};

struct DxImportResult
{
    std::vector<DxVoice> voices;
    bool checksumOk = true; // false if any SysEx checksum did not match (the voices are still returned)
    std::string error;      // set when nothing could be read
};

namespace dx
{
inline int clampi (int v, int lo, int hi) { return std::max (lo, std::min (hi, v)); }

inline std::string cleanName (const uint8_t* p)
{
    std::string n;
    for (int i = 0; i < 10; ++i) { const uint8_t c = p[i] & 0x7f; n.push_back (c >= 32 && c < 127 ? (char) c : ' '); }
    while (! n.empty() && n.back() == ' ') n.pop_back();
    size_t k = 0; while (k < n.size() && n[k] == ' ') ++k;
    n = n.substr (k);
    return n.empty() ? "DX Voice" : n;
}

// 155-byte unpacked voice
inline DxVoice parseVced (const uint8_t* d)
{
    DxVoice v;
    for (int k = 0; k < 6; ++k) // the data lists operator 6 first
    {
        const uint8_t* s = d + k * 21;
        DxOp& o = v.op[5 - k];
        for (int i = 0; i < 4; ++i) { o.r[i] = clampi (s[i], 0, 99); o.l[i] = clampi (s[4 + i], 0, 99); }
        o.bp = clampi (s[8], 0, 99); o.ld = clampi (s[9], 0, 99); o.rd = clampi (s[10], 0, 99);
        o.lc = clampi (s[11], 0, 3); o.rc = clampi (s[12], 0, 3); o.rs = clampi (s[13], 0, 7);
        o.ams = clampi (s[14], 0, 3); o.kvs = clampi (s[15], 0, 7); o.ol = clampi (s[16], 0, 99);
        o.mode = clampi (s[17], 0, 1); o.fc = clampi (s[18], 0, 31); o.ff = clampi (s[19], 0, 99); o.det = clampi (s[20], 0, 14);
    }
    for (int i = 0; i < 4; ++i) { v.pr[i] = clampi (d[126 + i], 0, 99); v.pl[i] = clampi (d[130 + i], 0, 99); }
    v.alg = clampi (d[134], 0, 31); v.fb = clampi (d[135], 0, 7); v.oks = d[136] & 1;
    v.lfs = clampi (d[137], 0, 99); v.lfd = clampi (d[138], 0, 99); v.lpmd = clampi (d[139], 0, 99); v.lamd = clampi (d[140], 0, 99);
    v.lks = d[141] & 1; v.lfw = clampi (d[142], 0, 5); v.lpms = clampi (d[143], 0, 7); v.trnsp = clampi (d[144], 0, 48);
    v.name = cleanName (d + 145);
    return v;
}

// 128-byte packed voice (one entry of a 32-voice bank)
inline DxVoice parseVmem (const uint8_t* d)
{
    uint8_t u[155] = {};
    for (int k = 0; k < 6; ++k)
    {
        const uint8_t* s = d + k * 17; uint8_t* o = u + k * 21;
        for (int i = 0; i < 8; ++i) o[i] = s[i] & 0x7f;
        o[8] = s[8] & 0x7f; o[9] = s[9] & 0x7f; o[10] = s[10] & 0x7f;
        o[11] = s[11] & 3; o[12] = (s[11] >> 2) & 3;
        o[13] = s[12] & 7; o[20] = (s[12] >> 3) & 15;
        o[14] = s[13] & 3; o[15] = (s[13] >> 2) & 7;
        o[16] = s[14] & 0x7f; o[17] = s[15] & 1; o[18] = (s[15] >> 1) & 31; o[19] = s[16] & 0x7f;
    }
    for (int i = 0; i < 8; ++i) u[126 + i] = d[102 + i] & 0x7f;
    u[134] = d[110] & 31; u[135] = d[111] & 7; u[136] = (d[111] >> 3) & 1;
    u[137] = d[112] & 0x7f; u[138] = d[113] & 0x7f; u[139] = d[114] & 0x7f; u[140] = d[115] & 0x7f;
    u[141] = d[116] & 1; u[142] = (d[116] >> 1) & 7; u[143] = (d[116] >> 4) & 7;
    u[144] = d[117] & 0x7f;
    for (int i = 0; i < 10; ++i) u[145 + i] = d[118 + i];
    return parseVced (u);
}

inline bool checksumMatches (const uint8_t* data, size_t n, uint8_t cs)
{
    int sum = 0; for (size_t i = 0; i < n; ++i) sum += data[i];
    return (uint8_t) ((-sum) & 0x7f) == (cs & 0x7f);
}
} // namespace dx

// Parses a whole file. Never reads outside [data, data + size).
inline DxImportResult importDx7 (const uint8_t* data, size_t size)
{
    DxImportResult res;
    if (data == nullptr || size == 0) { res.error = "The file is empty."; return res; }

    auto addBank = [&] (const uint8_t* p) { for (int i = 0; i < 32; ++i) res.voices.push_back (dx::parseVmem (p + i * 128)); };

    if (data[0] == 0xF0)
    {
        size_t pos = 0;
        while (pos < size)
        {
            while (pos < size && data[pos] != 0xF0) ++pos;
            if (pos >= size) break;
            size_t end = pos + 1; while (end < size && data[end] != 0xF7) ++end;
            const uint8_t* m = data + pos; const size_t len = end - pos; // F7 (if present) is at m[len]
            pos = end + 1;
            if (len < 6 || m[1] != 0x43 || (m[2] & 0xf0) != 0x00) continue; // not a Yamaha data dump
            const int fmt = m[3];
            const size_t count = ((size_t) (m[4] & 0x7f) << 7) | (m[5] & 0x7f);
            if (fmt == 0 && count == 155 && len >= 6 + 155 + 1)
            {
                res.voices.push_back (dx::parseVced (m + 6));
                if (! dx::checksumMatches (m + 6, 155, m[6 + 155])) res.checksumOk = false;
            }
            else if (fmt == 9 && count == 4096 && len >= 6 + 4096 + 1)
            {
                addBank (m + 6);
                if (! dx::checksumMatches (m + 6, 4096, m[6 + 4096])) res.checksumOk = false;
            }
        }
        if (res.voices.empty()) res.error = "No DX7 voice or bank dump found in this SysEx file (only DX7 single-voice and 32-voice dumps are read).";
        return res;
    }
    if (size == 4096) addBank (data);
    else if (size == 128) res.voices.push_back (dx::parseVmem (data));
    else if (size == 155) res.voices.push_back (dx::parseVced (data));
    else res.error = "This does not look like DX7 data (expected a .syx dump, or 128, 155 or 4096 raw bytes).";
    return res;
}

// ---- mapping onto Glass Keys ----
namespace dx
{
// DX output/envelope levels are roughly 0.75 dB per step below 99.
inline float levelToGain (int l) { return l <= 0 ? 0.f : std::pow (10.f, -(99 - l) * 0.75f / 20.f); }
// DX rates: 99 is near-instant, every step down is about 1/7 of an octave of time.
inline float rateToSeconds (int r) { return 0.004f * std::exp2 ((99 - r) * 0.14f); }
} // namespace dx

inline Patch dxToPatch (const DxVoice& v)
{
    Patch p;
    p.g (Algo) = (float) (kNumClassicAlgos + dx::clampi (v.alg, 0, 31));
    p.g (Feedback) = (float) v.fb / 7.f;
    p.g (Bright) = 0.5f; p.g (Glass) = 0.f; p.g (Decay) = 0.5f; p.g (Click) = 0.f;
    p.g (FltType) = 0.f;
    p.g (Transpose) = (float) (v.trnsp - 24);
    p.g (Master) = -9.f;

    for (int i = 0; i < kNumOps; ++i)
    {
        const DxOp& o = v.op[i];
        // level: output level times the envelope's peak level
        const int peak = std::max (o.l[0], std::max (o.l[1], o.l[2]));
        p.op (i, OLevel) = std::min (1.f, dx::levelToGain (o.ol) * dx::levelToGain (peak));
        if (o.mode == 0)
        {
            const float base = o.fc == 0 ? 0.5f : (float) o.fc;
            float ratio = base * (1.f + (float) o.ff / 100.f) * std::exp2 ((float) (o.det - 7) * 2.5f / 1200.f);
            ratio = std::max (0.25f, std::min (33.f, ratio));
            int best = 0;
            for (int k = 0; k < kNumRatios; ++k) if (std::fabs (ratioTable()[k] - ratio) < std::fabs (ratioTable()[best] - ratio)) best = k;
            p.op (i, OFixed) = 0.f;
            p.op (i, OCoarse) = (float) best;
            p.op (i, OFine) = std::max (-1.f, std::min (1.f, ratio - ratioTable()[best]));
        }
        else
        {
            const float hz = std::pow (10.f, (float) (o.fc & 3) + (float) o.ff / 100.f);
            p.op (i, OFixed) = 1.f;
            p.op (i, OFixedHz) = std::max (1.f, std::min (8000.f, hz));
        }
        p.op (i, OWave) = 0.f; // the DX7 only has sine
        p.op (i, OVel) = (float) o.kvs / 7.f;
        p.op (i, OKey) = 0.f;
        p.op (i, OAm) = (float) o.ams / 3.f * (float) v.lamd / 99.f;

        // 4-rate / 4-level envelope -> attack / decay / sustain / release
        const float attack = 0.25f * dx::rateToSeconds (o.r[0]);
        const bool decayOnR2 = o.l[1] < o.l[0] - 10;
        const float decay = dx::rateToSeconds (decayOnR2 ? o.r[1] : o.r[2]);
        const float sus = dx::levelToGain (o.l[2]) / std::max (0.01f, dx::levelToGain (peak));
        p.op (i, OA) = std::max (0.001f, std::min (10.f, attack));
        p.op (i, OD) = std::max (0.005f, std::min (10.f, decay));
        p.op (i, OS) = std::min (1.f, sus);
        p.op (i, OR_) = std::max (0.01f, std::min (10.f, dx::rateToSeconds (o.r[3])));
    }

    // LFO
    const float lfs = (float) v.lfs / 99.f;
    p.g (LfoRate) = std::max (0.05f, 20.f * std::pow (lfs, 1.7f));
    static const int shapeMap[6] = { 1, 2, 2, 3, 0, 4 }; // triangle, saw down, saw up, square, sine, S&H
    p.g (LfoShape) = (float) shapeMap[dx::clampi (v.lfw, 0, 5)];
    p.g (LfoFade) = (float) v.lfd / 99.f * 3.f;
    p.g (LfoPitch) = std::min (2.f, (float) v.lpmd / 99.f * std::pow ((float) v.lpms / 7.f, 1.5f) * 2.f);
    p.g (LfoFm) = 0.f; p.g (LfoFilt) = 0.f; p.g (LfoAmp) = 0.f;

    // pitch envelope: only the first move (level 1 -> final level) is kept
    const int dl = v.pl[0] - v.pl[3];
    if (dl != 0)
    {
        p.g (PEnvAmt) = std::max (-24.f, std::min (24.f, (float) dl / 50.f * 24.f));
        p.g (PEnvTime) = std::max (0.005f, std::min (4.f, dx::rateToSeconds (v.pr[0]) * 0.5f));
    }
    else p.g (PEnvAmt) = 0.f;
    return p;
}
} // namespace gk
