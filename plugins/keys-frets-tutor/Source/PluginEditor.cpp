#include "PluginEditor.h"
#include <set>

namespace
{
const juce::Colour bg (0xff10151c), panel (0xff18202b), panel2 (0xff202a38), accent (0xff2ec4b6), good (0xff3ddc84), bad (0xffff5c5c),
                   dim (0xff8b98a8), text (0xffe8eef5), amber (0xffffb347), wood (0xff2b1f17);

juce::Font F (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

std::vector<std::string> pcNames (int root, int scale)    // pitch class -> spelled name within the scale (others use the key's accidentals)
{
    std::vector<std::string> n (12);
    const bool fl = kft::keyPrefersFlats (root, kft::isMinorish (scale));
    for (int pc = 0; pc < 12; ++pc) n[(size_t) pc] = kft::noteName (pc, fl);
    const auto sp = kft::spellScale (root, scale); const auto pcs = kft::scalePcs (root, scale);
    for (size_t i = 0; i < pcs.size(); ++i) n[(size_t) pcs[i]] = sp[i];
    return n;
}

const char* scaleBlurb (int s)
{
    static const char* b[] = {
        "Bright and settled: whole, whole, half, whole, whole, whole, half.",
        "Minor with a natural 6th. Cool and funky: jazz, funk, Santana.",
        "Minor with a flat 2nd. Dark, Spanish and metal flavour.",
        "Major with a raised 4th. Dreamy, floating, film-score lift.",
        "Major with a flat 7th. Rock, blues, folk and Celtic tunes.",
        "The relative minor of the major scale a minor third up. Serious and sad.",
        "Flat 2nd and flat 5th. Unstable; the tonic chord is diminished.",
        "Natural minor with a raised 7th: a strong pull back to the tonic.",
        "Minor with raised 6th and 7th (jazz minor). Smooth and modern.",
        "Phrygian with a major 3rd. Flamenco and Middle-Eastern colour.",
        "Five notes, no half steps. Country, pop and folk melodies.",
        "The home base of rock and blues solos.",
        "Minor pentatonic plus the flat 5th, the blue note.",
        "Six equal whole steps. Dreamy and without a tonic pull.",
        "Alternating whole and half steps. Tense; fits dominant chords.",
    };
    return b[s];
}

std::string intervalFormula (int scale)
{
    const auto& st = kft::scales()[(size_t) scale].steps;
    std::string s;
    for (size_t i = 0; i < st.size(); ++i)
    {
        const int d = (i + 1 < st.size() ? st[i + 1] : 12) - st[i];
        s += std::string (i ? " " : "") + (d == 1 ? "H" : d == 2 ? "W" : d == 3 ? "W+H" : std::to_string (d));
    }
    return s;
}

std::string heldNames (const std::vector<int>& v, bool flats)
{
    std::string s; for (int m : v) s += (s.empty() ? "" : " ") + kft::midiName (m, flats);
    return s;
}
}

// ======================================================================================================
// Piano keyboard: shows what you play, and plays when clicked.
class PianoView : public juce::Component
{
public:
    explicit PianoView (TutorProcessor& pr) : p (pr) {}
    int flashNote = -1, flashTicks = 0, flashResult = 0;
    static constexpr int Lo = 36, Hi = 96;

    static bool isBlack (int m) { const int pc = m % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
    int whiteCount() const { int n = 0; for (int m = Lo; m <= Hi; ++m) if (! isBlack (m)) ++n; return n; }
    juce::Rectangle<float> keyRect (int m) const
    {
        const float ww = (float) getWidth() / (float) whiteCount(), h = (float) getHeight();
        int wi = 0; for (int i = Lo; i < m; ++i) if (! isBlack (i)) ++wi;
        if (! isBlack (m)) return { wi * ww, 0.f, ww, h };
        return { wi * ww - ww * 0.3f, 0.f, ww * 0.6f, h * 0.62f };
    }
    void paint (juce::Graphics& g) override
    {
        const auto held = p.heldNotes();
        const bool explore = ! p.quiz();
        const int root = p.keyRoot(), sc = p.scaleIndex();
        auto fill = [&] (int m, bool black)
        {
            juce::Colour c = black ? juce::Colour (0xff1b232e) : juce::Colour (0xffe9edf2);
            if (explore && kft::inScale (m, root, sc)) c = kft::mod12 (m - root) == 0 ? amber.withMultipliedBrightness (black ? 0.8f : 1.f)
                                                           : (black ? juce::Colour (0xff23808a) : juce::Colour (0xffa6e4de));
            if (std::find (held.begin(), held.end(), m) != held.end()) c = accent;
            if (flashTicks > 0 && m == flashNote) c = flashResult == 2 ? bad : good;
            return c;
        };
        for (int m = Lo; m <= Hi; ++m)
            if (! isBlack (m))
            {
                auto r = keyRect (m);
                g.setColour (fill (m, false)); g.fillRect (r.reduced (0.5f));
                if (m % 12 == 0) { g.setColour (juce::Colours::black.withAlpha (0.55f)); g.setFont (F (10.f)); g.drawText ("C" + juce::String (m / 12 - 1), r.withTrimmedTop (r.getHeight() - 16.f).toNearestInt(), juce::Justification::centred); }
            }
        for (int m = Lo; m <= Hi; ++m)
            if (isBlack (m)) { auto r = keyRect (m); g.setColour (fill (m, true)); g.fillRect (r); g.setColour (juce::Colours::black); g.drawRect (r, 1.f); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int m = Lo; m <= Hi; ++m) if (isBlack (m) && keyRect (m).contains (e.position)) { p.clickNote (m); return; }
        for (int m = Lo; m <= Hi; ++m) if (! isBlack (m) && keyRect (m).contains (e.position)) { p.clickNote (m); return; }
    }
private:
    TutorProcessor& p;
};

// ======================================================================================================
// Fretboard for guitar, bass or ukulele: shows scale tones (Explore) and played notes; click to play a fret.
class FretView : public juce::Component
{
public:
    explicit FretView (TutorProcessor& pr) : p (pr) {}
    int flashTicks = 0, flashStr = -1, flashFret = -1, flashResult = 0;

