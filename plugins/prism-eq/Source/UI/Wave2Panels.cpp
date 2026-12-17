#include "Wave2Panels.h"

using namespace prism;
using namespace ui;

static void lbl (juce::Label& l, float size = 12.f, juce::Colour c = col::dim)
{
    l.setFont (juce::Font (juce::FontOptions (size))); l.setColour (juce::Label::textColourId, c);
}
static void panelBg (juce::Graphics& g, juce::Component& c)
{
    g.setColour (col::panel); g.fillRoundedRectangle (c.getLocalBounds().toFloat(), 8.f);
}

// ================================================================ air + character
ColourPanel::ColourPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &airOn, &airFreq, &airGain, &airColour, &chAmount, &style, &styleLbl }) addAndMakeVisible (c);
    auto& a = proc.apvts;
    airOn.attach (a, "air_on"); airFreq.attach (a, "air_freq"); airGain.attach (a, "air_gain"); airColour.attach (a, "air_colour");
    chAmount.attach (a, "ch_amount"); style.attach (a, "ch_style");
    lbl (styleLbl);
    startTimerHz (10);
}
void ColourPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto left = r.removeFromLeft (r.getWidth() / 2 - 6);
    auto air = left.removeFromTop (26); airOn.setBounds (air.removeFromLeft (110));
    const int kw = juce::jmin (96, left.getWidth() / 3);
    auto k = left.removeFromTop (84);
    airFreq.setBounds (k.removeFromLeft (kw)); airGain.setBounds (k.removeFromLeft (kw)); airColour.setBounds (k.removeFromLeft (kw));
    r.removeFromLeft (12);
    auto top = r.removeFromTop (26);
    styleLbl.setBounds (top.removeFromLeft (100)); style.setBounds (top.removeFromLeft (170)); top.removeFromLeft (10);
    chAmount.setBounds (r.removeFromLeft (kw).withHeight (84));
    curveArea = r.withTrimmedLeft (6).withTrimmedBottom (4);
}
void ColourPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this);
    auto a = curveArea.toFloat();
    if (a.isEmpty()) return;
    g.setColour (col::bg); g.fillRoundedRectangle (a, 5.f);
    const double fs = juce::jmax (44100.0, proc.sampleRate());
    const int style_ = (int) proc.pc.w2[ChStyle]->load();
    const double amt = proc.pc.w2[ChAmount]->load() * 0.01;
    const bool airOn_ = proc.pc.w2[AirOn]->load() > 0.5f;
    const double aF = proc.pc.w2[AirFreq]->load(), aG = proc.pc.w2[AirGain]->load();
    const double range = 12.0;
    g.setColour (col::line);
    g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    juce::Path path;
    for (int i = 0; i <= 200; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 200.0);
        double db = style_ > 0 ? characterResponseDb (style_, amt, f, fs) : 0.0;
        if (airOn_) db += airResponseDb (fs, aF, aG, f);
        const float x = a.getX() + a.getWidth() * (float) i / 200.f;
        const float y = a.getCentreY() - (float) juce::jlimit (-range, range, db) / (float) range * (a.getHeight() * 0.5f - 4.f);
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    g.setColour (col::accent); g.strokePath (path, juce::PathStrokeType (2.f));
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (10.f)));
    g.drawText ("Air + character response (+/-12 dB)", curveArea.reduced (6, 2), juce::Justification::topLeft);
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = a.getX() + a.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
        g.drawText (freqShort (f), (int) x - 16, (int) a.getBottom() - 12, 32, 11, juce::Justification::centred);
    }
}

