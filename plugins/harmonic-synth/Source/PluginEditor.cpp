#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff111318), bg2 (0xff22262e), panel (0xff1a1d23), ink (0xffe9e4d8);
const juce::Colour cA (0xff7fc4e8), cB (0xffe8945a), cSpec (0xff6cc5b0), cFilt (0xffe8c547), cEnv (0xffe0874a);
const juce::Colour cLfo (0xff9b8be0), cRes (0xffe07aa8), cVoice (0xff8fb8de);
constexpr int kBaseW = 1120, kBaseH = 700;
constexpr float kFloorDb = -60.f;
}

HsLookAndFeel::HsLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2f37));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e2228));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cSpec.withAlpha (0.45f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2f37));
    setColour (juce::TextButton::buttonOnColourId, cSpec.withAlpha (0.55f));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0e1013));
    setColour (juce::TooltipWindow::textColourId, ink);
}

void HsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.12f);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.3f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff474d57), cx, cy - ir, juce::Colour (0xff17191d), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.6f, 1.2f);
    g.setColour (ink); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void HsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    const auto col = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (on ? col.withAlpha (0.25f) : juce::Colours::white.withAlpha (highlighted ? 0.08f : 0.04f));
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (on ? col : juce::Colours::white.withAlpha (0.2f));
    g.drawRoundedRectangle (r, 4.f, 1.f);
    const float d = juce::jmin (8.f, r.getHeight() * 0.4f);
    auto led = juce::Rectangle<float> (r.getX() + 6.f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (on ? col : juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (led);
    g.setColour (ink.withAlpha (on ? 1.f : 0.6f));
    g.setFont (juce::FontOptions (juce::jmin (13.f, r.getHeight() * 0.55f), juce::Font::bold));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.f), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------
// Partial editor
juce::Rectangle<float> PartialEditor::plot() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (30.f * scale).withTrimmedBottom (16.f * scale).withTrimmedTop (6.f * scale).withTrimmedRight (6.f * scale);
}
int PartialEditor::barAt (float x) const
{
    auto p = plot();
    return juce::jlimit (0, hs::kPartials - 1, (int) ((x - p.getX()) / (p.getWidth() / (float) hs::kPartials)));
}
float PartialEditor::yOf (float v) const
{
    auto p = plot();
    const float t = dbScale ? juce::jlimit (0.f, 1.f, (20.f * std::log10 (juce::jmax (1e-9f, v)) - kFloorDb) / -kFloorDb) : juce::jlimit (0.f, 1.f, v);
    return p.getBottom() - t * p.getHeight();
}
float PartialEditor::valueAtY (float y) const
{
    auto p = plot();
    const float t = juce::jlimit (0.f, 1.f, (p.getBottom() - y) / p.getHeight());
    if (! dbScale) return t;
    if (t < 0.015f) return 0.f;
    return std::pow (10.f, (kFloorDb + t * -kFloorDb) / 20.f);
}