    int numStrings() const { return (int) kft::tunings()[(size_t) p.opts().tuning].strings.size(); }
    float fretEdge (int f) const
    {
        const float x0 = nutX(), x1 = (float) getWidth() - 14.f;
        return x0 + (x1 - x0) * (1.f - std::pow (2.f, -(float) f / 12.f)) / (1.f - std::pow (2.f, -(float) kft::NumFrets / 12.f));
    }
    float nutX() const { return 66.f; }
    float mx (float x) const { return p.leftHanded() ? (float) getWidth() - x : x; }
    float fretCentre (int f) const { return f == 0 ? nutX() - 16.f : (fretEdge (f - 1) + fretEdge (f)) * 0.5f; }
    float stringY (int s) const { const int ns = numStrings(); return 16.f + ((float) getHeight() - 38.f) * ((float) s + 0.5f) / (float) ns; }

    void paint (juce::Graphics& g) override
    {
        const int ns = numStrings(), tu = p.opts().tuning;
        const auto& strs = kft::tunings()[(size_t) tu].strings;
        const float w = (float) getWidth(), h = (float) getHeight();
        g.setColour (wood); g.fillRoundedRectangle (mx (nutX()) < w / 2 ? nutX() : 0.f, 6.f, w - (mx (nutX()) < w / 2 ? nutX() : 0.f) - 4.f, h - 28.f, 4.f);
        if (p.leftHanded()) { g.setColour (wood); g.fillRoundedRectangle (4.f, 6.f, nutX() - 4.f + (w - mx (nutX())) - 4.f, h - 28.f, 4.f); }
        // markers
        g.setColour (juce::Colour (0xff4a3a2c));
        for (int f : { 3, 5, 7, 9, 12, 15 })
        {
            const float cx = mx (fretCentre (f)), cy = (stringY (0) + stringY (ns - 1)) * 0.5f;
            if (f == 12) { g.fillEllipse (cx - 5.f, cy - (stringY (1) - stringY (0)) - 5.f, 10.f, 10.f); g.fillEllipse (cx - 5.f, cy + (stringY (1) - stringY (0)) - 5.f, 10.f, 10.f); }
            else g.fillEllipse (cx - 5.f, cy - 5.f, 10.f, 10.f);
            g.setColour (dim); g.setFont (F (10.f)); g.drawText (juce::String (f), juce::Rectangle<float> (cx - 12.f, h - 20.f, 24.f, 14.f).toNearestInt(), juce::Justification::centred);
            g.setColour (juce::Colour (0xff4a3a2c));
        }
        // frets and nut
        g.setColour (juce::Colour (0xffb9bfc7));
        for (int f = 1; f <= kft::NumFrets; ++f) g.drawLine (mx (fretEdge (f)), stringY (0) - 8.f, mx (fretEdge (f)), stringY (ns - 1) + 8.f, 1.5f);
        g.setColour (juce::Colour (0xffe9e1cf)); g.fillRect (juce::Rectangle<float> (mx (nutX()) - 3.f, stringY (0) - 10.f, 6.f, stringY (ns - 1) - stringY (0) + 20.f));

        const bool explore = ! p.quiz();
        const auto& q = p.q;
        const bool fretQuiz = ! explore && q.valid && q.ex == kft::Fretboard && ! q.done;
        if (fretQuiz && q.kind == kft::FindOnString)
        {
            g.setColour (accent.withAlpha (0.14f));
            g.fillRect (juce::Rectangle<float> (4.f, stringY (q.str) - 11.f, w - 8.f, 22.f));
        }
        // strings
        for (int s = 0; s < ns; ++s)
        {
            g.setColour (juce::Colour (0xffd5d9de).withAlpha (0.85f));
            g.drawLine (p.leftHanded() ? 4.f : 38.f, stringY (s), p.leftHanded() ? w - 38.f : w - 4.f, stringY (s), 1.f + (float) s * (ns > 4 ? 0.35f : 0.5f));
            g.setColour (dim); g.setFont (F (11.f));
            const float lx = p.leftHanded() ? w - 36.f : 2.f;
            g.drawText (juce::String (s + 1) + " " + juce::String (kft::noteName (strs[(size_t) s], false)), juce::Rectangle<float> (lx, stringY (s) - 8.f, 34.f, 16.f).toNearestInt(), juce::Justification::centred);
        }
        // scale tones (Explore)
        const int root = p.keyRoot(), sc = p.scaleIndex();
        const auto names = pcNames (root, sc);
        auto dot = [&] (int s, int f, float r, juce::Colour c, const juce::String& label)
        {
            const float cx = mx (fretCentre (f)), cy = stringY (s);
            g.setColour (c); g.fillEllipse (cx - r, cy - r, 2 * r, 2 * r);
            if (label.isNotEmpty()) { g.setColour (juce::Colours::black.withAlpha (0.85f)); g.setFont (F (r * 1.15f, true)); g.drawText (label, juce::Rectangle<float> (cx - r - 3, cy - r, 2 * r + 6, 2 * r).toNearestInt(), juce::Justification::centred); }
        };
        if (explore)
            for (int s = 0; s < ns; ++s)
                for (int f = 0; f <= kft::NumFrets; ++f)
                {
                    const int pitch = strs[(size_t) s] + f;
                    if (! kft::inScale (pitch, root, sc)) continue;
                    const bool isRoot = kft::mod12 (pitch - root) == 0;
                    dot (s, f, 9.f, isRoot ? amber : accent.withAlpha (0.55f), juce::String (names[(size_t) kft::mod12 (pitch)]));
                }
        // quiz reveal / target
        if (! explore && q.valid && q.ex == kft::Fretboard)
        {
            if (q.kind == kft::IdentifyPosition)
            {
                if (! q.done) { dot (q.str, q.fret, 11.f, juce::Colours::white, "?"); }
                else dot (q.str, q.fret, 11.f, q.correct ? good : bad, juce::String (kft::noteName (q.seq[0], false)));
            }
            else if (q.done)
                for (int f = 0; f <= kft::NumFrets; ++f)
                    if (kft::mod12 (strs[(size_t) q.str] + f - q.seq[0]) == 0) dot (q.str, f, 10.f, good, juce::String (kft::noteName (q.seq[0], false)));
        }
        // played notes: every place the pitch lives on the neck
        for (int m : p.heldNotes())
            for (int s = 0; s < ns; ++s)
            {
                const int f = m - strs[(size_t) s];
                if (f >= 0 && f <= kft::NumFrets) dot (s, f, 10.f, juce::Colour (0xff6ff2e6), juce::String (kft::noteName (m, p.flatsForDisplay())));
            }
        if (flashTicks > 0 && flashStr >= 0) dot (flashStr, flashFret, 11.f, (flashResult == 2 ? bad : good).withAlpha (0.9f), "");
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int ns = numStrings(), tu = p.opts().tuning;
        int best = 0; float bd = 1e9f;
        for (int s = 0; s < ns; ++s) { const float d = std::abs (e.position.y - stringY (s)); if (d < bd) { bd = d; best = s; } }
        const float x = mx (e.position.x);
        int fret = 0;
        if (x >= nutX()) { fret = kft::NumFrets; for (int f = 1; f <= kft::NumFrets; ++f) if (x <= fretEdge (f)) { fret = f; break; } }
        flashStr = best; flashFret = fret; flashTicks = 0;
        p.clickNote (kft::fretPitch (tu, best, fret), best, fret);
    }
private:
    TutorProcessor& p;
};

// ======================================================================================================
// The big teaching view: circle of fifths, scale strip, or staff, depending on the exercise.
class MainView : public juce::Component
{
public:
    explicit MainView (TutorProcessor& pr) : p (pr) {}

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
        switch (p.tab())
        {
            case kft::Circle:    paintCircle (g); break;
            case kft::Scales:    paintScales (g); break;
            case kft::SightRead: paintStaff (g); break;
            default:             paintFretInfo (g); break;
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (p.tab() != kft::Circle) return;
        const auto c = circleCentre(); const auto d = e.position - c;
        const float r = d.getDistanceFromOrigin();
        if (r > Ro || r < Rc) return;
        float ang = std::atan2 (d.x, -d.y); if (ang < 0) ang += juce::MathConstants<float>::twoPi;
        const int pos = (int) std::floor (ang / (juce::MathConstants<float>::twoPi / 12.f) + 0.5f) % 12;
        const bool major = r >= Rm;
        const int pc = major ? kft::circleMajorPc (pos) : kft::circleMinorPc (pos);
        if (! p.quiz())
        {
            if (auto* k = p.apvts.getParameter ("key")) k->setValueNotifyingHost (k->convertTo0to1 ((float) pc));
            if (auto* s = p.apvts.getParameter ("scale")) s->setValueNotifyingHost (s->convertTo0to1 (major ? 0.f : 5.f));
            p.hear();
        }
        else p.clickNote (60 + pc);
    }

private:
    TutorProcessor& p;
    static constexpr float Ro = 116.f, Rm = 80.f, Rc = 50.f;
    juce::Point<float> circleCentre() const { return { 128.f, (float) getHeight() * 0.5f }; }

