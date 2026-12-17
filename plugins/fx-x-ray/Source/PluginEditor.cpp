#include "PluginEditor.h"

namespace
{
const juce::Colour bg { 0xff121418 }, panelC { 0xff1b1f26 }, line { 0xff333b48 }, text { 0xffe6e9ef }, dim { 0xff8a93a3 },
                   beforeC { 0xffffb347 }, afterC { 0xff3fd0c9 }, red { 0xffff5d5d }, green { 0xff56d68a };
constexpr float kDbTop = -6.f, kDbBot = -96.f;
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
float bandX (float b, juce::Rectangle<float> r) { return r.getX() + (b + 0.5f) / (float) xr::kBands * r.getWidth(); }
float dbY (float db, juce::Rectangle<float> r) { return r.getBottom() - juce::jlimit (0.f, 1.f, (db - kDbBot) / (kDbTop - kDbBot)) * r.getHeight(); }
juce::String dbText (float v) { return v <= -100.f ? juce::String ("-inf") : juce::String (v, 1); }
}

XRayEditor::XRayEditor (XRayProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (980, 650);
    auto& a = proc.apvts;
    source.addItemList ({ "Before: Sidechain", "Before: Snapshot" }, 1);
    monitor.addItemList ({ "Hear: After", "Hear: Before" }, 1);
    sourceA = std::make_unique<CA> (a, "source", source);
    monitorA = std::make_unique<CA> (a, "monitor", monitor);
    matchA = std::make_unique<BA> (a, "match", match);
    freezeA = std::make_unique<BA> (a, "freeze", freeze);
    hostA = std::make_unique<BA> (a, "hostsync", hostSync);
    bypassA = std::make_unique<BA> (a, "bypass", bypass);
    for (auto* s : { &trim, &bpm })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
        s->setColour (juce::Slider::trackColourId, afterC);
        s->setColour (juce::Slider::thumbColourId, text);
        s->setColour (juce::Slider::textBoxTextColourId, text);
        s->setColour (juce::Slider::textBoxOutlineColourId, line);
    }
    trimA = std::make_unique<SA> (a, "trim", trim);
    bpmA = std::make_unique<SA> (a, "bpm", bpm);
    capture.setTooltip ("Freeze the current After signal as the Before reference");
    capture.onClick = [this] { proc.requestCapture(); };
    for (auto* c : std::initializer_list<juce::Component*> { &source, &monitor, &capture, &match, &freeze, &hostSync, &bypass, &trim, &bpm })
        addAndMakeVisible (*c);
    for (auto* t : { &match, &freeze, &hostSync, &bypass })
        t->setColour (juce::ToggleButton::textColourId, text), t->setColour (juce::ToggleButton::tickColourId, afterC);
    startTimerHz (30);
}

XRayEditor::~XRayEditor() { stopTimer(); }

void XRayEditor::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto top = r.removeFromTop (28);
    top.removeFromLeft (170);
    source.setBounds (top.removeFromLeft (140)); top.removeFromLeft (6);
    capture.setBounds (top.removeFromLeft (70)); top.removeFromLeft (14);
    monitor.setBounds (top.removeFromLeft (120)); top.removeFromLeft (10);
    match.setBounds (top.removeFromLeft (100));
    trim.setBounds (top.removeFromLeft (170)); top.removeFromLeft (6);
    freeze.setBounds (top.removeFromLeft (70));
    bypass.setBounds (top.removeFromLeft (70));
    r.removeFromTop (8);
    auto left = r.removeFromLeft (610);
    r.removeFromLeft (10);
    specArea = left.removeFromTop (280);
    left.removeFromTop (6);
    deltaArea = left.removeFromTop (74);
    // right column controls inside the time calculator panel
    const int tcTop = r.getY() + 218 + 6 + 100 + 6;
    hostSync.setBounds (r.getX() + 96, tcTop + 24, 100, 22);
    bpm.setBounds (r.getX() + 202, tcTop + 24, r.getWidth() - 210, 22);
}

xr::Stats XRayEditor::read (int side) const
{
    xr::Stats s; auto& u = proc.ui.side[side];
    for (int i = 0; i < xr::kBands; ++i) s.band[i] = u.band[(size_t) i];
    for (int i = 0; i < xr::kGonio * 2; ++i) s.gonio[i] = u.gonio[(size_t) i];
    s.corr = u.corr; s.width = u.width; s.balance = u.balance; s.punch = u.punch; s.crest = u.crest; s.peak = u.peak; s.rms = u.rms;
    s.valid = u.valid.load() != 0;
    return s;
}