void PartialEditor::paint (juce::Graphics& g)
{
    auto p = plot();
    g.setColour (juce::Colours::black.withAlpha (0.32f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f * scale);
    g.setFont (juce::FontOptions (9.5f * scale));
    const auto prm = proc.readParams();

    if (view == 2)
    {
        const auto& t = proc.getTable();
        if (t.frames <= 0)
        {
            g.setColour (ink.withAlpha (0.5f)); g.setFont (juce::FontOptions (13.f * scale));
            g.drawFittedText ("No resynthesis table yet.\nImport a recording of a single note (WAV, AIFF, FLAC, Ogg or MP3):\n"
                              "Harmonic Synth finds its pitch and measures 64 harmonics in up to 32 frames.",
                              getLocalBounds().reduced (20), juce::Justification::centred, 4);
            return;
        }
        // spectrogram: x = frame (time), y = partial (1 at the bottom), brightness = level
        const float cw = p.getWidth() / (float) t.frames, rh = p.getHeight() / (float) hs::kPartials;
        for (int k = 0; k < t.frames; ++k)
            for (int n = 0; n < hs::kPartials; ++n)
            {
                const float v = t.at (k, n);
                if (v <= 0) continue;
                const float d = juce::jlimit (0.f, 1.f, (20.f * std::log10 (v) - kFloorDb) / -kFloorDb);
                if (d <= 0) continue;
                const auto c = cRes.withMultipliedSaturation (1.f - 0.6f * d).withAlpha (0.15f + 0.85f * d).interpolatedWith (juce::Colours::white, d * d * 0.6f);
                g.setColour (c);
                g.fillRect (juce::Rectangle<float> (p.getX() + cw * (float) k, p.getBottom() - rh * (float) (n + 1), cw + 0.5f, rh + 0.5f));
            }
        g.setColour (ink.withAlpha (0.35f));
        for (int n : { 1, 8, 16, 32, 64 })
            g.drawText (juce::String (n), juce::Rectangle<float> (0, p.getBottom() - rh * (float) n, 26.f * scale, rh * 2.f).toNearestInt(), juce::Justification::centredRight);
        for (int k = 0; k < t.frames; k += juce::jmax (1, t.frames / 8))
            g.drawText (juce::String (k * t.frameSec, 2) + " s", juce::Rectangle<float> (p.getX() + cw * (float) k, p.getBottom() + 2.f, 60.f * scale, 12.f * scale).toNearestInt(), juce::Justification::left);
        // selected frame and live playhead
        const int sel = juce::jlimit (0, t.frames - 1, selectedFrame);
        g.setColour (ink.withAlpha (0.8f));
        g.drawRect (juce::Rectangle<float> (p.getX() + cw * (float) sel, p.getY(), cw, p.getHeight()), 1.5f);
        const float lf = proc.engine().liveFrame.load();
        if (proc.engine().activeVoices.load() > 0 && prm.source == 1 && lf >= 0)
        {
            const float x = p.getX() + cw * (lf + 0.5f);
            g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawLine (x, p.getY(), x, p.getBottom(), 2.f * scale);
        }
        g.setColour (ink.withAlpha (0.6f)); g.setFont (juce::FontOptions (10.f * scale, juce::Font::bold));
        g.drawText ("FRAME " + juce::String (sel + 1) + " / " + juce::String (t.frames) + "  (click to select)", p.reduced (6.f * scale, 4.f * scale).toNearestInt(), juce::Justification::topRight);
        return;
    }

    // grid
    if (dbScale)
        for (int d = 0; d >= (int) kFloorDb; d -= 12)
        {
            const float y = yOf (std::pow (10.f, (float) d / 20.f));
            g.setColour (juce::Colours::white.withAlpha (d == 0 ? 0.12f : 0.05f)); g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
            g.setColour (ink.withAlpha (0.35f));
            g.drawText (juce::String (d), juce::Rectangle<float> (0, y - 6.f * scale, 26.f * scale, 12.f * scale).toNearestInt(), juce::Justification::centredRight);
        }
    else
        for (int k = 0; k <= 4; ++k)
        {
            const float y = yOf ((float) k / 4.f);
            g.setColour (juce::Colours::white.withAlpha (k == 4 ? 0.12f : 0.05f)); g.drawHorizontalLine ((int) y, p.getX(), p.getRight());
            g.setColour (ink.withAlpha (0.35f));
            g.drawText (juce::String (k * 25) + "%", juce::Rectangle<float> (0, y - 6.f * scale, 28.f * scale, 12.f * scale).toNearestInt(), juce::Justification::centredRight);
        }

    const auto mine = proc.getSpectrum (view), other = proc.getSpectrum (1 - view);
    const auto col = view == 0 ? cA : cB, otherCol = view == 0 ? cB : cA;
    const float bw = p.getWidth() / (float) hs::kPartials;
    const int count = prm.partials;
    for (int n = 0; n < hs::kPartials; ++n)
    {
        const float x = p.getX() + bw * (float) n;
        const float alpha = n < count ? 1.f : 0.3f;
        if (n % 8 == 7) { g.setColour (juce::Colours::white.withAlpha (0.04f)); g.fillRect (x + bw - 0.5f, p.getY(), 1.f, p.getHeight()); }
        if (n == hoverBar) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (x, p.getY(), bw, p.getHeight()); }
        const float v = mine[(size_t) n];
        if (v > 0)
        {
            const float y = yOf (v);
            auto bar = juce::Rectangle<float> (x + bw * 0.12f, y, bw * 0.76f, p.getBottom() - y);
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.95f * alpha), 0, y, col.withAlpha (0.35f * alpha), 0, p.getBottom(), false));
            g.fillRect (bar);
            g.setColour (col.brighter (0.4f).withAlpha (alpha)); g.fillRect (bar.withHeight (2.f * scale));
        }
        const float ov = other[(size_t) n];
        if (ov > 0)
        {
            g.setColour (otherCol.withAlpha (0.55f * alpha));
            g.fillRect (juce::Rectangle<float> (x + bw * 0.2f, yOf (ov) - 1.f, bw * 0.6f, 2.f));
        }
    }
    // live partial levels of the newest voice (after brightness, filter and damping), scaled to the bars
    if (proc.engine().activeVoices.load() > 0 && prm.source == 0)
    {
        float lv[hs::kPartials], mx = 0, ref = 0;
        for (int n = 0; n < hs::kPartials; ++n) { lv[n] = proc.engine().live[(size_t) n].load(); mx = juce::jmax (mx, lv[n]); }
        const float morph = proc.engine().liveMorph.load();
        for (int n = 0; n < hs::kPartials; ++n) ref = juce::jmax (ref, mine[(size_t) n] * (1.f - morph) + other[(size_t) n] * morph);
        if (mx > 0)
            for (int n = 0; n < hs::kPartials; ++n)
                if (lv[n] > 0)
                {
                    const float v = juce::jmin (1.f, lv[n] / mx * juce::jmax (ref, 1e-6f));
                    g.setColour (juce::Colours::white.withAlpha (0.85f));
                    g.fillEllipse (p.getX() + bw * ((float) n + 0.5f) - 2.5f * scale, yOf (v) - 2.5f * scale, 5.f * scale, 5.f * scale);
                }
    }
    g.setColour (ink.withAlpha (0.35f));
    for (int n : { 1, 8, 16, 24, 32, 40, 48, 56, 64 })
        g.drawText (juce::String (n), juce::Rectangle<float> (p.getX() + bw * (float) (n - 1) - 8.f * scale, p.getBottom() + 2.f, bw + 16.f * scale, 12.f * scale).toNearestInt(), juce::Justification::centred);
    if (hoverBar >= 0)
    {
        const float v = mine[(size_t) hoverBar];
        g.setColour (ink.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.5f * scale));
        g.drawText ("partial " + juce::String (hoverBar + 1) + ":  " + (v > 0 ? juce::String (20.f * std::log10 (v), 1) + " dB" : juce::String ("off")),
                    p.reduced (6.f * scale, 4.f * scale).toNearestInt(), juce::Justification::topRight);
    }
}

