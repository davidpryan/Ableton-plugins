#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff0f141b), panel (0xff171f2a), panel2 (0xff1f2937), accent (0xff35c2d6), accent2 (0xffffb547), good (0xff4ade80),
                   bad (0xffff6161), dim (0xff8a97a8), text (0xffe9eef5), loopCol (0xff35c2d6), waveCol (0xff6d8fb3), recCol (0xffff4d5e);

juce::Font F (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

juce::String timeStr (double t)
{
    if (t < 0) t = 0;
    const int m = (int) (t / 60);
    return juce::String (m) + ":" + juce::String (t - m * 60, 1).paddedLeft ('0', 4);
}

bool flatsFor (const tl::Analysis* a) { return a && a->key.valid && tl::keyUsesFlats (a->key.root, a->key.minor); }

juce::Colour chordColour (int root, int type)
{
    if (root < 0) return juce::Colour (0xff2a3240);
    const float hue = std::fmod ((float) ((root * 7) % 12) / 12.f + 0.55f, 1.f);
    const auto& t = tl::chordTypes()[(size_t) type];
    const bool minor = t.count >= 2 && t.iv[1] == 3;
    return juce::Colour::fromHSV (hue, minor ? 0.35f : 0.5f, minor ? 0.42f : 0.5f, 1.f);
}
}

// ======================================================================================================
// Waveform view. The overview shows the whole clip; the main view zooms, with a chord lane and beat grid.
class WaveView : public juce::Component
{
public:
    WaveView (TranscribeProcessor& p, bool isOverview) : proc (p), overviewMode (isOverview) {}
    double viewStart = 0, viewLen = 20;          // seconds (main view)
    bool follow = true;

    double total() const { auto c = proc.getClip(); return c ? std::max (0.1, c->seconds()) : 1.0; }
    double x2t (float x) const
    {
        const auto r = waveArea();
        if (overviewMode) return (x - r.getX()) / r.getWidth() * total();
        return viewStart + (x - r.getX()) / r.getWidth() * viewLen;
    }
    float t2x (double t) const
    {
        const auto r = waveArea();
        if (overviewMode) return r.getX() + (float) (t / total()) * r.getWidth();
        return r.getX() + (float) ((t - viewStart) / viewLen) * r.getWidth();
    }
    juce::Rectangle<float> waveArea() const { auto r = getLocalBounds().toFloat().reduced (2); if (! overviewMode) r.removeFromTop (laneH + 14); return r; }
    static constexpr float laneH = 30.f;