    void text_ (juce::Graphics& g, const juce::String& s, juce::Rectangle<int> r, float h, juce::Colour c, bool bold = false, juce::Justification j = juce::Justification::topLeft)
    { g.setColour (c); g.setFont (F (h, bold)); g.drawFittedText (s, r, j, 4, 1.f); }

    // ---------- circle of fifths ----------
    void paintCircle (juce::Graphics& g)
    {
        const auto c = circleCentre();
        const bool explore = ! p.quiz();
        const int keyPos = explore ? kft::circlePosOfMajor (kft::isMinorish (p.scaleIndex()) ? kft::mod12 (p.keyRoot() + 3) : p.keyRoot()) : -99;
        const auto& q = p.q;
        const int hi = ! explore && q.valid && q.ex == kft::Circle ? q.circleHi : -99;
        for (int i = 0; i < 12; ++i)
        {
            const float a0 = ((float) i - 0.5f) * juce::MathConstants<float>::twoPi / 12.f + 0.012f, a1 = ((float) i + 0.5f) * juce::MathConstants<float>::twoPi / 12.f - 0.012f;
            for (int ring = 0; ring < 2; ++ring)
            {
                juce::Path pie;
                const float ro = ring == 0 ? Ro : Rm - 2.f, ri = ring == 0 ? Rm : Rc;
                pie.addPieSegment (c.x - ro, c.y - ro, 2 * ro, 2 * ro, a0, a1, ri / ro);
                const int d = std::min (kft::mod12 (i - keyPos), kft::mod12 (keyPos - i));
                juce::Colour col = ring == 0 ? panel2.brighter (0.05f) : panel2.darker (0.25f);
                if (keyPos != -99 && d <= 1) col = col.interpolatedWith (accent, d == 0 ? 0.85f : 0.28f);
                if (hi == i) col = amber.withAlpha (0.9f);
                g.setColour (col); g.fillPath (pie);
                const float am = (float) i * juce::MathConstants<float>::twoPi / 12.f;
                const float rr = ring == 0 ? (Ro + Rm) * 0.5f : (Rm + Rc) * 0.5f;
                const juce::Point<float> pt (c.x + std::sin (am) * rr, c.y - std::cos (am) * rr);
                g.setColour ((keyPos != -99 && d == 0) || hi == i ? bg : text);
                g.setFont (F (ring == 0 ? 15.f : 11.f, ring == 0));
                const auto lab = ring == 0 ? kft::circleMajorLabel (i) : kft::circleMinorLabel (i);
                auto txt = juce::String (lab).replace ("/", "\n");
                if (txt.contains ("\n")) g.setFont (F (ring == 0 ? 11.f : 9.f, ring == 0));
                g.drawText (txt, juce::Rectangle<float> (pt.x - 26, pt.y - 12, 52, 24).toNearestInt(), juce::Justification::centred);
            }
        }
        // centre: key signature of the selected key
        int sig = 0; if (keyPos != -99) sig = kft::signedAccidentals (keyPos);
        g.setColour (bg); g.fillEllipse (c.x - Rc + 4, c.y - Rc + 4, 2 * Rc - 8, 2 * Rc - 8);
        g.setColour (text); g.setFont (F (20.f, true));
        g.drawText (keyPos == -99 ? "?" : juce::String (std::abs (sig)) + (sig > 0 ? " #" : sig < 0 ? " b" : ""), juce::Rectangle<float> (c.x - 30, c.y - 14, 60, 28).toNearestInt(), juce::Justification::centred);

        const int x0 = 268; const int w = getWidth() - x0 - 12;
        if (explore)
        {
            const int root = p.keyRoot(), sc = p.scaleIndex();
            const bool fl = kft::keyPrefersFlats (root, kft::isMinorish (sc));
            text_ (g, juce::String (kft::noteName (root, fl)) + " " + kft::scales()[(size_t) sc].name, { x0, 12, w, 26 }, 22.f, text, true);
            const int rel = kft::isMinorish (sc) ? kft::mod12 (root + 3) : root;
            text_ (g, "Key signature: " + juce::String (kft::keySigText (kft::signedAccidentals (kft::circlePosOfMajor (rel)))), { x0, 42, w, 20 }, 13.f, dim);
            text_ (g, "Click a key on the circle to hear it and explore it. Outer ring: major keys. Inner ring: their relative minors.", { x0, 64, w, 36 }, 12.f, dim);
            // diatonic chords
            const auto& st = kft::scales()[(size_t) sc].steps;
            if (st.size() == 7)
            {
                text_ (g, "Chords in this key", { x0, 108, w, 18 }, 13.f, accent, true);
                for (int d = 0; d < 7; ++d)
                {
                    std::vector<int> v { 60 + kft::mod12 (root + st[(size_t) d]), 0, 0 };
                    v[1] = 60 + kft::mod12 (root + st[(size_t) ((d + 2) % 7)]); v[2] = 60 + kft::mod12 (root + st[(size_t) ((d + 4) % 7)]);
                    std::sort (v.begin(), v.end());
                    const auto ci = kft::detectChord ({ 60 + kft::mod12 (root + st[(size_t) d]), 60 + kft::mod12 (root + st[(size_t) d]) + (kft::mod12 (v[1] - v[0]) == 0 ? 0 : 0), 0 });
                    (void) ci;
                    // build the triad from scale degrees, root first
                    const int r0 = kft::mod12 (root + st[(size_t) d]), t3 = kft::mod12 (root + st[(size_t) ((d + 2) % 7)]), t5 = kft::mod12 (root + st[(size_t) ((d + 4) % 7)]);
                    const auto info = kft::detectChord ({ 48 + r0, 48 + r0 + kft::mod12 (t3 - r0), 48 + r0 + kft::mod12 (t5 - r0) });
                    const int col = d % 4, row = d / 4; const int cw = w / 4;
                    juce::Rectangle<int> r (x0 + col * cw, 130 + row * 52, cw - 6, 46);
                    g.setColour (panel2); g.fillRoundedRectangle (r.toFloat(), 6.f);
                    text_ (g, juce::String (kft::chordName (info, fl)), r.removeFromTop (26), 15.f, text, true, juce::Justification::centred);
                    text_ (g, juce::String (kft::romanNumeral (info, root, sc)), r, 12.f, dim, false, juce::Justification::centred);
                }
            }
        }
        else if (q.valid && q.ex == kft::Circle)
        {
            text_ (g, "Circle of Fifths", { x0, 12, w, 20 }, 13.f, accent, true);
            text_ (g, juce::String (q.prompt), { x0, 38, w, 80 }, 22.f, text, true);
            text_ (g, "Play the note on your keyboard, or click the circle, keys or frets.", { x0, 130, w, 36 }, 12.f, dim);
            if (q.done) text_ (g, juce::String (q.correct ? "Correct" : "Answer") + ": " + p.answerText(), { x0, 170, w, 30 }, 20.f, q.correct ? good : amber, true);
        }
    }