void PartialEditor::paintAt (const juce::MouseEvent& e)
{
    const int bar = barAt ((float) e.x);
    const float v = e.mods.isRightButtonDown() || e.mods.isAltDown() ? 0.f : valueAtY ((float) e.y);
    auto spec = proc.getSpectrum (view);
    if (lastBar < 0 || lastBar == bar) spec[(size_t) bar] = v;
    else
    {   // fill the bars between the last and this mouse position, so fast strokes leave no gaps
        const int a = lastBar, step = bar > a ? 1 : -1;
        for (int k = a; k != bar + step; k += step)
        {
            const float t = (float) (k - a) / (float) (bar - a);
            spec[(size_t) k] = lastValue + (v - lastValue) * t;
        }
    }
    lastBar = bar; lastValue = v;
    proc.setSpectrum (view, spec);
    repaint();
}

void PartialEditor::mouseDown (const juce::MouseEvent& e)
{
    if (view == 2)
    {
        const auto& t = proc.getTable();
        if (t.frames > 0)
        {
            auto p = plot();
            selectedFrame = juce::jlimit (0, t.frames - 1, (int) (((float) e.x - p.getX()) / (p.getWidth() / (float) t.frames)));
            repaint();
        }
        return;
    }
    lastBar = -1;
    paintAt (e);
}

void PartialEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (view == 2) { mouseDown (e); return; }
    paintAt (e);
    hoverBar = barAt ((float) e.x);
}

void PartialEditor::mouseMove (const juce::MouseEvent& e)
{
    const int b = view == 2 ? -1 : barAt ((float) e.x);
    if (b != hoverBar) { hoverBar = b; repaint(); }
}

// ------------------------------------------------------------------------------------------------
HarmonicSynthEditor::Knob& HarmonicSynthEditor::knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c)
{
    knobs.push_back (std::make_unique<Knob>());
    auto& k = *knobs.back();
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, c);
    k.s.setTooltip (tip);
    auto* prm = proc.apvts.getParameter (id);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.s.onValueChange = [&k, prm] { k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    k.name.setInterceptsMouseClicks (false, false);
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, c.brighter (0.3f));
    k.value.setInterceptsMouseClicks (false, false);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    return k;
}

HarmonicSynthEditor::Toggle& HarmonicSynthEditor::toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c)
{
    toggles.push_back (std::make_unique<Toggle>());
    auto& t = *toggles.back();
    t.b.setButtonText (text); t.b.setTooltip (tip);
    t.b.setColour (juce::ToggleButton::tickColourId, c);
    t.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
    addAndMakeVisible (t.b);
    return t;
}

HarmonicSynthEditor::Combo& HarmonicSynthEditor::combo (const char* id, const juce::String& title, const juce::String& tip)
{
    combos.push_back (std::make_unique<Combo>());
    auto& c = *combos.back();
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.c.addItemList (ch->choices, 1);
    c.c.setTooltip (tip);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
    c.name.setText (title, juce::dontSendNotification); c.name.setJustificationType (juce::Justification::centred);
    c.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    addAndMakeVisible (c.c); addAndMakeVisible (c.name);
    return c;
}