    void tick()
    {
        if (overviewMode) { repaint(); return; }
        const double t = total();
        viewLen = juce::jlimit (2.0, std::max (2.0, t), viewLen);
        if (follow && proc.isPlaying())
        {
            const double ph = proc.playheadSeconds();
            if (ph < viewStart || ph > viewStart + viewLen * 0.92) viewStart = ph - viewLen * 0.1;
        }
        viewStart = juce::jlimit (0.0, std::max (0.0, t - viewLen), viewStart);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
        auto c = proc.getClip();
        auto an = proc.getAnalysis();
        const auto r = waveArea();
        if (! c || c->length.load() == 0)
        {
            g.setColour (dim); g.setFont (F (overviewMode ? 12.f : 17.f));
            g.drawText (overviewMode ? "No audio yet" : "Press Record and play your track in Live, or drop an audio file here (WAV, AIFF, FLAC, OGG, MP3).",
                        getLocalBounds(), juce::Justification::centred);
            return;
        }
        const bool rec = proc.isRecording();
        const double t0 = overviewMode ? 0.0 : viewStart, t1 = overviewMode ? total() : viewStart + viewLen;

        // Loop region.
        if (proc.loopB() > proc.loopA() + 0.01)
        {
            const float xa = t2x (proc.loopA()), xb = t2x (proc.loopB());
            g.setColour (loopCol.withAlpha (proc.loopEnabled() ? 0.16f : 0.06f));
            g.fillRect (juce::Rectangle<float> (xa, 0, xb - xa, (float) getHeight()).getIntersection (getLocalBounds().toFloat()));
            g.setColour (loopCol.withAlpha (proc.loopEnabled() ? 0.9f : 0.4f));
            g.drawVerticalLine ((int) xa, 0, (float) getHeight()); g.drawVerticalLine ((int) xb, 0, (float) getHeight());
            if (! overviewMode)
            {
                g.setFont (F (11.f, true));
                g.drawText ("A", juce::Rectangle<float> (xa + 2, r.getY(), 14, 14), juce::Justification::centred);
                g.drawText ("B", juce::Rectangle<float> (xb - 16, r.getY(), 14, 14), juce::Justification::centred);
            }
        }

        // Beat grid and bar numbers.
        if (an && ! overviewMode && an->beats.size() >= 4)
        {
            const double pxPerBeat = r.getWidth() / viewLen * 60.0 / std::max (1.0, an->bpm);
            int bar = 0;
            for (int i = 0; i < (int) an->beats.size(); ++i)
            {
                const bool down = an->isDownbeat (i);
                if (down && i >= an->downbeat) ++bar;
                const double bt = an->beats[(size_t) i];
                if (bt < t0 || bt > t1) continue;
                const float x = t2x (bt);
                if (down)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.22f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                    g.setColour (dim); g.setFont (F (10.f));
                    g.drawText (juce::String (std::max (1, bar)), juce::Rectangle<float> (x + 2, laneH + 1, 30, 12), juce::Justification::left);
                }
                else if (pxPerBeat > 8)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                }
            }
        }

        // Waveform.
        {
            const int len = c->length.load();
            const int blocks = std::min ((int) c->peaks.size() / 2, (len + Clip::PeakBlock - 1) / Clip::PeakBlock);
            const float mid = r.getCentreY(), half = r.getHeight() * 0.48f;
            g.setColour (rec ? recCol.withAlpha (0.8f) : waveCol);
            for (int x = (int) r.getX(); x < (int) r.getRight(); ++x)
            {
                const double ta = x2t ((float) x), tb = x2t ((float) x + 1);
                int a = (int) (ta * c->rate / Clip::PeakBlock), b = (int) (tb * c->rate / Clip::PeakBlock);
                if (b <= a) b = a + 1;
                if (a >= blocks || b <= 0) continue;
                a = std::max (0, a); b = std::min (blocks, b);
                float lo = 0, hi = 0;
                for (int k = a; k < b; ++k) { lo = std::min (lo, c->peaks[(size_t) k * 2]); hi = std::max (hi, c->peaks[(size_t) k * 2 + 1]); }
                g.drawVerticalLine (x, mid - hi * half, mid - lo * half + 1);
            }
        }

        // Chord lane.
        if (an && ! overviewMode)
        {
            const bool fl = flatsFor (an.get());
            const juce::Rectangle<float> lane (r.getX(), 2, r.getWidth(), laneH);
            for (const auto& ch : an->chords)
            {
                if (ch.end < t0 || ch.start > t1) continue;
                const float xa = std::max (lane.getX(), t2x (ch.start)), xb = std::min (lane.getRight(), t2x (ch.end));
                if (xb - xa < 1) continue;
                auto box = juce::Rectangle<float> (xa, lane.getY(), xb - xa, lane.getHeight()).reduced (0.5f, 0);
                g.setColour (chordColour (ch.root, ch.type)); g.fillRoundedRectangle (box, 3.f);
                if (box.getWidth() > 18)
                {
                    g.setColour (ch.root < 0 ? dim : text); g.setFont (F (14.f, true));
                    g.drawFittedText (tl::chordName (ch.root, ch.type, ch.bass, fl), box.reduced (3, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                }
            }
        }
        else if (overviewMode && an)
        {
            for (const auto& ch : an->chords)
            {
                const float xa = t2x (ch.start), xb = t2x (ch.end);
                g.setColour (chordColour (ch.root, ch.type).withAlpha (0.9f));
                g.fillRect (juce::Rectangle<float> (xa, (float) getHeight() - 6, std::max (1.f, xb - xa), 4));
            }
        }

        // Zoomed window outline on the overview.
        if (overviewMode && zoomRef)
        {
            const float xa = t2x (zoomRef->viewStart), xb = t2x (zoomRef->viewStart + zoomRef->viewLen);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawRect (juce::Rectangle<float> (xa, 1, std::max (2.f, xb - xa), (float) getHeight() - 2), 1.f);
        }

        // Playhead.
        const double ph = rec ? c->seconds() : proc.playheadSeconds();
        if (ph >= t0 && ph <= t1)
        {
            const float x = t2x (ph);
            g.setColour (rec ? recCol : accent2); g.fillRect (x - 1, 0.f, 2.f, (float) getHeight());
        }
        if (! overviewMode)
        {
            g.setColour (dim); g.setFont (F (11.f));
            g.drawText (timeStr (t0), r.toNearestInt().removeFromBottom (14).reduced (4, 0), juce::Justification::left);
            g.drawText (timeStr (t1), r.toNearestInt().removeFromBottom (14).reduced (4, 0), juce::Justification::right);
        }
        if (dragging && ! overviewMode)
        {
            const float xa = t2x (std::min (dragA, dragB)), xb = t2x (std::max (dragA, dragB));
            g.setColour (accent.withAlpha (0.25f)); g.fillRect (xa, 0.f, xb - xa, (float) getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! proc.getClip() || proc.isRecording()) return;
        const double t = x2t ((float) e.x);
        edge = 0;
        if (proc.loopB() > proc.loopA())
        {
            if (std::abs (e.x - t2x (proc.loopA())) < 6) edge = 1;
            else if (std::abs (e.x - t2x (proc.loopB())) < 6) edge = 2;
        }
        dragA = dragB = t; dragging = false; moved = false;
        if (! overviewMode && e.y < laneH + 4 && e.getNumberOfClicks() >= 2) { loopChordAt (t); return; }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! proc.getClip() || proc.isRecording()) return;
        moved = moved || e.getDistanceFromDragStart() > 3;
        if (! moved) return;
        const double t = juce::jlimit (0.0, total(), x2t ((float) e.x));
        if (overviewMode && ! e.mods.isShiftDown() && edge == 0 && zoomRef) { zoomRef->viewStart = t - zoomRef->viewLen / 2; zoomRef->follow = false; return; }
        if (edge == 1) { proc.setLoopRange (t, proc.loopB()); return; }
        if (edge == 2) { proc.setLoopRange (proc.loopA(), t); return; }
        dragging = true; dragB = t; repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! proc.getClip() || proc.isRecording()) return;
        if (dragging) { proc.setLoopRange (dragA, dragB); dragging = false; return; }
        if (! moved && edge == 0)
        {
            const double t = x2t ((float) e.x);
            if (overviewMode && zoomRef) { zoomRef->viewStart = t - zoomRef->viewLen * 0.1; }
            proc.seekSeconds (t);
            follow = true; if (zoomRef) zoomRef->follow = true;
        }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (overviewMode) return;
        if (std::abs (w.deltaX) > std::abs (w.deltaY) || e.mods.isShiftDown())
        {
            viewStart -= (w.deltaX != 0 ? w.deltaX : w.deltaY) * viewLen * 0.5; follow = false;
        }
        else
        {
            const double at = x2t ((float) e.x);
            const double f = w.deltaY > 0 ? 0.8 : 1.25;
            const double nl = juce::jlimit (2.0, std::max (2.0, total()), viewLen * f);
            viewStart = at - (at - viewStart) * nl / viewLen; viewLen = nl;
        }
        tick();
    }
    void loopChordAt (double t)
    {
        auto an = proc.getAnalysis();
        if (! an) return;
        const int i = an->chordIndexAt (t);
        if (i < 0) return;
        const auto& ch = an->chords[(size_t) i];
        proc.setLoopRange (ch.start, ch.end);
        proc.seekSeconds (ch.start);
    }

    WaveView* zoomRef = nullptr;
private:
    TranscribeProcessor& proc;
    bool overviewMode;
    double dragA = 0, dragB = 0; bool dragging = false, moved = false; int edge = 0;
};