void XRayEditor::panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title) const
{
    g.setColour (panelC); g.fillRoundedRectangle (r.toFloat(), 6.f);
    g.setColour (line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.f, 1.f);
    g.setColour (dim); g.setFont (font (11.f, true));
    g.drawText (title.toUpperCase(), r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 16, juce::Justification::left);
}

void XRayEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (text); g.setFont (font (20.f, true));
    g.drawText ("FX X-Ray", 14, 8, 160, 28, juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("before / after", 106, 12, 80, 20, juce::Justification::left);

    const auto before = read (0), after = read (1);
    auto right = juce::Rectangle<int> (getWidth() - 10 - 350, specArea.getY(), 350, getHeight() - specArea.getY() - 10);

    panel (g, specArea, "Spectrum");
    drawSpectrum (g, specArea.reduced (8, 22).withTrimmedBottom (2));
    panel (g, deltaArea, "After minus Before");
    drawDelta (g, deltaArea.reduced (8, 20).withTrimmedBottom (2));

    auto lowerLeft = juce::Rectangle<int> (specArea.getX(), deltaArea.getBottom() + 6, specArea.getWidth(), getHeight() - deltaArea.getBottom() - 16);
    auto verd = lowerLeft.removeFromTop (lowerLeft.getHeight() * 38 / 100);
    lowerLeft.removeFromTop (6);
    panel (g, verd, "What changed");
    drawVerdicts (g, verd.reduced (10, 24), before, after);
    panel (g, lowerLeft, "Gain staging");
    drawGain (g, lowerLeft.reduced (10, 24), before, after);

    auto st = right.removeFromTop (218); right.removeFromTop (6);
    panel (g, st, "Phase and stereo");
    drawStereo (g, st.reduced (8, 22), before, after);
    auto tr = right.removeFromTop (100); right.removeFromTop (6);
    panel (g, tr, "Transients");
    drawTransients (g, tr.reduced (10, 22), before, after);
    panel (g, right, "Time calculator");
    drawTimeCalc (g, right);
}