    // ---------- scales and modes ----------
    void paintScales (juce::Graphics& g)
    {
        const bool explore = ! p.quiz();
        const auto& q = p.q;
        const bool quizQ = ! explore && q.valid && q.ex == kft::Scales;
        const int root = quizQ ? q.root : p.keyRoot(), sc = quizQ ? q.scale : p.scaleIndex();
        const bool fl = kft::keyPrefersFlats (root, kft::isMinorish (sc));
        const auto sp = kft::spellScale (root, sc);
        const auto& st = kft::scales()[(size_t) sc].steps;
        const int w = getWidth() - 24;
        if (quizQ) text_ (g, juce::String (q.prompt), { 14, 10, w, 30 }, 21.f, text, true);
        else text_ (g, juce::String (kft::noteName (root, fl)) + " " + kft::scales()[(size_t) sc].name, { 14, 10, w, 30 }, 22.f, text, true);

        std::vector<int> seq;       // pitch classes shown in the strip
        if (quizQ) seq = q.seq; else { seq = kft::scalePcs (root, sc); seq.push_back (root); }
        const int n = (int) seq.size();
        const float cw = std::min (64.f, (float) w / (float) n);
        const float x0 = 12.f + ((float) w - cw * (float) n) * 0.5f;
        const bool desc = quizQ && q.dir == 1;
        for (int i = 0; i < n; ++i)
        {
            juce::Rectangle<float> r (x0 + cw * (float) i + 2.f, 56.f, cw - 4.f, 64.f);
            const bool reached = explore || ! quizQ || i < q.progress || q.done;
            const bool current = quizQ && ! q.done && i == q.progress;
            g.setColour (reached ? (quizQ && q.done && ! q.correct ? panel2 : accent.withAlpha (0.28f)) : panel2);
            if (current) g.setColour (amber.withAlpha (0.4f));
            g.fillRoundedRectangle (r, 6.f);
            // find the degree label of this pitch class
            int deg = -1; for (size_t k = 0; k < st.size(); ++k) if (kft::mod12 (root + st[k]) == seq[(size_t) i]) deg = (int) k;
            g.setColour (reached ? text : dim); g.setFont (F (std::min (18.f, cw * 0.36f), true));
            std::string nm = deg >= 0 ? sp[(size_t) deg] : kft::noteName (seq[(size_t) i], fl);
            g.drawText (reached ? juce::String (nm) : juce::String ("?"), r.toNearestInt().removeFromTop (38), juce::Justification::centred);
            g.setColour (dim); g.setFont (F (11.f));
            g.drawText (deg >= 0 ? juce::String (deg + 1) : juce::String (), r.toNearestInt().removeFromBottom (24), juce::Justification::centred);
        }
        (void) desc;
        if (quizQ)
        {
            text_ (g, "Mistakes: " + juce::String (q.mistakes) + " of 3", { 14, 130, 200, 20 }, 13.f, q.mistakes ? bad : dim);
            if (q.done) text_ (g, juce::String (q.correct ? "Clean run!  " : "Answer: ") + p.answerText(), { 14, 150, w, 30 }, 18.f, q.correct ? good : amber, true);
        }
        else
        {
            // interval row between the cells
            for (size_t i = 0; i < st.size(); ++i)
            {
                const int d = (i + 1 < st.size() ? st[i + 1] : 12) - st[i];
                g.setColour (amber); g.setFont (F (11.f, true));
                g.drawText (d == 1 ? "H" : d == 2 ? "W" : d == 3 ? "W+H" : juce::String (d), juce::Rectangle<float> (x0 + cw * ((float) i + 1) - 14.f, 120.f, 28.f, 16.f).toNearestInt(), juce::Justification::centred);
            }
            text_ (g, juce::String (scaleBlurb (sc)), { 14, 150, w, 36 }, 13.f, dim);
            if (sc >= 1 && sc <= 5)
            {
                static const int parent[] = { 0, 2, 4, 5, 7, 9, 11 };
                const int pr = kft::mod12 (root - parent[sc]);
                text_ (g, juce::String ("Same notes as ") + kft::noteName (pr, kft::keyPrefersFlats (pr, false)) + " major, starting on degree " + juce::String (sc + 1) + ".", { 14, 188, w, 20 }, 13.f, accent);
            }
            text_ (g, "Steps: " + juce::String (intervalFormula (sc)) + "   (W whole, H half)", { 14, 212, w, 20 }, 12.f, dim);
        }
    }