// ======================================================================================================
// Chord chart: one cell per bar, eight bars to a row. Click a bar to loop it, shift-click to extend.
class ChartView : public juce::Component
{
public:
    explicit ChartView (TranscribeProcessor& p) : proc (p) {}
    static constexpr int PerRow = 8;
    float rowH = 44.f; int firstRow = 0; bool followRows = true;

    struct Bar { double start, end; std::vector<int> chords; };
    std::vector<Bar> bars;
    int builtFor = -1;

    void rebuild()
    {
        bars.clear();
        auto an = proc.getAnalysis();
        builtFor = proc.analysisVersion();
        if (! an) return;
        std::vector<double> lines;
        if (an->beats.size() >= 4)
        {
            if (an->beats.front() > 0.3) lines.push_back (0.0);
            for (int i = 0; i < (int) an->beats.size(); ++i) if (an->isDownbeat (i)) lines.push_back (an->beats[(size_t) i]);
        }
        else for (double t = 0; t < an->duration; t += 2.0) lines.push_back (t);
        lines.push_back (an->duration);
        for (size_t i = 0; i + 1 < lines.size(); ++i)
        {
            if (lines[i + 1] - lines[i] < 0.05) continue;
            Bar b { lines[i], lines[i + 1], {} };
            for (int c = 0; c < (int) an->chords.size(); ++c)
            {
                const auto& ch = an->chords[(size_t) c];
                const double ov = std::min (ch.end, b.end) - std::max (ch.start, b.start);
                if (ov > 0.2 * (b.end - b.start) || (ov > 0 && ch.start >= b.start && ov > 0.12 * (b.end - b.start))) b.chords.push_back (c);
            }
            if (b.chords.size() > 3) b.chords.resize (3);
            bars.push_back (b);
        }
    }

    juce::Rectangle<float> cell (int i) const
    {
        const float w = (getWidth() - 8.f) / PerRow;
        const int row = i / PerRow - firstRow, col = i % PerRow;
        return { 4 + col * w, 4 + row * rowH, w, rowH };
    }
    int barAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) bars.size(); ++i) if (cell (i).contains (p)) return i;
        return -1;
    }

    void tick()
    {
        if (builtFor != proc.analysisVersion()) rebuild();
        const int visRows = std::max (1, (int) ((getHeight() - 8) / rowH));
        if (followRows)
        {
            const int cur = currentBar();
            if (cur >= 0)
            {
                const int row = cur / PerRow;
                if (row < firstRow || row >= firstRow + visRows) firstRow = std::max (0, row - 1);
            }
        }
        repaint();
    }
    int currentBar() const
    {
        const double t = proc.playheadSeconds();
        for (int i = 0; i < (int) bars.size(); ++i) if (t >= bars[(size_t) i].start && t < bars[(size_t) i].end) return i;
        return -1;
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
        auto an = proc.getAnalysis();
        if (! an || bars.empty())
        {
            g.setColour (dim); g.setFont (F (16.f));
            g.drawText (proc.analysing() ? "Analysing chords..." : "The chord chart appears here once audio is captured or loaded.", getLocalBounds(), juce::Justification::centred);
            return;
        }
        const bool fl = flatsFor (an.get());
        const int cur = currentBar();
        for (int i = 0; i < (int) bars.size(); ++i)
        {
            auto r = cell (i);
            if (r.getBottom() < 0 || r.getY() > getHeight()) continue;
            const auto& b = bars[(size_t) i];
            const bool inLoop = proc.loopEnabled() && b.start >= proc.loopA() - 0.05 && b.end <= proc.loopB() + 0.05;
            auto box = r.reduced (2);
            g.setColour (i == cur ? panel2.brighter (0.25f) : panel2); g.fillRoundedRectangle (box, 4.f);
            if (inLoop) { g.setColour (loopCol.withAlpha (0.8f)); g.drawRoundedRectangle (box, 4.f, 1.5f); }
            if (i == cur) { g.setColour (accent2); g.fillRect (box.getX() + 2, box.getBottom() - 3, (box.getWidth() - 4) * (float) ((proc.playheadSeconds() - b.start) / (b.end - b.start)), 2.f); }
            g.setColour (dim); g.setFont (F (9.5f));
            g.drawText (juce::String (i + 1), box.reduced (4, 2).toNearestInt(), juce::Justification::topLeft);
            const int nCh = (int) b.chords.size();
            for (int k = 0; k < nCh; ++k)
            {
                const auto& ch = an->chords[(size_t) b.chords[(size_t) k]];
                auto slot = box.withTrimmedLeft (14).withTrimmedRight (2);
                const float sw = slot.getWidth() / (float) nCh;
                auto s = juce::Rectangle<float> (slot.getX() + sw * k, slot.getY(), sw, slot.getHeight());
                g.setColour (ch.root < 0 ? dim : text); g.setFont (F (nCh > 2 ? 13.f : 16.f, true));
                g.drawFittedText (tl::chordName (ch.root, ch.type, ch.bass, fl), s.withTrimmedBottom (s.getHeight() * 0.38f).toNearestInt(), juce::Justification::centredBottom, 1, 0.6f);
                if (an->key.valid)
                {
                    g.setColour (accent.withAlpha (0.85f)); g.setFont (F (11.f));
                    g.drawText (tl::romanNumeral (ch.root, ch.type, an->key.root, an->key.minor), s.withTrimmedTop (s.getHeight() * 0.62f).toNearestInt(), juce::Justification::centredTop);
                }
            }
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = barAt (e.position);
        if (i < 0) return;
        const auto& b = bars[(size_t) i];
        if (e.mods.isShiftDown() && proc.loopEnabled())
            proc.setLoopRange (std::min (proc.loopA(), b.start), std::max (proc.loopB(), b.end));
        else
        {
            const int snap = juce::roundToInt (proc.apvts.getRawParameterValue ("snap")->load());
            if (snap != 0) proc.setLoopRange (b.start, b.end);
            else { proc.clearLoop(); }
            proc.seekSeconds (b.start);
            if (! proc.isPlaying() && e.getNumberOfClicks() >= 2) proc.play();
        }
        followRows = true;
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int rows = ((int) bars.size() + PerRow - 1) / PerRow;
        firstRow = juce::jlimit (0, std::max (0, rows - 1), firstRow - (w.deltaY > 0 ? 1 : -1));
        followRows = false; repaint();
    }
private:
    TranscribeProcessor& proc;
};

