#pragma once
// Tuning Lab engine: scale model, Scala (.scl) parser, key-to-pitch mapping, MPE voice allocator
// and a small preview synth. No JUCE dependency, so it can be unit tested with a plain compiler.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace tuninglab
{
enum Mapping { MapAuto = 0, MapSnap = 1, MapLinear = 2 };

struct Scale
{
    std::string name, category;
    std::vector<double> degrees { 0.0 };   // cents above the tonic, degrees[0] == 0, ascending, all < period
    double period = 1200.0;                // cents (1200 = octave, 1901.955 = tritave, ...)
    int tonic = 0;                         // suggested tonic pitch class (0 = C)
    bool preferLinear = false;             // Auto mapping uses Linear when true
    int size() const { return (int) degrees.size(); }
};

// ---------- scale construction ----------
inline double ratioToCents (double r) { return 1200.0 * std::log2 (r); }

inline Scale makeScale (const char* name, const char* cat, std::vector<double> degreesCents, double period = 1200.0, int tonic = 0, bool linear = false)
{
    Scale s; s.name = name; s.category = cat; s.degrees = std::move (degreesCents); s.period = period; s.tonic = tonic; s.preferLinear = linear;
    return s;
}
inline Scale makeEdo (int n, const char* name, const char* cat, double period = 1200.0, bool linear = true)
{
    std::vector<double> d; for (int i = 0; i < n; ++i) d.push_back (period * i / n);
    return makeScale (name, cat, d, period, 0, linear);
}
inline Scale makeRatios (const char* name, const char* cat, std::vector<double> ratios, double periodRatio = 2.0, int tonic = 0, bool linear = false)
{
    std::vector<double> d; for (double r : ratios) d.push_back (ratioToCents (r));
    return makeScale (name, cat, d, ratioToCents (periodRatio), tonic, linear);
}

inline const std::vector<Scale>& getScalePresets()
{
    static const std::vector<Scale> p = []
    {
        std::vector<Scale> v;
        // Equal temperament and historical 12-note tunings (Snap with 12 notes = direct key mapping)
        v.push_back (makeEdo (12, "12-TET (standard)", "Temperaments", 1200.0, false));
        v.push_back (makeRatios ("Just intonation 5-limit", "Temperaments", { 1, 16.0/15, 9.0/8, 6.0/5, 5.0/4, 4.0/3, 45.0/32, 3.0/2, 8.0/5, 5.0/3, 9.0/5, 15.0/8 }));
        v.push_back (makeRatios ("Pythagorean", "Temperaments", { 1, 256.0/243, 9.0/8, 32.0/27, 81.0/64, 4.0/3, 729.0/512, 3.0/2, 128.0/81, 27.0/16, 16.0/9, 243.0/128 }));
        v.push_back (makeScale ("Quarter-comma meantone", "Temperaments", { 0, 76.049, 193.157, 310.265, 386.314, 503.422, 579.471, 696.578, 772.627, 889.735, 1006.843, 1082.892 }));
        v.push_back (makeScale ("Werckmeister III", "Temperaments", { 0, 90.225, 192.18, 294.135, 390.225, 498.045, 588.27, 696.09, 792.18, 888.27, 996.09, 1092.18 }));
        v.push_back (makeScale ("Kirnberger III", "Temperaments", { 0, 90.225, 193.157, 294.135, 386.314, 498.045, 590.224, 696.578, 792.18, 889.735, 996.09, 1088.269 }));
        // Equal divisions
        v.push_back (makeEdo (19, "19-EDO", "Equal divisions"));
        v.push_back (makeEdo (22, "22-EDO (shruti-like)", "Equal divisions"));
        v.push_back (makeEdo (24, "24-EDO (quarter tones)", "Equal divisions"));
        v.push_back (makeEdo (31, "31-EDO", "Equal divisions"));
        v.push_back (makeEdo (17, "17-EDO", "Equal divisions"));
        v.push_back (makeEdo (34, "34-EDO", "Equal divisions"));
        v.push_back (makeEdo (41, "41-EDO", "Equal divisions"));
        v.push_back (makeEdo (53, "53-EDO (Turkish/Holdrian comma)", "Equal divisions"));
        v.push_back (makeEdo (13, "Bohlen-Pierce (13 per tritave)", "Equal divisions", ratioToCents (3.0), true));
        // Arabic maqamat (24-EDO values; quarter tones are 50 cents). Tonic defaults to D, the traditional Rast/Bayati-on-D choice.
        v.push_back (makeScale ("Maqam Rast", "Maqam", { 0, 200, 350, 500, 700, 900, 1050 }, 1200.0, 2));
        v.push_back (makeScale ("Maqam Bayati", "Maqam", { 0, 150, 300, 500, 700, 800, 1000 }, 1200.0, 2));
        v.push_back (makeScale ("Maqam Hijaz", "Maqam", { 0, 100, 400, 500, 700, 800, 1000 }, 1200.0, 2));
        v.push_back (makeScale ("Maqam Saba", "Maqam", { 0, 150, 300, 400, 700, 800, 1000 }, 1200.0, 2));
        v.push_back (makeScale ("Maqam Sikah", "Maqam", { 0, 150, 350, 500, 700, 850, 1050 }, 1200.0, 4));
        v.push_back (makeScale ("Maqam Nahawand", "Maqam", { 0, 200, 300, 500, 700, 800, 1100 }, 1200.0, 0));
        v.push_back (makeScale ("Maqam Kurd", "Maqam", { 0, 100, 300, 500, 700, 800, 1000 }, 1200.0, 2));
        v.push_back (makeScale ("Maqam Ajam", "Maqam", { 0, 200, 400, 500, 700, 900, 1100 }, 1200.0, 10));
        v.push_back (makeScale ("Maqam Nawa Athar", "Maqam", { 0, 200, 300, 600, 700, 800, 1100 }, 1200.0, 0));
        // Just-intonation raga scales
        v.push_back (makeRatios ("Raga Bhairav (just)", "Raga", { 1, 16.0/15, 5.0/4, 4.0/3, 3.0/2, 8.0/5, 15.0/8 }));
        v.push_back (makeRatios ("Raga Yaman (just)", "Raga", { 1, 9.0/8, 5.0/4, 45.0/32, 3.0/2, 5.0/3, 15.0/8 }));
        v.push_back (makeRatios ("Raga Todi (just)", "Raga", { 1, 16.0/15, 6.0/5, 45.0/32, 3.0/2, 8.0/5, 15.0/8 }));
        v.push_back (makeRatios ("Raga Kafi (just)", "Raga", { 1, 9.0/8, 6.0/5, 4.0/3, 3.0/2, 5.0/3, 9.0/5 }));
        // Other world and experimental
        v.push_back (makeScale ("Gamelan slendro (approx.)", "World", { 0, 231, 474, 717, 955 }));
        v.push_back (makeScale ("Gamelan pelog (approx.)", "World", { 0, 120, 258, 539, 675, 785, 943 }));
        v.push_back (makeRatios ("Harmonic series 8-15", "World", { 1, 9.0/8, 5.0/4, 11.0/8, 3.0/2, 13.0/8, 7.0/4, 15.0/8 }));
        v.push_back (makeRatios ("Ptolemy intense diatonic", "World", { 1, 9.0/8, 5.0/4, 4.0/3, 3.0/2, 5.0/3, 15.0/8 }));
        return v;
    }();
    return p;
}

// ---------- Scala (.scl) parser ----------
inline bool parseScala (const std::string& text, Scale& out)
{
    std::vector<std::string> lines;
    {
        std::string cur;
        for (char c : text + "\n")
        {
            if (c == '\r') continue;
            if (c == '\n') { if (cur.empty() || cur[0] != '!') lines.push_back (cur); cur.clear(); }
            else cur.push_back (c);
        }
    }
    if (lines.size() < 2) return false;
    const std::string desc = lines[0];
    char* e = nullptr;
    const long count = std::strtol (lines[1].c_str(), &e, 10);
    if (e == lines[1].c_str() || count < 1 || count > 256 || (int) lines.size() < 2 + count) return false;
    std::vector<double> vals;
    for (long i = 0; i < count; ++i)
    {
        std::string l = lines[(size_t) (2 + i)];
        size_t a = l.find_first_not_of (" \t");
        if (a == std::string::npos) return false;
        l = l.substr (a);
        double cents = 0;
        const char* s = l.c_str(); char* end = nullptr;
        const double first = std::strtod (s, &end);
        if (end == s) return false;
        const std::string token = l.substr (0, l.find_first_of (" \t"));
        if (token.find ('.') != std::string::npos) cents = first;   // contains a decimal point: cents
        else
        {
            double den = 1;
            if (*end == '/') { char* e2 = nullptr; den = std::strtod (end + 1, &e2); if (e2 == end + 1 || den <= 0) return false; }
            if (first <= 0) return false;
            cents = ratioToCents (first / den);
        }
        if (! std::isfinite (cents)) return false;
        vals.push_back (cents);
    }
    const double period = vals.back();
    if (period <= 0.0) return false;
    std::vector<double> deg { 0.0 };
    for (size_t i = 0; i + 1 < vals.size(); ++i)
    {
        if (vals[i] < 0.0 || vals[i] >= period) return false;
        if (vals[i] > 0.0) deg.push_back (vals[i]);
    }
    std::sort (deg.begin(), deg.end());
    deg.erase (std::unique (deg.begin(), deg.end()), deg.end());
    out.name = desc.empty() ? "Custom scale" : desc.substr (0, 60);
    out.category = "Custom"; out.degrees = deg; out.period = period; out.tonic = 0; out.preferLinear = (int) deg.size() > 12;
    return true;
}

// ---------- key to pitch mapping ----------
struct MapParams { int tonic = 0; int mapping = MapAuto; double refCents = 0.0, fineCents = 0.0; };

inline int floorDiv (int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }

// Returns the (fractional) 12-TET MIDI note number the incoming key should sound at.
// The key at 60 + tonic is the tonic; it sounds at its ordinary pitch (plus reference/fine offsets).
inline double mapNote (const Scale& s, int note, const MapParams& m, int* degreeOut = nullptr)
{
    const int anchor = 60 + m.tonic, k = note - anchor, n = s.size();
    const bool linear = m.mapping == MapLinear || (m.mapping == MapAuto && s.preferLinear);
    double cents; int degree;
    if (linear || n == 12)
    {
        const int oct = floorDiv (k, n), idx = k - oct * n;
        cents = oct * s.period + s.degrees[(size_t) idx]; degree = idx;
    }
    else
    {   // Snap: nearest scale degree to the key's 12-TET position within the period
        const double c = k * 100.0, oct = std::floor (c / s.period), w = c - oct * s.period;
        double best = s.period; int bi = 0; double bd = std::abs (w - s.period);
        for (int i = 0; i < n; ++i) { const double d = std::abs (w - s.degrees[(size_t) i]); if (d < bd) { bd = d; best = s.degrees[(size_t) i]; bi = i; } }
        cents = oct * s.period + best; degree = bi;
    }
    if (degreeOut) *degreeOut = degree;
    return anchor + (cents + m.refCents + m.fineCents) / 100.0;
}

// ---------- MPE voice allocator ----------
enum class Ev { NoteOn, NoteOff, Bend, ChanPressure, PolyPressure, CC };

inline int encodeBend (double semis, int rangeSemis)
{
    const double v = 8192.0 + semis / (double) rangeSemis * 8192.0;
    return (int) std::lround (std::min (16383.0, std::max (0.0, v)));
}

class Retuner
{
public:
    static constexpr int kMembers = 15;   // MPE lower zone: master = channel 1, members = 2..16
    struct Voice { bool active = false; int inChan = 0, inNote = 0, outChan = 2, outNote = 0; double tuneSemis = 0; uint64_t age = 0; };

    void setBendRange (int r) { bendRange = std::max (1, r); }
    int getBendRange() const { return bendRange; }
    const std::array<Voice, kMembers>& voices() const { return v; }

    // emit (sample, Ev, channel 1..16, d1, d2)
    template <class Emit> void noteOn (int sample, int inChan, int note, int vel, const Scale& s, const MapParams& m, Emit&& emit, double* targetOut = nullptr, int* degreeOut = nullptr)
    {
        noteOff (sample, inChan, note, 0, emit);
        int idx = -1;
        for (int i = 0; i < kMembers; ++i) { const int j = (next + i) % kMembers; if (! v[(size_t) j].active) { idx = j; break; } }
        if (idx < 0)
        {   // steal the oldest voice
            idx = 0; for (int i = 1; i < kMembers; ++i) if (v[(size_t) i].age < v[(size_t) idx].age) idx = i;
            emit (sample, Ev::NoteOff, v[(size_t) idx].outChan, v[(size_t) idx].outNote, 0);
        }
        next = (idx + 1) % kMembers;
        const double target = mapNote (s, note, m, degreeOut);
        if (targetOut) *targetOut = target;
        const int base = std::min (127, std::max (0, (int) std::lround (target)));
        auto& vo = v[(size_t) idx];
        vo.active = true; vo.inChan = inChan; vo.inNote = note; vo.outChan = idx + 2; vo.outNote = base; vo.tuneSemis = target - base; vo.age = ++counter;
        emit (sample, Ev::Bend, vo.outChan, encodeBend (vo.tuneSemis + wheel, bendRange), 0);
        emit (sample, Ev::NoteOn, vo.outChan, base, vel);
    }
    template <class Emit> void noteOff (int sample, int inChan, int note, int vel, Emit&& emit)
    {
        for (auto& vo : v)
            if (vo.active && vo.inChan == inChan && vo.inNote == note) { emit (sample, Ev::NoteOff, vo.outChan, vo.outNote, vel); vo.active = false; }
    }
    template <class Emit> void setWheel (int sample, double semis, Emit&& emit)
    {
        wheel = semis;
        for (auto& vo : v) if (vo.active) emit (sample, Ev::Bend, vo.outChan, encodeBend (vo.tuneSemis + wheel, bendRange), 0);
    }
    template <class Emit> void polyPressure (int sample, int inChan, int note, int value, Emit&& emit)
    {
        for (auto& vo : v) if (vo.active && vo.inChan == inChan && vo.inNote == note) emit (sample, Ev::ChanPressure, vo.outChan, value, 0);
    }
    template <class Emit> void allNotesOff (int sample, Emit&& emit)
    {
        for (auto& vo : v) if (vo.active) { emit (sample, Ev::NoteOff, vo.outChan, vo.outNote, 0); vo.active = false; }
    }
    // MPE lower zone with 15 members plus per-channel pitch bend range.
    template <class Emit> void sendConfig (int sample, Emit&& emit) const
    {
        auto rpn = [&] (int ch, int msb, int lsb, int dataMsb)
        {
            emit (sample, Ev::CC, ch, 101, msb); emit (sample, Ev::CC, ch, 100, lsb);
            emit (sample, Ev::CC, ch, 6, dataMsb); emit (sample, Ev::CC, ch, 38, 0);
            emit (sample, Ev::CC, ch, 101, 127); emit (sample, Ev::CC, ch, 100, 127);
        };
        rpn (1, 0, 6, kMembers);          // MPE configuration: lower zone, 15 member channels
        rpn (1, 0, 0, 2);                 // master bend range 2 semitones
        for (int ch = 2; ch <= 16; ++ch) rpn (ch, 0, 0, std::min (127, bendRange));
    }
    void reset() { for (auto& vo : v) vo.active = false; wheel = 0; next = 0; }
    double getWheel() const { return wheel; }

private:
    std::array<Voice, kMembers> v {};
    uint64_t counter = 0; int next = 0, bendRange = 48; double wheel = 0;
};

// ---------- preview synth (plays the exact tuned pitch so the plug-in is usable on its own) ----------
class PreviewSynth
{
public:
    static constexpr int kVoices = 16;
    void prepare (double rate) { sr = rate; for (auto& x : v) x = Voice(); }
    void noteOn (int note, double midiTarget, float vel)
    {
        int idx = -1;
        for (int i = 0; i < kVoices; ++i) if (! v[(size_t) i].on) { idx = i; break; }
        if (idx < 0) { idx = 0; for (int i = 1; i < kVoices; ++i) if (v[(size_t) i].age < v[(size_t) idx].age) idx = i; }
        v[(size_t) idx] = { true, false, note, midiTarget, 0.0, 0.f, vel, ++counter };
    }
    void noteOff (int note) { for (auto& x : v) if (x.on && ! x.rel && x.note == note) x.rel = true; }
    void allOff() { for (auto& x : v) if (x.on) x.rel = true; }
    void setWheel (double semis) { wheel = semis; }
    void render (float* l, float* r, int n, float gain)
    {
        const float atk = (float) (1.0 / (0.004 * sr)), rel = std::exp (-1.f / (float) (0.15 * sr));
        for (auto& x : v)
        {
            if (! x.on) continue;
            const double inc = 440.0 * std::pow (2.0, (x.target + wheel - 69.0) / 12.0) / sr;
            for (int i = 0; i < n; ++i)
            {
                if (x.rel) { x.env *= rel; if (x.env < 1e-4f) { x.on = false; break; } }
                else if (x.env < 1.f) x.env = std::min (1.f, x.env + atk);
                const float p = (float) (x.phase * 6.283185307179586);
                const float s = (std::sin (p) + 0.35f * std::sin (2.f * p) + 0.18f * std::sin (3.f * p) + 0.08f * std::sin (4.f * p)) * 0.55f;
                const float o = s * x.env * x.vel * gain;
                l[i] += o; r[i] += o;
                x.phase += inc; if (x.phase >= 1.0) x.phase -= 1.0;
            }
        }
    }
private:
    struct Voice { bool on = false, rel = false; int note = 0; double target = 60.0, phase = 0.0; float env = 0.f, vel = 0.f; uint64_t age = 0; };
    std::array<Voice, kVoices> v {};
    double sr = 44100, wheel = 0; uint64_t counter = 0;
};
} // namespace tuninglab