    // ---------- staff ----------
    static float staffY (int clef, int d, float bottomLine, float step)
    {
        const int base = clef == 0 ? 30 : 18;            // diatonic number of the bottom line (E4 / G2)
        return bottomLine - (float) (d - base) * step * 0.5f;
    }
    void drawStaff (juce::Graphics& g, int clef, float bottomLine, float step, float x0, float x1, int keySig)
    {
        g.setColour (juce::Colour (0xffc9d1db));
        for (int i = 0; i < 5; ++i) g.drawLine (x0, bottomLine - step * (float) i, x1, bottomLine - step * (float) i, 1.2f);
        // clef (letter forms descend from the clef shapes)
        g.setFont (juce::Font (juce::FontOptions (step * 4.6f, juce::Font::bold | juce::Font::italic)));
        if (clef == 0) g.drawText ("G", juce::Rectangle<float> (x0 + 2, bottomLine - step * 5.2f, 50, step * 7.5f).toNearestInt(), juce::Justification::centred, false);
        else
        {
            g.drawText ("F", juce::Rectangle<float> (x0 + 2, bottomLine - step * 5.0f, 50, step * 7.5f).toNearestInt(), juce::Justification::centred, false);
            const float cx = x0 + 56; g.fillEllipse (cx, bottomLine - step * 3.4f, 4.f, 4.f); g.fillEllipse (cx, bottomLine - step * 2.4f, 4.f, 4.f);
        }
        // key signature
        const int n = std::abs (keySig);
        for (int i = 0; i < n; ++i)
        {
            const int letter = kft::sigLetter (keySig > 0, i);
            static const int trebleSharpD[] = { 38, 35, 39, 36, 33, 37, 34 }, trebleFlatD[] = { 34, 37, 33, 36, 32, 35, 31 };
            int d = keySig > 0 ? trebleSharpD[i] : trebleFlatD[i];
            (void) letter; if (clef == 1) d -= 14;
            const float y = staffY (clef, d, bottomLine, step);
            g.setFont (F (step * (keySig > 0 ? 2.2f : 1.9f), true)); g.setColour (text);
            g.drawText (keySig > 0 ? "#" : "b", juce::Rectangle<float> (x0 + 76 + (float) i * step * 1.0f, y - step * (keySig > 0 ? 1.1f : 1.35f), step * 1.3f, step * 2.2f).toNearestInt(), juce::Justification::centred, false);
        }
    }
    void drawNote (juce::Graphics& g, int clef, float bottomLine, float step, float x, int d, int acc, juce::Colour c, bool stem = true)
    {
        const float y = staffY (clef, d, bottomLine, step);
        const int base = clef == 0 ? 30 : 18;
        g.setColour (juce::Colour (0xffc9d1db));
        for (int ld = base - 2; ld >= d - (d % 2 == 0 ? 0 : 1) && ld >= d - 1; ld -= 2)         // ledger lines below the staff
            if (d <= base - 2) g.drawLine (x - step * 1.0f, staffY (clef, ld, bottomLine, step), x + step * 1.0f, staffY (clef, ld, bottomLine, step), 1.2f);
        for (int ld = base + 10; ld <= d; ld += 2)                                                   // ... and above
            g.drawLine (x - step * 1.0f, staffY (clef, ld, bottomLine, step), x + step * 1.0f, staffY (clef, ld, bottomLine, step), 1.2f);
        g.setColour (c);
        g.fillEllipse (x - step * 0.62f, y - step * 0.45f, step * 1.24f, step * 0.9f);
        if (stem)
        {
            const bool up = d < base + 4;
            if (up) g.drawLine (x + step * 0.6f, y, x + step * 0.6f, y - step * 3.4f, 1.4f);
            else    g.drawLine (x - step * 0.6f, y, x - step * 0.6f, y + step * 3.4f, 1.4f);
        }
        if (acc != 0)
        {
            const float ax = x - step * 1.9f;
            g.setFont (F (step * 2.4f, true));
            if (acc == 2)   // natural sign
            {
                g.drawLine (ax + 1, y - step * 1.1f, ax + 1, y + step * 0.5f, 1.3f); g.drawLine (ax + 6, y - step * 0.5f, ax + 6, y + step * 1.1f, 1.3f);
                g.drawLine (ax + 1, y - step * 0.15f, ax + 6, y - step * 0.5f, 1.6f); g.drawLine (ax + 1, y + step * 0.5f, ax + 6, y + step * 0.15f, 1.6f);
            }
            else g.drawText (acc > 0 ? "#" : "b", juce::Rectangle<float> (ax - 4, y - step * (acc > 0 ? 1.1f : 1.45f), step * 1.5f, step * 2.2f).toNearestInt(), juce::Justification::centred);
        }
    }
    void paintStaff (juce::Graphics& g)
    {
        const bool explore = ! p.quiz();
        const auto& q = p.q;
        const int w = getWidth();
        if (! explore && q.valid && q.ex == kft::SightRead)
        {
            const float step = 16.f, bottom = 154.f;
            text_ (g, juce::String (q.prompt) + (q.keySig ? juce::String ("   Key signature: ") + juce::String (kft::keySigText (q.keySig)) : juce::String()), { 14, 8, w - 28, 22 }, 13.f, accent, true);
            drawStaff (g, q.clef, bottom, step, 24.f, (float) w - 24.f, q.keySig);
            drawNote (g, q.clef, bottom, step, w * 0.62f, q.diatonic, q.accidental, q.done ? (q.correct ? good : bad) : text);
            text_ (g, q.clef == 0 ? "Treble clef" : "Bass clef", { 14, 218, 200, 20 }, 12.f, dim);
            if (q.done) text_ (g, juce::String (q.correct ? "Correct: " : "It was ") + p.answerText(), { w / 2 - 20, 210, w / 2 - 20, 28 }, 20.f, q.correct ? good : amber, true, juce::Justification::centredRight);
            return;
        }
        // Explore: a live grand staff that reads what you play
        text_ (g, "Live staff: play notes to see them written out", { 14, 8, w - 28, 22 }, 13.f, accent, true);
        const float step = 11.f;
        drawStaff (g, 0, 96.f, step, 24.f, (float) w - 24.f, 0);
        drawStaff (g, 1, 206.f, step, 24.f, (float) w - 24.f, 0);
        const auto held = p.heldNotes();
        const bool fl = p.flatsForDisplay();
        float prevD = -99; int shift = 0;
        for (int m : held)
        {
            const auto sp = kft::spellPc (m, fl);
            const int oct = (m - sp.acc - kft::naturalPc[sp.letter]) / 12 - 1, d = oct * 7 + sp.letter;
            const int clef = m >= 60 ? 0 : 1;
            shift = std::abs ((float) d - prevD) <= 1.f && shift == 0 ? 1 : 0; prevD = (float) d;
            drawNote (g, clef, clef == 0 ? 96.f : 206.f, step, w * 0.55f + (float) shift * step * 1.3f, d, sp.acc, accent, false);
        }
        if (! held.empty())
        {
            text_ (g, juce::String (heldNames (held, fl)), { 14, 232, w - 28, 18 }, 13.f, text);
        }
    }