// ================================================================ split transient / tonal EQ
SplitPanel::SplitPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &on, &sens, &midF }) addAndMakeVisible (c);
    for (int i = 0; i < 3; ++i) { addAndMakeVisible (t[i]); addAndMakeVisible (n[i]); }
    auto& a = proc.apvts;
    on.attach (a, "ts_on"); sens.attach (a, "ts_sens"); midF.attach (a, "ts_midf");
    const char* tid[] = { "ts_t_lo", "ts_t_mid", "ts_t_hi" }; const char* nid[] = { "ts_n_lo", "ts_n_mid", "ts_n_hi" };
    for (int i = 0; i < 3; ++i) { t[i].attach (a, tid[i]); n[i].attach (a, nid[i]); }
    startTimerHz (5);
}
void SplitPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto left = r.removeFromLeft (150);
    on.setBounds (left.removeFromTop (26)); left.removeFromTop (4);
    auto k = left.removeFromTop (84); sens.setBounds (k.removeFromLeft (72)); midF.setBounds (k.removeFromLeft (72));
    r.removeFromLeft (8);
    const int kw = juce::jmin (92, r.getWidth() / 6 - 6);
    r.removeFromTop (18);
    tArea = r.removeFromLeft (kw * 3 + 12).withHeight (100);
    r.removeFromLeft (24);
    nArea = r.removeFromLeft (kw * 3 + 12).withHeight (100);
    auto ta = tArea.withTrimmedTop (14), na = nArea.withTrimmedTop (14);
    for (int i = 0; i < 3; ++i) { t[i].setBounds (ta.removeFromLeft (kw)); n[i].setBounds (na.removeFromLeft (kw)); }
}
void SplitPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 12.5f, juce::Font::bold)));
    g.setColour (col::accent2); g.drawText ("TRANSIENT EQ (attacks and onsets)", tArea.withHeight (16), juce::Justification::left);
    g.setColour (col::blue); g.drawText ("TONAL EQ (sustain and body)", nArea.withHeight (16), juce::Justification::left);
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    g.drawFittedText ("The signal is split into transient and tonal parts that sum back to the original, so with every gain at 0 dB nothing changes. "
                      "Shelves sit at 200 Hz and 6 kHz; the mid bell follows Mid Freq. No latency.",
                      juce::Rectangle<int> (150, getHeight() - 52, getWidth() - 160, 44).withX (160), juce::Justification::topLeft, 3);
}

// ================================================================ pitch-tracking bands
PitchPanel::PitchPanel (PrismEqProcessor& p) : proc (p)
{
    addAndMakeVisible (on); for (auto* k : { &speed, &lo, &hi }) addAndMakeVisible (k);
    for (int i = 0; i < kPitchBands; ++i) { addAndMakeVisible (mult[i]); addAndMakeVisible (gain[i]); addAndMakeVisible (q[i]); }
    auto& a = proc.apvts;
    on.attach (a, "pt_on"); speed.attach (a, "pt_speed"); lo.attach (a, "pt_min"); hi.attach (a, "pt_max");
    for (int i = 0; i < kPitchBands; ++i)
    {
        const juce::String s = "pt" + juce::String (i + 1) + "_";
        mult[i].attach (a, s + "mult"); gain[i].attach (a, s + "gain"); q[i].attach (a, s + "q");
    }
    startTimerHz (15);
}
void PitchPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto left = r.removeFromLeft (230);
    on.setBounds (left.removeFromTop (26)); left.removeFromTop (2);
    readout = left.removeFromTop (22);
    auto k = left.removeFromTop (84);
    for (auto* x : { &speed, &lo, &hi }) x->setBounds (k.removeFromLeft (74));
    r.removeFromLeft (8);
    const int bw = r.getWidth() / kPitchBands;
    for (int i = 0; i < kPitchBands; ++i)
    {
        auto c = r.removeFromLeft (bw).reduced (4, 0);
        bandArea[i] = c;
        auto row = c.withTrimmedTop (18).withHeight (92);
        const int kw = row.getWidth() / 3;
        mult[i].setBounds (row.removeFromLeft (kw)); gain[i].setBounds (row.removeFromLeft (kw)); q[i].setBounds (row);
    }
}
void PitchPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this);
    const float hz = proc.engine.getPitchHz(), act = proc.engine.getPitchActivity();
    g.setFont (juce::Font (juce::FontOptions (13.f)));
    g.setColour (hz > 0.f && act > 0.1f ? col::accent : col::dim);
    g.drawText (hz > 0.f && act > 0.1f ? "Tracking " + freqText (hz) + "  " + noteName (hz) : (proc.pc.w2[PtOn]->load() > 0.5f ? "Listening... (no stable pitch)" : "Off"),
                readout, juce::Justification::left);
    for (int i = 0; i < kPitchBands; ++i)
    {
        g.setColour (bandColour (i * 3)); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 12.5f, juce::Font::bold)));
        const double m = proc.pc.w2[Pt1Mult + 3 * i]->load();
        g.drawText ("BAND " + juce::String (i + 1) + (hz > 0.f && act > 0.1f ? "  " + freqText (hz * m) : juce::String()), bandArea[i].withHeight (16), juce::Justification::left);
    }
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    g.drawFittedText ("Each band is a bell that follows the detected fundamental times its Harmonic ratio (0.5x to 8x). It fades out when the pitch is lost. Use mono or solo sources.",
                      juce::Rectangle<int> (240, getHeight() - 40, getWidth() - 250, 34), juce::Justification::topLeft, 2);
}