void XRayEditor::drawSpectrum (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedLeft (30).withTrimmedBottom (14);
    g.setFont (font (10.f)); 
    for (float db = -12.f; db >= kDbBot; db -= 12.f)
    {
        const float y = dbY (db, r);
        g.setColour (line.withAlpha (0.5f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.drawText (juce::String ((int) db), (int) r.getX() - 30, (int) y - 6, 26, 12, juce::Justification::right);
    }
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        const float b = std::log (f / 20.f) / std::log (1000.f) * (float) xr::kBands - 0.5f, x = bandX (b, r);
        g.setColour (line.withAlpha (0.5f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.f ? juce::String ((int) (f / 1000.f)) + "k" : juce::String ((int) f), (int) x - 16, (int) r.getBottom() + 1, 32, 12, juce::Justification::centred);
    }
    const auto b = read (0), a = read (1);
    auto path = [&] (const xr::Stats& s, bool close)
    {
        juce::Path p;
        for (int i = 0; i < xr::kBands; ++i)
        {
            const float x = bandX ((float) i, r), y = dbY (s.band[i], r);
            if (i == 0) { if (close) p.startNewSubPath (x, r.getBottom()), p.lineTo (x, y); else p.startNewSubPath (x, y); } else p.lineTo (x, y);
        }
        if (close) { p.lineTo (bandX ((float) xr::kBands - 1.f, r), r.getBottom()); p.closeSubPath(); }
        return p;
    };
    g.saveState(); g.reduceClipRegion (r.toNearestInt().expanded (0, 1));
    g.setColour (afterC.withAlpha (0.20f)); g.fillPath (path (a, true));
    g.setColour (afterC); g.strokePath (path (a, false), juce::PathStrokeType (1.8f));
    if (b.valid) { g.setColour (beforeC); g.strokePath (path (b, false), juce::PathStrokeType (1.8f)); }
    g.restoreState();
    g.setFont (font (11.f, true));
    g.setColour (beforeC); g.drawText ("Before", (int) r.getRight() - 150, (int) r.getY() + 2, 70, 14, juce::Justification::right);
    g.setColour (afterC); g.drawText ("After", (int) r.getRight() - 76, (int) r.getY() + 2, 70, 14, juce::Justification::right);
    if (! b.valid)
    {
        g.setColour (dim); g.setFont (font (12.f));
        g.drawText (proc.ui.sidechainOn.load() ? "Before is silent: play the source that feeds the sidechain"
                                               : "Enable the sidechain input, or press Capture to freeze a Before",
                    r.toNearestInt().withHeight (20).withY ((int) r.getY() + 20), juce::Justification::centred);
    }
}

void XRayEditor::drawDelta (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedLeft (30);
    const auto b = read (0), a = read (1);
    const float mid = r.getCentreY(), range = 12.f;
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("+12", (int) r.getX() - 30, (int) r.getY() - 2, 26, 12, juce::Justification::right);
    g.drawText ("-12", (int) r.getX() - 30, (int) r.getBottom() - 10, 26, 12, juce::Justification::right);
    g.setColour (line); g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
    if (! b.valid || ! a.valid) return;
    const float w = r.getWidth() / (float) xr::kBands;
    for (int i = 0; i < xr::kBands; ++i)
    {
        if (a.band[i] < -90.f && b.band[i] < -90.f) continue;
        const float d = juce::jlimit (-range, range, a.band[i] - b.band[i]);
        const float y = mid - d / range * (r.getHeight() * 0.5f);
        g.setColour ((d >= 0 ? afterC : beforeC).withAlpha (0.8f));
        g.fillRect (juce::Rectangle<float> (r.getX() + (float) i * w, juce::jmin (y, mid), w - 0.5f, std::max (1.f, std::fabs (y - mid))));
    }
}

void XRayEditor::drawVerdicts (juce::Graphics& g, juce::Rectangle<int> r, const xr::Stats& b, const xr::Stats& a)
{
    g.setFont (font (12.5f));
    int y = r.getY();
    for (auto& s : xr::verdicts (b, a))
    {
        g.setColour (afterC); g.fillEllipse ((float) r.getX(), (float) y + 5.f, 5.f, 5.f);
        g.setColour (text);
        g.drawFittedText (juce::String (s), r.getX() + 14, y, r.getWidth() - 14, 30, juce::Justification::topLeft, 2);
        y += s.size() > 90 ? 31 : 17;
        if (y > r.getBottom() - 14) break;
    }
}

void XRayEditor::goniometer (juce::Graphics& g, juce::Rectangle<float> r, const xr::Stats& s, juce::Colour c)
{
    g.setColour (juce::Colour (0xff0f1216)); g.fillRoundedRectangle (r, 4.f);
    g.setColour (line);
    const auto ctr = r.getCentre(); const float h = r.getHeight() * 0.5f - 4.f;
    g.drawLine (ctr.x, r.getY() + 3, ctr.x, r.getBottom() - 3); g.drawLine (r.getX() + 3, ctr.y, r.getRight() - 3, ctr.y);
    g.drawEllipse (ctr.x - h, ctr.y - h, h * 2, h * 2, 0.7f);
    g.setColour (dim); g.setFont (font (9.f));
    g.drawText ("M", (int) ctr.x - 8, (int) r.getY() + 1, 16, 10, juce::Justification::centred);
    g.drawText ("S", (int) r.getRight() - 12, (int) ctr.y - 5, 10, 10, juce::Justification::centred);
    if (! s.valid) return;
    for (int i = 0; i < xr::kGonio; ++i)
    {
        const int k = (s.gonioPos + i) % xr::kGonio;                       // oldest first
        const float sd = s.gonio[k * 2], md = s.gonio[k * 2 + 1];
        const float x = ctr.x + juce::jlimit (-1.f, 1.f, sd * 1.4f) * h, y = ctr.y - juce::jlimit (-1.f, 1.f, md * 1.4f) * h;
        g.setColour (c.withAlpha (0.25f + 0.6f * (float) i / xr::kGonio));
        g.fillEllipse (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
    }
}

void XRayEditor::drawStereo (juce::Graphics& g, juce::Rectangle<int> r, const xr::Stats& b, const xr::Stats& a)
{
    const int half = r.getWidth() / 2;
    const xr::Stats* ss[2] = { &b, &a };
    const juce::Colour cc[2] = { beforeC, afterC };
    const char* names[2] = { "Before", "After" };
    for (int k = 0; k < 2; ++k)
    {
        auto c = juce::Rectangle<int> (r.getX() + k * half, r.getY(), half, r.getHeight()).reduced (6, 0);
        const auto& s = *ss[k];
        g.setColour (cc[k]); g.setFont (font (11.f, true));
        g.drawText (names[k], c.getX(), c.getY(), 60, 14, juce::Justification::left);
        auto gr = c.withTrimmedTop (16).withHeight (c.getWidth()).toFloat().withSizeKeepingCentre ((float) c.getWidth(), (float) c.getWidth());
        gr = gr.withHeight (std::min (gr.getHeight(), 118.f)).withWidth (std::min (gr.getWidth(), 118.f)).withCentre ({ (float) c.getCentreX(), (float) c.getY() + 16.f + 59.f });
        goniometer (g, gr, s, cc[k]);
        // correlation bar -1 .. +1
        auto bar = juce::Rectangle<float> ((float) c.getX(), gr.getBottom() + 6.f, (float) c.getWidth(), 7.f);
        g.setColour (juce::Colour (0xff0f1216)); g.fillRoundedRectangle (bar, 3.f);
        if (s.valid)
        {
            const float x = bar.getX() + (s.corr + 1.f) * 0.5f * bar.getWidth();
            g.setColour (s.corr < 0.f ? red : s.corr < 0.4f ? beforeC : green);
            g.fillRoundedRectangle (juce::Rectangle<float> (std::min (x, bar.getCentreX()), bar.getY(), std::fabs (x - bar.getCentreX()), bar.getHeight()), 2.f);
        }
        g.setColour (dim); g.setFont (font (9.f));
        g.drawText ("-1", (int) bar.getX(), (int) bar.getBottom(), 16, 10, juce::Justification::left);
        g.drawText ("+1", (int) bar.getRight() - 16, (int) bar.getBottom(), 16, 10, juce::Justification::right);
        g.setColour (text); g.setFont (font (11.f));
        if (s.valid)
            g.drawText ("corr " + juce::String (s.corr, 2) + "   side " + juce::String ((int) s.width) + "%   bal " + juce::String (s.balance, 1),
                        c.getX() - 4, (int) bar.getBottom() + 9, c.getWidth() + 8, 14, juce::Justification::centred);
        else
            g.drawText ("no signal", c.getX(), (int) bar.getBottom() + 9, c.getWidth(), 14, juce::Justification::centred);
    }
}

void XRayEditor::drawTransients (juce::Graphics& g, juce::Rectangle<int> r, const xr::Stats& b, const xr::Stats& a)
{
    const xr::Stats* ss[2] = { &b, &a };
    const juce::Colour cc[2] = { beforeC, afterC };
    const char* names[2] = { "Before", "After" };
    for (int k = 0; k < 2; ++k)
    {
        const int y = r.getY() + k * 36;
        const auto& s = *ss[k];
        g.setColour (cc[k]); g.setFont (font (11.f, true)); g.drawText (names[k], r.getX(), y, 50, 14, juce::Justification::left);
        auto bar = juce::Rectangle<float> ((float) r.getX() + 52.f, (float) y + 3.f, 150.f, 8.f);
        g.setColour (juce::Colour (0xff0f1216)); g.fillRoundedRectangle (bar, 3.f);
        g.setColour (text); g.setFont (font (11.f));
        if (s.valid)
        {
            g.setColour (cc[k]); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.f, 1.f, s.punch / 8.f)), 3.f);
            g.setColour (text);
            g.drawText ("punch " + juce::String (s.punch, 1) + " dB   crest " + juce::String (s.crest, 1) + " dB", r.getX() + 52, y + 14, r.getWidth() - 52, 14, juce::Justification::left);
        }
        else { g.setColour (dim); g.drawText ("no signal", r.getX() + 52, y + 14, 120, 14, juce::Justification::left); }
    }
}