HarmonicSynthEditor::HarmonicSynthEditor (HarmonicSynthProcessor& p) : AudioProcessorEditor (&p), proc (p), partials (p)
{
    setLookAndFeel (&laf);
    auto K = [] (Section& s, Knob& k, int col, int row) { s.cells.push_back ({ &k, nullptr, nullptr, col, row }); };
    auto C = [] (Section& s, Combo& c, int col, int row) { s.cells.push_back ({ nullptr, &c, nullptr, col, row }); };
    auto T = [] (Section& s, Toggle& t, int col, int row) { s.cells.push_back ({ nullptr, nullptr, &t, col, row }); };

    {
        Section s { "SPECTRUM", cSpec, 3, {}, {} };
        K (s, knob ("morph", "MORPH", "Draw A/B: crossfades spectrum A into B, partial by partial. Resynth: the start position in the table.", cSpec), 0, 0);
        K (s, knob ("partials", "PARTIALS", "How many partials play (1 to 64). Fewer is darker and cheaper on CPU.", cSpec), 1, 0);
        K (s, knob ("tilt", "BRIGHT", "Tilts the whole spectrum in dB per octave: up for brighter, down for darker. The level stays matched.", cSpec), 2, 0);
        K (s, knob ("oddeven", "ODD/EVEN", "Left removes the even partials (hollow, clarinet-like); right removes the odd ones (octave-up, organ-like). The fundamental stays.", cSpec), 0, 1);
        K (s, knob ("stretch", "STRETCH", "Moves the partials off the harmonic series: up a little for piano-like stretch, further for bells and metal; down squeezes them.", cSpec), 1, 1);
        K (s, knob ("damping", "DAMPING", "Higher partials die away faster, in proportion to their frequency, like a plucked or struck string.", cSpec), 2, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "SPECTRAL FILTER", cFilt, 3, {}, {} };
        C (s, combo ("ftype", "TYPE", "Shapes the partial levels directly (no phase smear): 4-pole low and high pass, band pass, and Comb, which puts peaks at multiples of the cutoff (a phaser-like sweep)."), 0, 0);
        K (s, knob ("cutoff", "CUTOFF", "Filter cutoff (comb: the peak spacing). Key Track, the mod envelope, the LFO and velocity move it from here.", cFilt), 1, 0);
        K (s, knob ("reso", "RESO", "Resonance: a peak at the cutoff that rings out the partials near it (comb: sharper peaks).", cFilt), 2, 0);
        K (s, knob ("fenv", "ENV", "Mod envelope to cutoff, up to +-6 octaves.", cFilt), 0, 1);
        K (s, knob ("keytrack", "KEY TRK", "How much the cutoff follows the note (from middle C). 100% keeps the same partials under the filter on every note.", cFilt), 1, 1);
        K (s, knob ("fvel", "VEL", "Velocity opens the filter, up to 3 octaves.", cFilt), 2, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "ENVELOPES", cEnv, 5, {}, {} };
        K (s, knob ("ampattack", "AMP A", "Amp attack.", cEnv), 0, 0);
        K (s, knob ("ampdecay", "AMP D", "Amp decay.", cEnv), 1, 0);
        K (s, knob ("ampsustain", "AMP S", "Amp sustain. Resynth sounds keep their own envelope with this at 100%.", cEnv), 2, 0);
        K (s, knob ("amprelease", "AMP R", "Amp release.", cEnv), 3, 0);
        K (s, knob ("velamp", "VEL", "How much velocity changes the level.", cEnv), 4, 0);
        K (s, knob ("envattack", "MOD A", "Mod envelope attack.", cLfo.interpolatedWith (cEnv, 0.5f)), 0, 1);
        K (s, knob ("envdecay", "MOD D", "Mod envelope decay.", cLfo.interpolatedWith (cEnv, 0.5f)), 1, 1);
        K (s, knob ("envsustain", "MOD S", "Mod envelope sustain.", cLfo.interpolatedWith (cEnv, 0.5f)), 2, 1);
        K (s, knob ("envrelease", "MOD R", "Mod envelope release.", cLfo.interpolatedWith (cEnv, 0.5f)), 3, 1);
        K (s, knob ("envmorph", "> MORPH", "Mod envelope to Morph: sweep from spectrum A to B on every note (or move through the resynth table).", cSpec), 4, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "LFO", cLfo, 3, {}, {} };
        C (s, combo ("lfoshape", "SHAPE", "LFO waveform. S&H picks a new random value each cycle."), 0, 0);
        C (s, combo ("lfosync", "SYNC", "Free runs at Rate; a note value locks the LFO to the host tempo and bar."), 1, 0);
        K (s, knob ("lforate", "RATE", "LFO rate when Sync is Free.", cLfo), 2, 0);
        K (s, knob ("lfomorph", "> MORPH", "LFO to Morph: the spectrum breathes between A and B.", cLfo), 0, 1);
        K (s, knob ("lfocut", "> CUTOFF", "LFO to cutoff, up to +-3 octaves.", cLfo), 1, 1);
        K (s, knob ("lfopitch", "> PITCH", "LFO to pitch, up to +-2 semitones (vibrato). The mod wheel adds a 5.5 Hz vibrato too.", cLfo), 2, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "SOURCE", cRes, 2, {}, {} };
        C (s, combo ("source", "SOURCE", "Draw A/B: the two drawn spectra, morphed. Resynth: the table analysed from an imported sound (or a preset's built-in table)."), 0, 0);
        K (s, knob ("scan", "SCAN", "Resynth: how fast each note plays through the table. 100% is the speed of the original sound; Manual holds the frame set by Morph.", cRes), 1, 0);
        T (s, toggle ("scanloop", "LOOP", "Resynth: loop through the table instead of holding the last frame.", cRes), 0, 1);
        C (s, combo ("phase", "PHASE", "Start phase of the partials. Aligned: all from zero (peaky, classic waveforms). Spread: phases that keep the peak level low. Random: new on every note."), 1, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "VOICE", cVoice, 4, {}, {} };
        C (s, combo ("voicemode", "MODE", "Poly: 16 voices. Mono: one voice, every note retriggers. Legato: one voice, overlapping notes slide without retriggering."), 0, 0);
        K (s, knob ("glide", "GLIDE", "Glide time between notes.", cVoice), 1, 0);
        K (s, knob ("detune", "DETUNE", "Detunes every partial by its own small random amount: chorus and ensemble shimmer.", cVoice), 2, 0);
        K (s, knob ("width", "WIDTH", "Spreads the partials across the stereo field (the fundamental stays centred).", cVoice), 3, 0);
        K (s, knob ("tune", "TUNE", "Coarse tune in semitones.", cVoice), 0, 1);
        K (s, knob ("fine", "FINE", "Fine tune in cents.", cVoice), 1, 1);
        K (s, knob ("bend", "BEND", "Pitch bend range.", cVoice), 2, 1);
        K (s, knob ("volume", "VOLUME", "Output level.", ink), 3, 1);
        rowB.push_back (std::move (s));
    }

    addAndMakeVisible (partials);
    for (auto* b : { &tabA, &tabB, &tabT })
    {
        b->setClickingTogglesState (false);
        b->setRadioGroupId (1);
        addAndMakeVisible (*b);
    }
    tabA.setTooltip ("Draw spectrum A."); tabB.setTooltip ("Draw spectrum B. Morph crossfades A into B.");
    tabT.setTooltip ("The resynthesis table: 64 harmonics over time, analysed from an imported sound.");
    tabA.onClick = [this] { setView (0); };
    tabB.onClick = [this] { setView (1); };
    tabT.onClick = [this] { setView (2); };

    shapeBox.setTextWhenNothingSelected ("Load shape...");
    for (int s = 0; s < hs::NumShapes; ++s) shapeBox.addItem (hs::shapeName (s), s + 1);
    shapeBox.setTooltip ("Replace the spectrum with a built-in shape.");
    shapeBox.onChange = [this]
    {
        const int id = shapeBox.getSelectedId();
        if (id > 0) editSpectrum ([id] (hs::Spectrum& a) { a = hs::makeShape (id - 1); });
        shapeBox.setSelectedId (0, juce::dontSendNotification);
    };
    randomBtn.setTooltip ("A new random spectrum (a random slope with random partials boosted and cut).");
    randomBtn.onClick = [this]
    {
        editSpectrum ([this] (hs::Spectrum& a)
        {
            const float slope = 0.3f + rng.nextFloat() * 1.4f;
            const float holes = rng.nextFloat() * 0.5f;
            for (int n = 0; n < hs::kPartials; ++n)
            {
                float v = std::pow ((float) (n + 1), -slope) * (0.3f + 0.7f * rng.nextFloat());
                if (n > 0 && rng.nextFloat() < holes) v = 0;
                if (rng.nextFloat() < 0.08f) v = juce::jmin (1.f, v * 4.f);
                a[(size_t) n] = v;
            }
            a[0] = juce::jmax (a[0], 0.5f);
            hs::normalisePeak (a.data(), hs::kPartials);
        });
    };
    smoothBtn.setTooltip ("Smooth the spectrum (averages each partial with its neighbours in dB).");
    smoothBtn.onClick = [this]
    {
        editSpectrum ([] (hs::Spectrum& a)
        {
            hs::Spectrum d {};
            for (int n = 0; n < hs::kPartials; ++n) d[(size_t) n] = 20.f * std::log10 (juce::jmax (1e-3f, a[(size_t) n]));
            for (int n = 0; n < hs::kPartials; ++n)
            {
                const float l = d[(size_t) juce::jmax (0, n - 1)], r = d[(size_t) juce::jmin (hs::kPartials - 1, n + 1)];
                const float v = 0.25f * l + 0.5f * d[(size_t) n] + 0.25f * r;
                a[(size_t) n] = v <= -59.f ? 0.f : std::pow (10.f, v / 20.f);
            }
        });
    };
    clearBtn.setTooltip ("Silence every partial, to draw from scratch.");
    clearBtn.onClick = [this] { editSpectrum ([] (hs::Spectrum& a) { a.fill (0.f); }); };
    copyBtn.setTooltip ("Copy this spectrum to the other one.");
    copyBtn.onClick = [this]
    {
        const int v = partials.view;
        proc.setSpectrum (1 - v, proc.getSpectrum (v));
        partials.repaint();
    };
    swapBtn.setTooltip ("Swap spectra A and B.");
    swapBtn.onClick = [this]
    {
        const auto a = proc.getSpectrum (0), b = proc.getSpectrum (1);
        proc.setSpectrum (0, b); proc.setSpectrum (1, a);
        partials.repaint();
    };
    scaleBtn.setTooltip ("Switch the bar scale between dB (see quiet partials) and linear.");
    scaleBtn.onClick = [this]
    {
        partials.dbScale = ! partials.dbScale;
        scaleBtn.setButtonText (partials.dbScale ? "dB" : "Lin");
        partials.repaint();
    };
    importBtn.setTooltip ("Analyse a recording of a single note into the resynthesis table (and switch Source to Resynth).");
    importBtn.onClick = [this] { importAudio(); };
    toABtn.setTooltip ("Copy the selected frame of the table to spectrum A, to edit it by hand.");
    toBBtn.setTooltip ("Copy the selected frame of the table to spectrum B.");
    auto frameTo = [this] (int slot)
    {
        const auto& t = proc.getTable();
        if (t.frames <= 0) return;
        proc.setSpectrum (slot, hs::tableFrame (t, partials.selectedFrame));
        status.setText ("Frame " + juce::String (partials.selectedFrame + 1) + " copied to " + (slot == 0 ? "A" : "B") + ". Set Source to Draw A/B to play it.", juce::dontSendNotification);
    };
    toABtn.onClick = [frameTo] { frameTo (0); };
    toBBtn.onClick = [frameTo] { frameTo (1); };
    for (auto* b : { &randomBtn, &smoothBtn, &clearBtn, &copyBtn, &swapBtn, &scaleBtn, &importBtn, &toABtn, &toBBtn }) addAndMakeVisible (*b);
    addAndMakeVisible (shapeBox);
    status.setColour (juce::Label::textColourId, ink.withAlpha (0.6f));
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
        partials.repaint();
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    save.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", proc.currentPresetName); w->addButton ("Save", 1); w->addButton ("Cancel", 0);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1 && proc.saveUserPreset (w->getTextEditorContents ("n"))) refreshPresetMenu();
            delete w;
        }));
    };
    help.setColour (juce::Label::textColourId, ink.withAlpha (0.5f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Drag across the bars to draw partials (right-drag erases). Hover a control for help; double-click a knob to reset it.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setView (proc.readParams().source == 1 ? 2 : 0);
    setResizable (true, true);
    setResizeLimits (840, 525, 1960, 1225);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

HarmonicSynthEditor::~HarmonicSynthEditor() { setLookAndFeel (nullptr); }

void HarmonicSynthEditor::setView (int v)
{
    partials.view = v;
    tabA.setToggleState (v == 0, juce::dontSendNotification);
    tabB.setToggleState (v == 1, juce::dontSendNotification);
    tabT.setToggleState (v == 2, juce::dontSendNotification);
    tabA.setColour (juce::TextButton::buttonOnColourId, cA.withAlpha (0.6f));
    tabB.setColour (juce::TextButton::buttonOnColourId, cB.withAlpha (0.6f));
    tabT.setColour (juce::TextButton::buttonOnColourId, cRes.withAlpha (0.6f));
    copyBtn.setButtonText (v == 1 ? "B > A" : "A > B");
    updateTools();
    partials.repaint();
}

void HarmonicSynthEditor::updateTools()
{
    const bool draw = partials.view != 2;
    for (juce::Component* c : { (juce::Component*) &shapeBox, (juce::Component*) &randomBtn, (juce::Component*) &smoothBtn, (juce::Component*) &clearBtn,
                                (juce::Component*) &copyBtn, (juce::Component*) &swapBtn, (juce::Component*) &scaleBtn })
        c->setVisible (draw);
    toABtn.setVisible (! draw); toBBtn.setVisible (! draw);
    if (! draw && status.getText().isEmpty()) status.setText (proc.importInfo(), juce::dontSendNotification);
}

void HarmonicSynthEditor::editSpectrum (const std::function<void (hs::Spectrum&)>& f)
{
    if (partials.view == 2) return;
    auto a = proc.getSpectrum (partials.view);
    f (a);
    proc.setSpectrum (partials.view, a);
    partials.repaint();
}

void HarmonicSynthEditor::importAudio()
{
    chooser = std::make_unique<juce::FileChooser> ("Import a single note to resynthesise",
                                                   juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        const auto err = proc.importAudio (f);
        if (err.isNotEmpty()) { status.setText ("Import failed: " + err, juce::dontSendNotification); return; }
        partials.selectedFrame = 0;
        setView (2);
        status.setText (proc.importInfo(), juce::dontSendNotification);
    });
}

void HarmonicSynthEditor::timerCallback()
{
    const float v = proc.engine().outPeak.load();
    mOut = v > mOut ? v : mOut * 0.85f + v * 0.15f;
    if (! presetBox.isPopupActive() && presetBox.getText() != proc.currentPresetName)
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    if (seenTable != proc.tableVersion())
    {
        seenTable = proc.tableVersion();
        if (partials.view == 2) status.setText (proc.importInfo(), juce::dontSendNotification);
    }
    partials.repaint();
    repaint (outArea.expanded (4));
}

void HarmonicSynthEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = hs::getFactoryPresets();
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu subMenu; juce::String subName;
    auto flush = [&] { if (subMenu.getNumItems() > 0) menu->addSubMenu (subName, subMenu); subMenu = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != all[i].category) { flush(); subName = all[i].category; }
        subMenu.addItem ((int) i + 1, all[i].name);
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void HarmonicSynthEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    partials.repaint();
}