    void paintFretInfo (juce::Graphics& g)
    {
        const auto& q = p.q; const int w = getWidth();
        if (p.quiz() && q.valid && q.ex == kft::Fretboard)
        {
            text_ (g, juce::String (kft::tunings()[(size_t) q.tuning].name), { 14, 10, w - 28, 20 }, 13.f, accent, true);
            text_ (g, juce::String (q.prompt), { 14, 40, w - 28, 60 }, 30.f, text, true);
            text_ (g, q.kind == kft::FindOnString ? "Click the fret on that string, or play the note on your keyboard (any octave)."
                                                  : "Play the note on your keyboard, or click the matching key on the piano.", { 14, 110, w - 28, 40 }, 13.f, dim);
            if (q.done) text_ (g, juce::String (q.correct ? "Correct: " : "It was ") + p.answerText(), { 14, 170, w - 28, 34 }, 24.f, q.correct ? good : amber, true);
        }
        else
        {
            const int root = p.keyRoot(), sc = p.scaleIndex(); const bool fl = kft::keyPrefersFlats (root, kft::isMinorish (sc));
            text_ (g, juce::String (kft::tunings()[(size_t) p.opts().tuning].name) + "  |  " + kft::noteName (root, fl) + " " + kft::scales()[(size_t) sc].name, { 14, 10, w - 28, 24 }, 20.f, text, true);
            juce::String s; for (auto& n : kft::spellScale (root, sc)) s << n << "  ";
            text_ (g, "Notes: " + s, { 14, 44, w - 28, 24 }, 16.f, accent);
            text_ (g, "Every place the scale lives on the neck is marked below: gold is the root. Play notes on your keyboard to see all the places each pitch can be played. Left-handed flips the neck.", { 14, 80, w - 28, 60 }, 13.f, dim);
            text_ (g, "Switch on Quiz mode for fretboard drills.", { 14, 150, w - 28, 22 }, 13.f, dim);
        }
    }
};

// ======================================================================================================
// Side panel: what you are playing, key detection and progress.
class InfoView : public juce::Component
{
public:
    explicit InfoView (TutorProcessor& pr) : p (pr) {}
    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
        const int root = p.keyRoot(), sc = p.scaleIndex();
        const bool fl = p.flatsForDisplay();
        const auto held = p.heldNotes();
        int y = 10;
        auto line = [&] (const juce::String& s, float h, juce::Colour c, bool bold = false, int hh = 0)
        {
            g.setColour (c); g.setFont (F (h, bold)); const int lh = hh ? hh : (int) (h + 6);
            g.drawFittedText (s, 12, y, getWidth() - 24, lh, juce::Justification::topLeft, 2); y += lh;
        };
        line ("You are playing", 12.f, accent, true);
        if (held.empty()) line ("(nothing held)", 14.f, dim);
        else
        {
            line (juce::String (heldNames (held, fl)), 14.f, text);
            const auto ci = kft::detectChord (held);
            if (ci.valid)
            {
                juce::String s = kft::chordName (ci, fl);
                const auto rn = kft::romanNumeral (ci, root, sc);
                line (s + (rn.empty() ? juce::String() : juce::String ("   (") + rn + ")"), 20.f, amber, true, 28);
            }
            int in = 0; for (int m : held) in += kft::inScale (m, root, sc) ? 1 : 0;
            if (! p.quiz()) line (juce::String (in) + " of " + juce::String ((int) held.size()) + " notes in " + kft::noteName (root, fl) + " " + kft::scales()[(size_t) sc].name, 12.f, in == (int) held.size() ? good : bad);
        }
        y += 6;
        line ("Key detected from your playing", 12.f, accent, true);
        const auto kg = p.keyFinder.detect();
        if (! kg.valid) line ("Play a few notes or a clip...", 13.f, dim);
        else line (juce::String (kft::noteName (kg.root, kft::keyPrefersFlats (kg.root, kg.minor))) + (kg.minor ? " minor" : " major") + "   (" + juce::String (juce::roundToInt ((float) kg.r * 100.f)) + "% match)", 16.f, text, true, 24);
        y = getHeight() - 86;
        const auto& st = p.trainer.stats[(size_t) p.tab()];
        line (juce::String (kft::exerciseName (p.tab())) + ":  level " + juce::String (st.level), 12.f, accent, true, 18);
        line (juce::String (st.attempts ? juce::roundToInt (st.accuracy() * 100.f) : 0) + "% of " + juce::String (st.attempts) + "   streak " + juce::String (st.streak) + "  best " + juce::String (st.best), 12.f, text, false, 18);
        // weak spots
        std::vector<std::pair<int, int>> w; for (int i = 0; i < 12; ++i) if (st.weak[(size_t) i] > 0) w.push_back ({ st.weak[(size_t) i], i });
        std::sort (w.rbegin(), w.rend());
        juce::String ws; for (size_t i = 0; i < std::min<size_t> (3, w.size()); ++i) ws << kft::noteNameBoth (w[i].second) << " (" << w[i].first << ")  ";
        line (w.empty() ? juce::String ("Weak spots: none yet") : "Weak spots: " + ws, 12.f, w.empty() ? dim : bad, false, 18);
    }
private:
    TutorProcessor& p;
};

// ======================================================================================================
TutorEditor::TutorEditor (TutorProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setWantsKeyboardFocus (true);
    proc.clearEvents();

    mainView = std::make_unique<MainView> (proc); infoView = std::make_unique<InfoView> (proc);
    fretView = std::make_unique<FretView> (proc); pianoView = std::make_unique<PianoView> (proc);
    for (auto* c : std::initializer_list<juce::Component*> { mainView.get(), infoView.get(), fretView.get(), pianoView.get() }) addAndMakeVisible (*c);

    for (int i = 0; i < kft::NumExercises; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (kft::exerciseName (i)); t.setClickingTogglesState (false);
        t.setColour (juce::TextButton::buttonOnColourId, accent); t.setColour (juce::TextButton::textColourOnId, bg);
        t.onClick = [this, i]
        {
            if (auto* r = proc.apvts.getParameter ("tab")) r->setValueNotifyingHost (r->convertTo0to1 ((float) i));
            proc.newQuestion(); refreshState();
        };
        addAndMakeVisible (t);
    }

    hearBtn.onClick = [this] { proc.hear(); };
    nextBtn.onClick = [this] { proc.newQuestion(); advance = 0; refreshState(); };
    resetBtn.onClick = [this]
    {
        if (resetArmed > 0) { proc.resetProgress(); resetArmed = 0; resetBtn.setButtonText ("Reset progress"); refreshState(); }
        else { resetArmed = 60; resetBtn.setButtonText ("Click again to confirm"); }
    };
    useKeyBtn.onClick = [this]
    {
        const auto kg = proc.keyFinder.detect();
        if (! kg.valid) return;
        if (auto* k = proc.apvts.getParameter ("key")) k->setValueNotifyingHost (k->convertTo0to1 ((float) kg.root));
        if (auto* s = proc.apvts.getParameter ("scale")) s->setValueNotifyingHost (s->convertTo0to1 (kg.minor ? 5.f : 0.f));
    };
    for (auto* b : { &hearBtn, &nextBtn, &resetBtn, &prev, &next, &useKeyBtn }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (*b); }
    hearBtn.setColour (juce::TextButton::buttonColourId, accent.darker (0.4f));

    auto& presets = kft::factoryPresets();
    for (size_t i = 0; i < presets.size(); ++i) presetBox.addItem (juce::String (presets[i].category) + "  |  " + presets[i].name, (int) i + 1);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyFactory (presetBox.getSelectedId() - 1); proc.newQuestion(); refreshState(); };
    addAndMakeVisible (presetBox);
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };

    auto fillCombo = [this] (juce::ComboBox& box, const char* id)
    {
        if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) box.addItemList (pc->choices, 1);
        comboAtts.push_back (std::make_unique<CA> (proc.apvts, id, box)); addAndMakeVisible (box);
    };
    fillCombo (keyBox, "key"); fillCombo (scaleBox, "scale"); fillCombo (clefBox, "clef"); fillCombo (tuningBox, "tuning"); fillCombo (dirBox, "direction");
    auto addToggle = [this] (juce::ToggleButton& b, const char* id) { buttonAtts.push_back (std::make_unique<BA> (proc.apvts, id, b)); b.setWantsKeyboardFocus (false); addAndMakeVisible (b); };
    addToggle (quizBtn, "quiz"); addToggle (autoLevelBtn, "auto"); addToggle (strictBtn, "strict"); addToggle (leftyBtn, "lefty"); addToggle (autoNextBtn, "autonext"); addToggle (soundBtn, "sound");
    for (auto* s : { &levelSlider, &volumeSlider, &tempoSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s->setColour (juce::Slider::trackColourId, accent); s->setColour (juce::Slider::thumbColourId, text); s->setWantsKeyboardFocus (false);
        addAndMakeVisible (*s);
    }
    sliderAtts.push_back (std::make_unique<SA> (proc.apvts, "level", levelSlider));
    sliderAtts.push_back (std::make_unique<SA> (proc.apvts, "volume", volumeSlider));
    sliderAtts.push_back (std::make_unique<SA> (proc.apvts, "tempo", tempoSlider));
    for (auto* l : { &keyLabel, &scaleLabel, &clefLabel, &tuningLabel, &dirLabel, &levelLabel, &volLabel, &tempoLabel })
    { l->setColour (juce::Label::textColourId, dim); l->setFont (F (13.f)); addAndMakeVisible (*l); }
    keyLabel.setTooltip ("Explore mode: the key and scale shown on every view"); 

    setSize (900, 722);
    proc.ensureQuestion();
    refreshState();
    startTimerHz (30);
}