// ======================================================================================================
// 88-key strip that lights up with the energy at each key, plus the tracked note.
class PianoStrip : public juce::Component
{
public:
    std::array<float, tl::KeySpectrum::Keys> level {};
    int note = -1;
    static bool black (int m) { const int pc = m % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f);
        r = r.reduced (4);
        int whites = 0; for (int m = tl::KeySpectrum::Lo; m <= tl::KeySpectrum::Hi; ++m) if (! black (m)) ++whites;
        const float ww = r.getWidth() / whites;
        auto keyRect = [&] (int m)
        {
            int wi = 0; for (int i = tl::KeySpectrum::Lo; i < m; ++i) if (! black (i)) ++wi;
            if (! black (m)) return juce::Rectangle<float> (r.getX() + wi * ww, r.getY(), ww, r.getHeight());
            return juce::Rectangle<float> (r.getX() + wi * ww - ww * 0.32f, r.getY(), ww * 0.64f, r.getHeight() * 0.6f);
        };
        for (int pass = 0; pass < 2; ++pass)
            for (int m = tl::KeySpectrum::Lo; m <= tl::KeySpectrum::Hi; ++m)
            {
                if (black (m) != (pass == 1)) continue;
                auto k = keyRect (m);
                const float v = level[(size_t) (m - tl::KeySpectrum::Lo)];
                const float lit = juce::jlimit (0.f, 1.f, (v - 0.55f) / 0.45f);
                auto baseC = black (m) ? juce::Colour (0xff1a1e24) : juce::Colour (0xffd9dee5);
                auto c = baseC.interpolatedWith (accent, lit * 0.9f);
                if (m == note) c = accent2;
                g.setColour (c); g.fillRect (k.reduced (black (m) ? 0.f : 0.5f, 0));
                if (! black (m)) { g.setColour (juce::Colour (0xff4a5260)); g.drawRect (k, 0.5f); }
                if (m % 12 == 0 && ! black (m))
                {
                    g.setColour (juce::Colour (0xff59636f)); g.setFont (F (8.5f));
                    g.drawText ("C" + juce::String (m / 12 - 1), k.withTrimmedTop (k.getHeight() - 11).toNearestInt(), juce::Justification::centred);
                }
            }
    }
};

// ======================================================================================================
TranscribeEditor::TranscribeEditor (TranscribeProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
    overview = std::make_unique<WaveView> (p, true);
    wave = std::make_unique<WaveView> (p, false);
    overview->zoomRef = wave.get();
    chart = std::make_unique<ChartView> (p);
    piano = std::make_unique<PianoStrip>();
    for (juce::Component* c : { (juce::Component*) overview.get(), (juce::Component*) wave.get(), (juce::Component*) chart.get(), (juce::Component*) piano.get() })
        addAndMakeVisible (c);
    chart->setVisible (false);

    auto styleBtn = [this] (juce::TextButton& b, std::function<void()> fn)
    {
        b.setColour (juce::TextButton::buttonColourId, panel2);
        b.setColour (juce::TextButton::buttonOnColourId, accent.darker (0.3f));
        b.setColour (juce::TextButton::textColourOffId, text);
        b.onClick = std::move (fn);
        b.setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    };
    styleBtn (openBtn, [this] { openFile(); });
    styleBtn (recBtn, [this] { if (proc.isRecording()) proc.stopRecording(); else proc.startRecording(); updateButtons(); });
    styleBtn (prevBtn, [this] { stepPreset (-1); });
    styleBtn (nextBtn, [this] { stepPreset (1); });
    styleBtn (waveTab, [this] { showChart = false; updateButtons(); resized(); });
    styleBtn (chartTab, [this] { showChart = true; updateButtons(); resized(); });
    styleBtn (startBtn, [this] { proc.seekSeconds (proc.loopEnabled() ? proc.loopA() : 0.0); });
    styleBtn (backBtn, [this] { proc.seekSeconds (proc.playheadSeconds() - 5); });
    styleBtn (playBtn, [this] { proc.togglePlay(); updateButtons(); });
    styleBtn (fwdBtn, [this] { proc.seekSeconds (proc.playheadSeconds() + 5); });
    styleBtn (setABtn, [this] { proc.setLoopPoint (true, proc.playheadSeconds()); });
    styleBtn (setBBtn, [this] { proc.setLoopPoint (false, proc.playheadSeconds()); });
    styleBtn (bar1, [this] { proc.loopBars (1); });
    styleBtn (bar2, [this] { proc.loopBars (2); });
    styleBtn (bar4, [this] { proc.loopBars (4); });
    styleBtn (halfBtn, [this] { proc.scaleLoop (0.5); });
    styleBtn (dblBtn, [this] { proc.scaleLoop (2.0); });
    styleBtn (clearBtn, [this] { proc.clearLoop(); });
    styleBtn (bpmHalf, [this] { proc.setBpmScale (proc.bpmScale() * 0.5); });
    styleBtn (bpmDouble, [this] { proc.setBpmScale (proc.bpmScale() * 2.0); });
    auto setSpeed = [this] (float v) { if (auto* prm = proc.apvts.getParameter ("speed")) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    styleBtn (sp50, [setSpeed] { setSpeed (50); });
    styleBtn (sp75, [setSpeed] { setSpeed (75); });
    styleBtn (sp100, [setSpeed] { setSpeed (100); });
    recBtn.setColour (juce::TextButton::buttonOnColourId, recCol);
    playBtn.setColour (juce::TextButton::buttonOnColourId, good.darker (0.4f));

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.currentPreset) proc.applyFactory (i); };
    addAndMakeVisible (presetBox);

    auto toggle = [this] (juce::ToggleButton& b, const char* id)
    {
        b.setColour (juce::ToggleButton::textColourId, text); b.setColour (juce::ToggleButton::tickColourId, accent);
        b.setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
        bAtt.push_back (std::make_unique<BA> (proc.apvts, id, b));
    };
    toggle (loopBtn, "loop"); toggle (a440Btn, "a440"); toggle (rampBtn, "ramp"); toggle (clickBtn, "click"); toggle (muteBtn, "muteinput"); toggle (followBtn, "follow");

    auto slider = [this] (juce::Slider& s, const char* id, const char* suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
        s.setColour (juce::Slider::trackColourId, accent);
        s.setColour (juce::Slider::thumbColourId, text);
        s.setColour (juce::Slider::backgroundColourId, panel2);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setTextValueSuffix (suffix);
        s.setWantsKeyboardFocus (false);
        addAndMakeVisible (s);
        sAtt.push_back (std::make_unique<SA> (proc.apvts, id, s));
    };
    slider (speedSl, "speed", " %"); slider (pitchSl, "pitch", " st"); slider (fineSl, "fine", " ct");
    slider (stepSl, "rampstep", " %/loop"); slider (targetSl, "ramptarget", " % goal"); slider (clickVolSl, "clickvol", " dB click"); slider (volSl, "volume", " dB player");
    stepSl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 20);
    clickVolSl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
    volSl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 20);
    targetSl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 84, 20);

    auto combo = [this] (juce::ComboBox& cb, const char* id)
    {
        if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) cb.addItemList (prm->choices, 1);
        cb.setWantsKeyboardFocus (false);
        addAndMakeVisible (cb);
        cAtt.push_back (std::make_unique<CA> (proc.apvts, id, cb));
    };
    combo (focusBox, "focus"); combo (snapBox, "snap");
    for (auto* l : { &snapLbl, &focusLbl }) { l->setColour (juce::Label::textColourId, dim); l->setFont (F (12.f)); addAndMakeVisible (*l); }

    scratch.assign ((size_t) tl::KeySpectrum::N, 0.f);
    setResizable (true, true);
    setResizeLimits (1000, 700, 1800, 1200);
    setSize (1120, 760);
    updateButtons();
    refreshNow();
    startTimerHz (30);
}