void XRayEditor::drawGain (juce::Graphics& g, juce::Rectangle<int> r, const xr::Stats& b, const xr::Stats& a)
{
    const xr::Stats* ss[2] = { &b, &a };
    const juce::Colour cc[2] = { beforeC, afterC };
    const char* names[2] = { "Before", "After" };
    const float lo = -60.f, hi = 0.f;
    const int labelW = 54, textW = 190;
    for (int k = 0; k < 2; ++k)
    {
        const int y = r.getY() + k * 32;
        const auto& s = *ss[k];
        g.setColour (cc[k]); g.setFont (font (11.f, true)); g.drawText (names[k], r.getX(), y, labelW, 16, juce::Justification::left);
        auto bar = juce::Rectangle<float> ((float) r.getX() + labelW, (float) y + 2.f, (float) r.getWidth() - labelW - textW, 12.f);
        g.setColour (juce::Colour (0xff0f1216)); g.fillRoundedRectangle (bar, 3.f);
        auto xOf = [&] (float db) { return bar.getX() + juce::jlimit (0.f, 1.f, (db - lo) / (hi - lo)) * bar.getWidth(); };
        if (s.valid)
        {
            const auto state = xr::gainState (s.rms, s.peak);
            const auto col = state == xr::GainState::Healthy ? green : state == xr::GainState::Quiet ? beforeC : red;
            g.setColour (col.withAlpha (0.85f)); g.fillRoundedRectangle (bar.withRight (xOf (s.rms)), 3.f);
            g.setColour (text); g.fillRect (xOf (s.peak) - 1.f, bar.getY() - 1.f, 2.f, bar.getHeight() + 2.f);
            g.setFont (font (11.f)); g.setColour (text);
            g.drawText (juce::String (xr::gainStateName (state)) + "  rms " + dbText (s.rms) + "  pk " + dbText (s.peak),
                        (int) bar.getRight() + 8, y, textW - 8, 16, juce::Justification::left);
            const float trimNeeded = xr::gainToReference (s.rms);
            g.setColour (dim); g.setFont (font (10.f));
            g.drawText (std::fabs (trimNeeded) < 1.f ? "on the -18 dBFS reference" : juce::String (trimNeeded > 0 ? "+" : "") + juce::String (trimNeeded, 1) + " dB to reach -18",
                        (int) bar.getRight() + 8, y + 15, textW - 8, 12, juce::Justification::left);
        }
        else { g.setColour (dim); g.setFont (font (11.f)); g.drawText ("no signal", (int) bar.getRight() + 8, y, textW - 8, 16, juce::Justification::left); }
        // reference marker at -18 dBFS RMS
        g.setColour (dim); g.drawVerticalLine ((int) xOf (xr::kRefRmsDb), bar.getY() - 3.f, bar.getBottom() + 3.f);
    }
    const float m = proc.ui.matchDb.load();
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("Aim for about -18 dBFS RMS into the next plug-in (marker). Bar = RMS, white tick = peak."
                + juce::String (std::fabs (m) > 0.05f ? "  Level Match is applying " + juce::String (m, 1) + " dB." : ""),
                r.getX(), r.getBottom() - 14, r.getWidth(), 12, juce::Justification::left);
}