void HarmonicSynthEditor::paintOutput (juce::Graphics& g, float s)
{
    const auto p = proc.readParams();
    const auto& eng = proc.engine();
    auto r = outArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
    g.setColour (cFilt.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
    g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
    g.drawText ("OUTPUT", r.withHeight (24.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);

    auto in = r.reduced (8.f * s, 6.f * s).withTrimmedTop (20.f * s);
    auto meter = in.removeFromRight (6.f * s); in.removeFromRight (6.f * s);
    auto info = in.removeFromBottom (30.f * s);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (in, 5.f * s);
    in = in.reduced (4.f * s);
    auto xOf = [&] (double f) { return in.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * in.getWidth(); };
    auto yOf = [&] (double d) { return in.getY() + (float) (-d / 66.0 + 6.0 / 66.0) * in.getHeight(); };   // +6 .. -60 dB
    g.setFont (juce::FontOptions (9.5f * s));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) xOf (f), in.getY(), in.getBottom());
        g.setColour (ink.withAlpha (0.3f));
        g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) + 2, (int) in.getBottom() - (int) (12 * s), 30, (int) (12 * s), juce::Justification::left);
    }
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawHorizontalLine ((int) yOf (0), in.getX(), in.getRight());

    const bool playing = eng.activeVoices.load() > 0;
    const float fc = playing ? eng.liveCutoff.load() : p.cutoff;
    if (p.filtType != hs::FiltOff)
    {
        juce::Path path;
        for (int i = 0; i <= 200; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, i / 200.0);
            const float y = juce::jlimit (in.getY(), in.getBottom(), yOf (hs::filterGainDb (p.filtType, juce::jmax (20.f, fc), p.reso, (float) f)));
            if (i == 0) path.startNewSubPath (xOf (f), y); else path.lineTo (xOf (f), y);
        }
        g.setColour (cFilt.withAlpha (0.7f)); g.strokePath (path, juce::PathStrokeType (1.5f * s));
    }
    if (playing)
    {
        const float f0 = eng.liveF0.load();
        float mx = 0;
        for (int n = 0; n < hs::kPartials; ++n) mx = juce::jmax (mx, eng.live[(size_t) n].load());
        if (mx > 0)
            for (int n = 0; n < hs::kPartials; ++n)
            {
                const float v = eng.live[(size_t) n].load();
                const double f = f0 * hs::partialRatio (n, p.stretch);
                if (v <= 0 || f < 20 || f > 20000) continue;
                const float d = 20.f * std::log10 (v / mx);
                if (d < -60) continue;
                const float x = xOf (f);
                g.setColour ((p.source == 1 ? cRes : cA).withAlpha (0.9f));
                g.drawLine (x, in.getBottom(), x, yOf (d), 2.f * s);
            }
    }
    g.setColour (ink.withAlpha (0.6f)); g.setFont (juce::FontOptions (10.5f * s));
    juce::String line1, line2;
    if (playing)
    {
        line1 << eng.activeVoices.load() << (eng.activeVoices.load() == 1 ? " voice, " : " voices, ") << juce::String (eng.liveF0.load(), 1) << " Hz";
        const float lf = eng.liveFrame.load();
        if (p.source == 1 && lf >= 0) line2 << "frame " << juce::String (lf + 1.f, 1) << " / " << proc.getTable().frames;
        else line2 << "morph " << juce::roundToInt (eng.liveMorph.load() * 100.f) << " %";
        if (p.filtType != hs::FiltOff) line2 << ", cutoff " << (fc >= 1000 ? juce::String (fc / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (fc)) + " Hz");
    }
    else { line1 = p.source == 1 ? "Resynth" : "Draw A/B"; line2 = "play a note to see its partials"; }
    g.drawText (line1, info.withHeight (info.getHeight() * 0.5f).toNearestInt(), juce::Justification::centredLeft);
    g.drawText (line2, info.withTrimmedTop (info.getHeight() * 0.5f).toNearestInt(), juce::Justification::centredLeft);

    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (meter, 2.f);
    const float lvl = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (mOut, -60.f) + 60.f) / 60.f);
    g.setColour (mOut > 0.98f ? juce::Colour (0xffd9605a) : cSpec); g.fillRoundedRectangle (meter.withTop (meter.getBottom() - lvl * meter.getHeight()), 2.f);
}

void HarmonicSynthEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = (float) getWidth() / kBaseW;
    g.setColour (ink); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("HARMONIC SYNTH", juce::roundToInt (18 * s), juce::roundToInt (10 * s), juce::roundToInt (240 * s), juce::roundToInt (28 * s), juce::Justification::left);
    g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText ("additive and resynthesis", juce::roundToInt (220 * s), juce::roundToInt (12 * s), juce::roundToInt (220 * s), juce::roundToInt (28 * s), juce::Justification::left);

    for (auto* row : { &rowA, &rowB })
        for (auto& sec : *row)
        {
            auto r = sec.bounds.toFloat();
            g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
            g.setColour (sec.colour.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
            g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
            g.drawText (sec.title, r.withHeight (24.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);
        }
    {
        auto r = editorArea.toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
        g.setColour (cSpec.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
        g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
        g.drawText ("PARTIALS", r.withHeight (26.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);
    }
    paintOutput (g, s);
}

void HarmonicSynthEditor::resized()
{
    const float s = (float) getWidth() / kBaseW;
    auto S = [s] (float v) { return juce::roundToInt (v * s); };
    partials.scale = s;

    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (9));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (S (4));
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (240)).reduced (S (4), 0));

    auto area = getLocalBounds().withTrimmedTop (S (50)).withTrimmedBottom (S (24)).reduced (S (12), 0);
    const int gap = S (8);
    auto e = area.removeFromTop (S (262)); area.removeFromTop (gap);
    const int rowH = (area.getHeight() - gap) / 2;
    auto a = area.removeFromTop (rowH); area.removeFromTop (gap);
    auto b = area;
    outArea = e.removeFromRight (S (270)); e.removeFromRight (gap);
    editorArea = e;

    {
        auto in = editorArea.reduced (S (8), S (5));
        auto head = in.removeFromTop (S (24));
        head.removeFromLeft (S (80));
        tabA.setBounds (head.removeFromLeft (S (44)).reduced (S (2), S (1)));
        tabB.setBounds (head.removeFromLeft (S (44)).reduced (S (2), S (1)));
        tabT.setBounds (head.removeFromLeft (S (90)).reduced (S (2), S (1)));
        head.removeFromLeft (S (10));
        importBtn.setBounds (head.removeFromRight (S (120)).reduced (S (2), S (1)));
        status.setBounds (head);
        status.setFont (juce::FontOptions (11.f * s));
        in.removeFromTop (S (4));
        auto tools = in.removeFromBottom (S (26));
        in.removeFromBottom (S (4));
        partials.setBounds (in);
        shapeBox.setBounds (tools.removeFromLeft (S (150)).reduced (S (2), S (1)));
        for (auto* btn : { &randomBtn, &smoothBtn, &clearBtn, &copyBtn, &swapBtn })
            btn->setBounds (tools.removeFromLeft (S (70)).reduced (S (2), S (1)));
        scaleBtn.setBounds (tools.removeFromRight (S (50)).reduced (S (2), S (1)));
        auto t2 = partials.getBounds().withY (tools.getY()).withHeight (tools.getHeight());
        toABtn.setBounds (t2.removeFromLeft (S (100)).reduced (S (2), S (1)));
        toBBtn.setBounds (t2.removeFromLeft (S (100)).reduced (S (2), S (1)));
    }

    auto layoutRow = [&] (std::vector<Section>& row, juce::Rectangle<int> rr)
    {
        int totalCols = 0; for (auto& sec : row) totalCols += sec.cols;
        const float colW = (float) (rr.getWidth() - gap * ((int) row.size() - 1)) / (float) totalCols;
        float x = (float) rr.getX();
        for (auto& sec : row)
        {
            const int w = juce::roundToInt (colW * (float) sec.cols);
            sec.bounds = juce::Rectangle<int> (juce::roundToInt (x), rr.getY(), w, rr.getHeight());
            x += (float) w + (float) gap;
            auto inner = sec.bounds.reduced (S (4), S (4));
            inner.removeFromTop (S (22));
            const float cw = (float) inner.getWidth() / (float) sec.cols, rh = (float) inner.getHeight() / 2.f;
            for (auto& c : sec.cells)
            {
                auto r = juce::Rectangle<float> ((float) inner.getX() + cw * (float) c.col, (float) inner.getY() + rh * (float) c.row, cw * (float) c.span, rh).toNearestInt();
                if (c.knob != nullptr)
                {
                    auto& k = *c.knob;
                    k.name.setBounds (r.removeFromTop (S (15)));
                    k.value.setBounds (r.removeFromBottom (S (15)));
                    k.s.setBounds (r);
                    k.name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                    k.value.setFont (juce::FontOptions (10.5f * s));
                }
                else if (c.combo != nullptr)
                {
                    c.combo->name.setBounds (r.removeFromTop (S (15)));
                    c.combo->name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                    c.combo->c.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (26))).translated (0, -S (8)));
                }
                else if (c.toggle != nullptr)
                {
                    r.removeFromTop (S (15));
                    c.toggle->b.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (28))).translated (0, -S (8)));
                }
            }
        }
    };
    layoutRow (rowA, a);
    layoutRow (rowB, b);

    help.setBounds (getLocalBounds().removeFromBottom (S (22)));
}