TranscribeEditor::~TranscribeEditor() { stopTimer(); }

void TranscribeEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto head = r.removeFromTop (34);
    head.removeFromLeft (230);
    prevBtn.setBounds (head.removeFromLeft (26).reduced (0, 3));
    presetBox.setBounds (head.removeFromLeft (250).reduced (2, 3));
    nextBtn.setBounds (head.removeFromLeft (26).reduced (0, 3));
    head.removeFromLeft (14);
    openBtn.setBounds (head.removeFromLeft (110).reduced (2, 3));
    recBtn.setBounds (head.removeFromLeft (90).reduced (2, 3));
    r.removeFromTop (8);

    // Readout cards.
    auto cardRow = r.removeFromTop (92);
    cards.clear();
    const int widths[] = { 210, 170, 290, 190, 0 };
    for (int i = 0; i < 5; ++i)
    {
        auto c = widths[i] > 0 ? cardRow.removeFromLeft (widths[i]) : cardRow;
        cards.push_back (c.reduced (3));
    }
    {
        auto c = cards[1];
        bpmHalf.setBounds (c.getRight() - 62, c.getBottom() - 26, 28, 20);
        bpmDouble.setBounds (c.getRight() - 32, c.getBottom() - 26, 28, 20);
    }
    r.removeFromTop (6);
    overview->setBounds (r.removeFromTop (44));
    r.removeFromTop (6);
    auto tabs = r.removeFromTop (24);
    waveTab.setBounds (tabs.removeFromLeft (100).reduced (1, 0));
    chartTab.setBounds (tabs.removeFromLeft (110).reduced (1, 0));
    snapBox.setBounds (tabs.removeFromRight (80).reduced (1, 0));
    snapLbl.setBounds (tabs.removeFromRight (40));
    r.removeFromTop (4);

    auto controls = r.removeFromBottom (150);
    auto transport = r.removeFromBottom (38);
    r.removeFromBottom (6);
    piano->setBounds (r.removeFromBottom (62));
    r.removeFromBottom (6);
    wave->setBounds (r); chart->setBounds (r);
    wave->setVisible (! showChart); chart->setVisible (showChart);

    transport.removeFromTop (4);
    for (auto* b : { &startBtn, &backBtn, &playBtn, &fwdBtn })
        b->setBounds (transport.removeFromLeft (b == &playBtn ? 90 : 52).reduced (2, 0));
    transport.removeFromLeft (16);
    loopBtn.setBounds (transport.removeFromLeft (70));
    for (auto* b : { &setABtn, &setBBtn, &bar1, &bar2, &bar4, &halfBtn, &dblBtn, &clearBtn })
        b->setBounds (transport.removeFromLeft (b == &clearBtn ? 90 : 72).reduced (2, 0));

    // Control panels.
    controls.removeFromTop (8);
    panels.clear(); panelNames.clear();
    auto addPanel = [&] (int w, const char* name) { auto p = w > 0 ? controls.removeFromLeft (w) : controls; panels.push_back (p.reduced (3)); panelNames.add (name); return p.reduced (12, 10).withTrimmedTop (18); };
    {
        auto p = addPanel (250, "SPEED");
        speedSl.setBounds (p.removeFromTop (26));
        p.removeFromTop (6);
        auto row = p.removeFromTop (26);
        const int bw = row.getWidth() / 3;
        for (auto* b : { &sp50, &sp75, &sp100 }) b->setBounds (row.removeFromLeft (bw).reduced (2, 0));
        p.removeFromTop (8);
        // trainer readout drawn in paint
    }
    {
        auto p = addPanel (250, "PITCH");
        pitchSl.setBounds (p.removeFromTop (26)); p.removeFromTop (4);
        fineSl.setBounds (p.removeFromTop (26)); p.removeFromTop (4);
        a440Btn.setBounds (p.removeFromTop (24));
    }
    {
        auto p = addPanel (250, "SPEED TRAINER");
        rampBtn.setBounds (p.removeFromTop (22)); p.removeFromTop (2);
        stepSl.setBounds (p.removeFromTop (24)); p.removeFromTop (2);
        targetSl.setBounds (p.removeFromTop (24));
    }
    {
        auto p = addPanel (0, "LISTEN");
        auto row = p.removeFromTop (24);
        focusLbl.setBounds (row.removeFromLeft (44));
        focusBox.setBounds (row.removeFromLeft (170));
        p.removeFromTop (3);
        auto rowC = p.removeFromTop (24);
        clickBtn.setBounds (rowC.removeFromLeft (70));
        clickVolSl.setBounds (rowC);
        p.removeFromTop (3);
        volSl.setBounds (p.removeFromTop (24));
        p.removeFromTop (2);
        auto row2 = p.removeFromTop (22);
        muteBtn.setBounds (row2.removeFromLeft (row2.getWidth() / 2));
        followBtn.setBounds (row2);
    }
}

void TranscribeEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto head = getLocalBounds().reduced (10).removeFromTop (34);
    g.setColour (text); g.setFont (F (21.f, true));
    g.drawText ("TRANSCRIBE", head.removeFromLeft (142), juce::Justification::centredLeft);
    g.setColour (accent); g.drawText ("LAB", head.removeFromLeft (60), juce::Justification::centredLeft);

    // Status line and meters on the right of the header.
    auto st = getLocalBounds().reduced (10).removeFromTop (34).withTrimmedLeft (760);
    auto meters = st.removeFromRight (60).reduced (0, 9);
    g.setFont (F (12.f));
    g.setColour (proc.isRecording() ? recCol : dim);
    juce::String status = proc.statusText;
    if (proc.analysing()) status = "Analysing tempo, key and chords... " + juce::String (juce::roundToInt (proc.analysisProgress() * 100)) + "%";
    if (proc.isRecording()) { auto c = proc.getClip(); status = (c && c->length.load() > 0 ? "Recording " + timeStr (c->seconds()) : status); }
    g.drawFittedText (status, st.reduced (6, 0), juce::Justification::centredRight, 2);
    auto drawMeter = [&] (juce::Rectangle<int> m, float v, const char* lbl)
    {
        g.setColour (panel2); g.fillRect (m);
        const float db = juce::jlimit (-60.f, 0.f, juce::Decibels::gainToDecibels (v, -60.f));
        g.setColour (v > 0.98f ? bad : good.darker (0.2f));
        g.fillRect (m.withWidth ((int) (m.getWidth() * (db + 60.f) / 60.f)));
        g.setColour (dim); g.setFont (F (8.f)); g.drawText (lbl, m, juce::Justification::centred);
    };
    drawMeter (meters.removeFromTop (meters.getHeight() / 2 - 1), meterIn, "IN");
    meters.removeFromTop (2);
    drawMeter (meters, meterOut, "OUT");

    // Cards.
    const char* titles[] = { "KEY", "TEMPO", "CHORD NOW", "NOTE", "TUNING" };
    for (size_t i = 0; i < cards.size(); ++i)
    {
        auto c = cards[i].toFloat();
        g.setColour (panel); g.fillRoundedRectangle (c, 6.f);
        auto in = cards[i].reduced (10, 6);
        g.setColour (dim); g.setFont (F (10.5f, true)); g.drawText (titles[i], in.removeFromTop (14), juce::Justification::left);
        switch (i)
        {
            case 0:
                g.setColour (text); g.setFont (F (25.f, true)); g.drawFittedText (ro.key, in.removeFromTop (34), juce::Justification::left, 1);
                g.setColour (dim); g.setFont (F (11.5f)); g.drawText (ro.keySub, in.removeFromTop (15), juce::Justification::left);
                g.setColour (accent); g.drawText (ro.loopKey, in.removeFromTop (15), juce::Justification::left);
                break;
            case 1:
                g.setColour (text); g.setFont (F (28.f, true)); g.drawText (ro.bpm, in.removeFromTop (34), juce::Justification::left);
                g.setColour (dim); g.setFont (F (11.5f)); g.drawFittedText (ro.bpmSub, in.withTrimmedRight (66), juce::Justification::topLeft, 2);
                break;
            case 2:
            {
                auto left = in.removeFromLeft (in.getWidth() * 3 / 5);
                g.setColour (accent2); g.setFont (F (36.f, true)); g.drawFittedText (ro.chord, left.removeFromTop (44), juce::Justification::left, 1, 0.6f);
                g.setColour (accent); g.setFont (F (14.f, true)); g.drawText (ro.chordRoman, left, juce::Justification::topLeft);
                g.setColour (dim); g.setFont (F (10.5f)); g.drawText ("NEXT", in.removeFromTop (14), juce::Justification::left);
                g.setColour (text.withAlpha (0.8f)); g.setFont (F (20.f, true)); g.drawFittedText (ro.nextChord, in.removeFromTop (28), juce::Justification::left, 1, 0.6f);
                break;
            }
            case 3:
            {
                g.setColour (ro.noteValid ? text : dim); g.setFont (F (30.f, true)); g.drawText (ro.note, in.removeFromTop (36), juce::Justification::left);
                auto bar = in.removeFromTop (12).withTrimmedRight (10).toFloat();
                g.setColour (panel2); g.fillRoundedRectangle (bar, 3.f);
                g.setColour (dim); g.fillRect (bar.getCentreX() - 0.5f, bar.getY(), 1.f, bar.getHeight());
                if (ro.noteValid)
                {
                    const float x = bar.getCentreX() + ro.noteCents / 50.f * bar.getWidth() * 0.5f;
                    g.setColour (std::abs (ro.noteCents) < 10 ? good : accent2); g.fillEllipse (x - 5, bar.getY() + 1, 10, 10);
                }
                g.setColour (dim); g.setFont (F (10.5f));
                g.drawText (ro.noteValid ? juce::String (juce::roundToInt (ro.noteCents)) + " cents" : "plays the loudest single note", in.removeFromTop (16), juce::Justification::left);
                break;
            }
            case 4:
                g.setColour (text); g.setFont (F (22.f, true)); g.drawText (ro.tuning, in.removeFromTop (32), juce::Justification::left);
                g.setColour (dim); g.setFont (F (11.5f)); g.drawFittedText (ro.tuningSub, in, juce::Justification::topLeft, 3);
                break;
            default: break;
        }
    }

    for (int i = 0; i < (int) panels.size(); ++i)
    {
        auto p = panels[(size_t) i].toFloat();
        g.setColour (panel); g.fillRoundedRectangle (p, 6.f);
        g.setColour (dim); g.setFont (F (10.5f, true));
        g.drawText (panelNames[i], panels[(size_t) i].reduced (12, 6).removeFromTop (14), juce::Justification::left);
    }
    // Trainer / effective speed under the speed panel.
    if (! panels.empty())
    {
        auto p = panels[0].reduced (12, 8);
        auto line = p.removeFromBottom (18);
        g.setColour (proc.apvts.getRawParameterValue ("ramp")->load() > 0.5f ? accent2 : dim); g.setFont (F (12.f));
        juce::String s = "Playing at " + juce::String (juce::roundToInt (proc.effectiveSpeed() * 100)) + "%";
        if (proc.apvts.getRawParameterValue ("ramp")->load() > 0.5f)
            s << (proc.loopEnabled() ? "  -  loop " + juce::String (proc.loopsPlayed() + 1) : "  -  set a loop to train");
        const float semis = proc.pitchSemitones();
        if (std::abs (semis) > 0.005f) s << ", pitch " << (semis > 0 ? "+" : "") << juce::String (semis, 2) << " st";
        g.drawText (s, line, juce::Justification::left);
    }
    // Position readout next to the transport.
    {
        auto c = proc.getClip();
        auto tr = clearBtn.getBounds().withX (clearBtn.getRight() + 8).withRight (getWidth() - 12);
        g.setColour (text); g.setFont (F (15.f, true));
        juce::String pos = c ? timeStr (proc.playheadSeconds()) + " / " + timeStr (c->seconds()) : juce::String ("0:00.0 / 0:00.0");
        if (proc.loopB() > proc.loopA() + 0.01) pos << "   loop " << timeStr (proc.loopA()) << " - " << timeStr (proc.loopB());
        g.drawFittedText (pos, tr, juce::Justification::centredRight, 1);
    }
}

void TranscribeEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dragOver) return;
    g.setColour (accent.withAlpha (0.18f)); g.fillRect (getLocalBounds());
    g.setColour (accent); g.drawRect (getLocalBounds(), 3);
    g.setFont (F (24.f, true)); g.drawText ("Drop to load and analyse", getLocalBounds(), juce::Justification::centred);
}

void TranscribeEditor::refreshNow()
{
    auto an = proc.getAnalysis();
    auto c = proc.getClip();
    Readout r;
    if (an && an->valid)
    {
        const bool fl = flatsFor (an.get());
        r.key = tl::keyName (an->key);
        if (an->key.valid)
        {
            const int rel = an->key.minor ? (an->key.root + 3) % 12 : (an->key.root + 9) % 12;
            r.keySub = juce::String ("Relative ") + tl::pcName (rel, fl) + (an->key.minor ? " major" : " minor")
                     + "  |  " + juce::String (juce::roundToInt (an->key.confidence * 100)) + "% sure";
        }
        if (proc.loopEnabled())
        {
            auto lk = an->keyInRange (proc.loopA(), proc.loopB());
            if (lk.valid) r.loopKey = "Loop sounds like " + juce::String (tl::keyName (lk));
        }
        if (an->bpm > 0)
        {
            r.bpm = juce::String (an->bpm, 1);
            const double heard = an->bpm * proc.effectiveSpeed();
            r.bpmSub = "BPM, " + juce::String (an->beatsPerBar) + "/4";
            if (std::abs (proc.effectiveSpeed() - 1.f) > 0.005f) r.bpmSub << "\nHeard at " << juce::String (heard, 1);
        }
        else { r.bpm = "-"; r.bpmSub = "No steady beat found"; }
        const double t = proc.playheadSeconds();
        const int ci = an->chordIndexAt (t);
        if (ci >= 0)
        {
            const auto& ch = an->chords[(size_t) ci];
            r.chord = tl::chordName (ch.root, ch.type, ch.bass, fl);
            if (an->key.valid && ch.root >= 0) r.chordRoman = tl::romanNumeral (ch.root, ch.type, an->key.root, an->key.minor) + " in " + tl::keyName (an->key);
            for (int k = ci + 1; k < (int) an->chords.size(); ++k)
                if (an->chords[(size_t) k].root >= 0 || k == (int) an->chords.size() - 1)
                {
                    const auto& nx = an->chords[(size_t) k];
                    r.nextChord = juce::String (tl::chordName (nx.root, nx.type, nx.bass, fl)) + "  in " + juce::String (nx.start - t, 1) + " s";
                    break;
                }
        }
        const float tc = an->tuningCents;
        r.tuning = "A = " + juce::String (an->referenceA(), 1) + " Hz";
        r.tuningSub = juce::String (tc >= 0 ? "+" : "") + juce::String (juce::roundToInt (tc)) + " cents from A440.";
        if (std::abs (tc) > 8) r.tuningSub << " Turn on Match A440 to play along in standard tuning.";
        else r.tuningSub << " Close to concert pitch.";
    }
    else if (proc.analysing()) { r.key = "..."; r.bpm = "..."; r.chord = "..."; r.tuning = "..."; r.tuningSub = "Analysing"; }
    else if (! c) { r.keySub = "Record or load audio"; }

    // Live note from what is playing (or what comes in while stopped).
    {
        proc.readRecent (scratch.data(), tl::KeySpectrum::N);
        float clarity = 0;
        const double rate = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
        const float hz = tl::yinPitch (scratch.data() + tl::KeySpectrum::N - 2048, 2048, rate, clarity);
        // Reference for what is heard: the recording's tuning moved by any pitch shift, folded to +-50 cents.
        float tune = (an ? an->tuningCents : 0.f) + (proc.isPlaying() ? proc.pitchSemitones() * 100.f : 0.f);
        tune -= 100.f * std::round (tune / 100.f);
        if (hz > 0 && clarity > 0.75f)
        {
            const double midi = 69.0 + 12.0 * std::log2 (hz / 440.0) - tune / 100.0;
            const int m = (int) std::lround (midi);
            r.noteValid = true; r.noteMidi = m; r.noteCents = (float) ((midi - m) * 100.0);
            r.note = tl::midiName (m, flatsFor (an.get()));
        }
        piano->level = keySpec.analyse (scratch.data(), rate, tune);
        piano->note = r.noteValid ? r.noteMidi : -1;
    }
    ro = r;
}