TutorEditor::~TutorEditor() { stopTimer(); }

void TutorEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    const int i = (juce::jmax (0, presetBox.getSelectedId() - 1) + d + n) % n;
    presetBox.setSelectedId (i + 1);
}

void TutorEditor::refreshState()
{
    for (int i = 0; i < kft::NumExercises; ++i) tabs[(size_t) i].setToggleState (i == proc.tab(), juce::dontSendNotification);
    const bool quiz = proc.quiz(), ex = proc.tab();
    (void) ex;
    nextBtn.setEnabled (quiz);
    levelSlider.setEnabled (quiz && ! proc.autoLevel());
    clefBox.setEnabled (proc.tab() == kft::SightRead || true);
    useKeyBtn.setVisible (! quiz);
    proc.ensureQuestion();
    repaint();
}

void TutorEditor::timerCallback()
{
    proc.pump();
    auto& q = proc.q;
    // the exercise or level may have been changed by automation or a preset
    if (proc.quiz() && (! q.valid || q.ex != proc.tab() || q.level != proc.effectiveLevel())) { proc.newQuestion(); advance = 0; }
    if (! proc.quiz() && q.valid) q = kft::Question();
    for (int i = 0; i < kft::NumExercises; ++i) if (tabs[(size_t) i].getToggleState() != (i == proc.tab())) tabs[(size_t) i].setToggleState (i == proc.tab(), juce::dontSendNotification);
    if (proc.currentPreset != lastPreset) { lastPreset = proc.currentPreset; presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification); }
    nextBtn.setEnabled (proc.quiz());
    useKeyBtn.setVisible (! proc.quiz());

    if (proc.lastNote != seenNote)
    {
        seenNote = proc.lastNote;
        pianoView->flashNote = seenNote; pianoView->flashTicks = 12; pianoView->flashResult = proc.lastResult;
    }
    if (pianoView->flashTicks > 0) --pianoView->flashTicks;
    if (fretView->flashTicks == 0 && fretView->flashStr >= 0 && proc.lastNote >= 0) { fretView->flashTicks = 12; fretView->flashResult = proc.lastResult; }
    else if (fretView->flashTicks > 0 && --fretView->flashTicks == 0) fretView->flashStr = -1;

    // move on after a correct answer
    if (proc.quiz() && q.valid && q.done)
    {
        if (q.correct && proc.autoNext()) { if (++advance > 40) { proc.newQuestion(); advance = 0; } }
    }
    else advance = 0;
    if (resetArmed > 0 && --resetArmed == 0) resetBtn.setButtonText ("Reset progress");

    meter = std::max (meter * 0.85f, proc.outLevel.load());
    repaint();
}