// ================================================================ masking map
MaskPanel::MaskPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &scope, &depth, &bands, &apply, &scopeLbl, &status }) addAndMakeVisible (c);
    scope.attach (proc.apvts, "mk_scope"); depth.attach (proc.apvts, "mk_depth"); bands.attach (proc.apvts, "mk_bands");
    lbl (scopeLbl); lbl (status, 11.5f);
    apply.onClick = [this]
    {
        const int n = proc.applyMaskCuts();
        status.setText (n > 0 ? "Wrote " + juce::String (n) + " cuts into free slots (undo with Ctrl+Z)." : "Nothing masked enough to cut, or no free band slots.", juce::dontSendNotification);
    };
    startTimerHz (10);
}
void MaskPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto left = r.removeFromLeft (190);
    scopeLbl.setBounds (left.removeFromTop (16)); scope.setBounds (left.removeFromTop (22)); left.removeFromTop (6);
    auto k = left.removeFromTop (84); depth.setBounds (k.removeFromLeft (90)); bands.setBounds (k.removeFromLeft (90));
    apply.setBounds (left.removeFromTop (24));
    r.removeFromLeft (10);
    status.setBounds (r.removeFromBottom (16));
    mapArea = r.withTrimmedBottom (2);
}
void MaskPanel::paint (juce::Graphics& g)
{
    panelBg (g, *this);
    auto a = mapArea.toFloat();
    if (a.isEmpty()) return;
    float mask[kLearnBands], own[kLearnBands];
    proc.getMaskingMap (mask);
    for (int b = 0; b < kLearnBands; ++b) own[b] = proc.instance->level[b].load();
    g.setColour (col::bg); g.fillRoundedRectangle (a, 5.f);
    const float w = a.getWidth() / kLearnBands;
    for (int b = 0; b < kLearnBands; ++b)
    {
        const float lv = juce::jlimit (0.f, 1.f, (own[b] + 100.f) / 80.f);        // own level (grey) with the mask heat (red) on top
        auto bar = juce::Rectangle<float> (a.getX() + b * w + 0.5f, a.getY() + 14.f, w - 1.f, a.getHeight() - 28.f);
        g.setColour (col::panel2); g.fillRect (bar);
        g.setColour (col::dim.withAlpha (0.55f)); g.fillRect (bar.withTrimmedTop (bar.getHeight() * (1.f - lv)));
        g.setColour (juce::Colour::fromHSV (0.02f + 0.1f * (1.f - mask[b]), 0.8f, 1.f, 0.15f + 0.8f * mask[b]));
        g.fillRect (bar.withHeight (bar.getHeight() * (0.15f + 0.85f * mask[b])).withY (bar.getY()));
    }
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (10.f)));
    g.drawText ("Masking map: red = other instances cover this signal there; grey = this signal", mapArea.reduced (6, 1), juce::Justification::topLeft);
    for (double f : { 50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0, 5000.0, 10000.0 })
    {
        const float x = a.getX() + a.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0));
        g.drawText (freqShort (f), (int) x - 16, (int) a.getBottom() - 13, 32, 11, juce::Justification::centred);
    }
    const int src = proc.maskingSources();
    if (src == 0)
    {
        g.setColour (col::warn);
        g.drawText ("No other Prism EQ with signal found. Put Prism EQ on other tracks (same group when 'Same group' is chosen).", mapArea.reduced (6, 1), juce::Justification::centredBottom);
    }
    else status.setText (juce::String (src) + (src == 1 ? " other instance" : " other instances") + " compared. Priority sets who yields (Instances tab).", juce::dontSendNotification);
}