void XRayEditor::drawTimeCalc (juce::Graphics& g, juce::Rectangle<int> panelR)
{
    const double tempo = proc.currentBpm();
    g.setColour (text); g.setFont (font (12.f, true));
    g.drawText (juce::String (tempo, 1) + " BPM", panelR.getX() + 10, panelR.getY() + 24, 80, 22, juce::Justification::left);
    auto r = panelR.reduced (10, 0).withTrimmedTop (56);
    const int c0 = r.getX(), w0 = 48, wc = (r.getWidth() - w0) / 4;
    g.setColour (dim); g.setFont (font (10.f, true));
    const char* heads[4] = { "Straight", "Dotted", "Triplet", "Rate" };
    for (int i = 0; i < 4; ++i) g.drawText (heads[i], c0 + w0 + i * wc, r.getY(), wc, 14, juce::Justification::centredLeft);
    int n = 0; const auto* rows = xr::noteRows (n);
    for (int i = 0; i < n; ++i)
    {
        const int y = r.getY() + 16 + i * 19;
        if (i % 2 == 0) { g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRect (r.getX(), y, r.getWidth(), 19); }
        g.setColour (text); g.setFont (font (12.f, true)); g.drawText (rows[i].name, c0, y, w0, 19, juce::Justification::centredLeft);
        g.setFont (font (12.f));
        for (int k = 0; k < 3; ++k) g.drawText (juce::String (xr::fmtMs (xr::noteMs (tempo, rows[i].beats, k))), c0 + w0 + k * wc, y, wc, 19, juce::Justification::centredLeft);
        const double hz = xr::msToHz (xr::noteMs (tempo, rows[i].beats, 0));
        g.setColour (dim); g.drawText (juce::String (hz, hz < 10 ? 2 : 1) + " Hz", c0 + w0 + 3 * wc, y, wc, 19, juce::Justification::centredLeft);
    }
    const int y = r.getY() + 16 + n * 19 + 6;
    g.setColour (dim); g.setFont (font (11.f));
    g.drawFittedText ("Reverb pre-delay: " + juce::String (xr::fmtMs (xr::noteMs (tempo, 0.0625, 0))) + " to " + juce::String (xr::fmtMs (xr::noteMs (tempo, 0.125, 0)))
                      + "   Decay: about " + juce::String (xr::fmtMs (xr::barMs (tempo))) + " (1 bar)",
                      r.getX(), y, r.getWidth(), 28, juce::Justification::topLeft, 2);
}