bool TutorEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { proc.hear(); return true; }
    if (k == juce::KeyPress::returnKey && proc.quiz()) { proc.newQuestion(); advance = 0; return true; }
    return false;
}

void TutorEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (text); g.setFont (F (22.f, true)); g.drawText ("Keys and Frets Tutor", 16, 6, 300, 32, juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (F (11.f)); g.drawText ("scales | modes | circle of fifths | sight-reading | fretboard", 16, 30, 320, 14, juce::Justification::centredLeft);
    // status line + output meter
    juce::Colour c = proc.lastResult == 1 ? good : proc.lastResult == 2 ? bad : dim;
    g.setColour (c); g.setFont (F (15.f, proc.lastResult != 0));
    g.drawFittedText (proc.statusText, 16, 690, 740, 26, juce::Justification::centredLeft, 1);
    g.setColour (panel2); g.fillRoundedRectangle (790.f, 700.f, 94.f, 6.f, 3.f);
    g.setColour (accent); g.fillRoundedRectangle (790.f, 700.f, 94.f * juce::jlimit (0.f, 1.f, meter * 1.5f), 6.f, 3.f);
}

void TutorEditor::resized()
{
    presetBox.setBounds (400, 8, 400, 28); prev.setBounds (806, 8, 36, 28); next.setBounds (846, 8, 38, 28);
    for (int i = 0; i < kft::NumExercises; ++i) tabs[(size_t) i].setBounds (16 + i * 156, 48, 150, 30);
    quizBtn.setBounds (660, 48, 110, 30); useKeyBtn.setBounds (776, 50, 108, 26);
    mainView->setBounds (16, 86, 590, 248); infoView->setBounds (614, 86, 270, 248);
    fretView->setBounds (16, 342, 868, 150); pianoView->setBounds (16, 500, 868, 84);

    const int y1 = 594;
    auto place = [] (juce::Label& l, juce::ComboBox& c, int x, int lw, int w, int y) { l.setBounds (x, y, lw, 26); c.setBounds (x + lw + 2, y, w, 26); };
    place (keyLabel, keyBox, 16, 38, 74, y1); place (scaleLabel, scaleBox, 148, 44, 160, y1); place (clefLabel, clefBox, 356, 36, 104, y1);
    place (tuningLabel, tuningBox, 508, 48, 146, y1); place (dirLabel, dirBox, 712, 30, 140, y1);
    const int y2 = y1 + 32;
    levelLabel.setBounds (16, y2, 44, 26); levelSlider.setBounds (58, y2, 150, 26);
    autoLevelBtn.setBounds (220, y2, 110, 26); strictBtn.setBounds (334, y2, 120, 26); leftyBtn.setBounds (458, y2, 116, 26);
    autoNextBtn.setBounds (578, y2, 160, 26); soundBtn.setBounds (742, y2, 80, 26);
    const int y3 = y2 + 32;
    hearBtn.setBounds (16, y3, 100, 26); nextBtn.setBounds (122, y3, 120, 26); resetBtn.setBounds (248, y3, 150, 26);
    volLabel.setBounds (420, y3, 52, 26); volumeSlider.setBounds (470, y3, 190, 26);
    tempoLabel.setBounds (668, y3, 80, 26); tempoSlider.setBounds (740, y3, 144, 26);
}