void TranscribeEditor::timerCallback()
{
    meterIn = std::max (proc.inputLevel(), meterIn * 0.85f);
    meterOut = std::max (proc.outputLevel(), meterOut * 0.85f);
    if (proc.currentPreset != lastPreset) { lastPreset = proc.currentPreset; presetBox.setSelectedId (lastPreset + 1, juce::dontSendNotification); }
    if (proc.analysisVersion() != seenAnalysis || proc.clipVersion() != seenClip)
    {
        if (proc.clipVersion() != seenClip) { wave->viewStart = 0; wave->viewLen = 20; }
        if (proc.analysisVersion() != seenAnalysis && ! proc.analysing() && proc.getAnalysis())
        {
            auto an = proc.getAnalysis();
            proc.statusText = (proc.getClip() ? proc.getClip()->name : juce::String()) + ": " + juce::String (tl::keyName (an->key))
                            + (an->bpm > 0 ? ", " + juce::String (an->bpm, 1) + " BPM" : juce::String()) + ", " + juce::String ((int) an->chords.size()) + " chord changes";
        }
        seenAnalysis = proc.analysisVersion(); seenClip = proc.clipVersion();
    }
    if (proc.isRecording()) if (auto c = proc.getClip()) c->computePeaks (std::max (0, (int) c->peaks.size() / 2 - 2) * Clip::PeakBlock);
    refreshNow();
    updateButtons();
    overview->tick(); wave->tick(); chart->tick(); piano->repaint();
    repaint (0, 0, getWidth(), cards.empty() ? 140 : cards[0].getBottom() + 2);
    if (! panels.empty()) repaint (panels[0]);
    repaint (clearBtn.getRight(), clearBtn.getY() - 4, getWidth() - clearBtn.getRight(), clearBtn.getHeight() + 8);
}

void TranscribeEditor::updateButtons()
{
    recBtn.setToggleState (proc.isRecording(), juce::dontSendNotification);
    recBtn.setButtonText (proc.isRecording() ? "Stop" : "Record");
    playBtn.setToggleState (proc.isPlaying(), juce::dontSendNotification);
    playBtn.setButtonText (proc.isPlaying() ? "Pause" : "Play");
    waveTab.setToggleState (! showChart, juce::dontSendNotification);
    chartTab.setToggleState (showChart, juce::dontSendNotification);
    const bool have = proc.getClip() != nullptr && ! proc.isRecording();
    for (auto* b : { &playBtn, &startBtn, &backBtn, &fwdBtn, &setABtn, &setBBtn, &bar1, &bar2, &bar4, &halfBtn, &dblBtn, &clearBtn })
        b->setEnabled (have);
    const bool beats = proc.getAnalysis() && proc.getAnalysis()->bpm > 0;
    bpmHalf.setEnabled (beats && proc.bpmScale() > 0.5); bpmDouble.setEnabled (beats && proc.bpmScale() < 2.0);
    openBtn.setEnabled (! proc.isRecording());
}

void TranscribeEditor::openFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Open audio to transcribe", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        juce::String err;
        if (! proc.loadFile (f, err)) proc.statusText = err;
    });
}

void TranscribeEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
}

bool TranscribeEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        for (auto* ext : { ".wav", ".aif", ".aiff", ".flac", ".ogg", ".mp3", ".m4a" })
            if (f.endsWithIgnoreCase (ext)) return true;
    return false;
}

void TranscribeEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    juce::String err;
    if (! files.isEmpty() && ! proc.loadFile (juce::File (files[0]), err)) proc.statusText = err;
    repaint();
}

bool TranscribeEditor::keyPressed (const juce::KeyPress& k)
{
    const auto code = k.getKeyCode();
    if (code == juce::KeyPress::spaceKey) { proc.togglePlay(); return true; }
    if (code == juce::KeyPress::leftKey) { proc.seekSeconds (proc.playheadSeconds() - (k.getModifiers().isShiftDown() ? 10 : 2)); return true; }
    if (code == juce::KeyPress::rightKey) { proc.seekSeconds (proc.playheadSeconds() + (k.getModifiers().isShiftDown() ? 10 : 2)); return true; }
    if (code == juce::KeyPress::homeKey) { proc.seekSeconds (proc.loopEnabled() ? proc.loopA() : 0.0); return true; }
    auto bump = [this] (const char* id, float d) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (p->convertFrom0to1 (p->getValue()) + d)); };
    if (code == juce::KeyPress::upKey) { bump ("speed", 5); return true; }
    if (code == juce::KeyPress::downKey) { bump ("speed", -5); return true; }
    const auto ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (ch == 'a') { proc.setLoopPoint (true, proc.playheadSeconds()); return true; }
    if (ch == 'b') { proc.setLoopPoint (false, proc.playheadSeconds()); return true; }
    if (ch == 'l') { proc.setLoopEnabled (! proc.loopEnabled() && proc.loopB() > proc.loopA() + 0.05); return true; }
    if (ch == '[') { proc.scaleLoop (0.5); return true; }
    if (ch == ']') { proc.scaleLoop (2.0); return true; }
    if (ch == 'c') { showChart = ! showChart; updateButtons(); resized(); return true; }
    if (ch == 'r') { recBtn.triggerClick(); return true; }
    return false;
}
