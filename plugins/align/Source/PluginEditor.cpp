#include "PluginEditor.h"

namespace
{
const juce::Colour bg { 0xff121418 }, panelC { 0xff1b1f26 }, line { 0xff333b48 }, text { 0xffe6e9ef }, dim { 0xff8a93a3 },
                   refC { 0xffffb347 }, mainC { 0xff3fd0c9 }, rawC { 0xff6b7486 }, red { 0xffff5d5d }, green { 0xff56d68a };
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::String ms (double v, int dec = 2) { return juce::String (v, dec) + " ms"; }

void readout (juce::Graphics& g, juce::Rectangle<int>& r, const juce::String& k, const juce::String& v, juce::Colour vc = text)
{
    auto row = r.removeFromTop (20);
    g.setFont (font (12.f)); g.setColour (dim);
    g.drawText (k, row.removeFromLeft (118), juce::Justification::left);
    g.setColour (vc); g.setFont (font (12.5f, true));
    g.drawText (v, row, juce::Justification::left);
}
}

AlignEditor::AlignEditor (AlignProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (960, 600);
    auto& a = proc.apvts;
    mode.addItemList ({ "Phase: multi-mic", "Timing: vocal doubles" }, 1);
    listen.addItemList ({ "Listen: Aligned", "Listen: Sum with ref", "Listen: Reference" }, 1);
    modeA = std::make_unique<CA> (a, "mode", mode);
    listenA = std::make_unique<CA> (a, "listen", listen);
    bypassA = std::make_unique<BA> (a, "bypass", bypass);
    polarityA = std::make_unique<BA> (a, "polarity", polarity);
    apOnA = std::make_unique<BA> (a, "apon", apOn);

    auto setup = [this] (juce::Slider& s, juce::Label& l, const char* name)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 78, 20);
        s.setColour (juce::Slider::trackColourId, mainC);
        s.setColour (juce::Slider::thumbColourId, text);
        s.setColour (juce::Slider::textBoxTextColourId, text);
        s.setColour (juce::Slider::textBoxOutlineColourId, line);
        l.setText (name, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, dim);
        l.setFont (font (12.f));
        addAndMakeVisible (s); addAndMakeVisible (l);
    };
    setup (shift, shiftL, "Shift");
    setup (apFreq, apFreqL, "Allpass freq");
    setup (apQ, apQL, "Allpass Q");
    setup (strength, strengthL, "Strength");
    setup (maxShift, maxShiftL, "Max shift");
    setup (response, responseL, "Response");
    setup (trim, trimL, "Tail trim");
    shiftA = std::make_unique<SA> (a, "shift", shift);
    apFreqA = std::make_unique<SA> (a, "apfreq", apFreq);
    apQA = std::make_unique<SA> (a, "apq", apQ);
    strengthA = std::make_unique<SA> (a, "strength", strength);
    maxShiftA = std::make_unique<SA> (a, "maxshift", maxShift);
    responseA = std::make_unique<SA> (a, "response", response);
    trimA = std::make_unique<SA> (a, "trim", trim);

    shift.setTooltip ("Negative moves this track earlier, positive later");
    analyse.setTooltip ("Listen to 1.5 s of this track and the sidechain reference, then set Shift, Polarity and Allpass");
    analyse.onClick = [this] { proc.requestAnalyse(); };
    for (auto* c : std::initializer_list<juce::Component*> { &mode, &listen, &analyse, &bypass, &polarity, &apOn })
        addAndMakeVisible (*c);
    for (auto* t : { &bypass, &polarity, &apOn })
        t->setColour (juce::ToggleButton::textColourId, text), t->setColour (juce::ToggleButton::tickColourId, mainC);
    showForMode (proc.modeIndex());
    resized();
    startTimerHz (30);
}

AlignEditor::~AlignEditor() { stopTimer(); }

void AlignEditor::timerCallback()
{
    if (proc.modeIndex() != shownMode) { showForMode (proc.modeIndex()); resized(); }
    repaint();
}

void AlignEditor::showForMode (int m)
{
    shownMode = m;
    const bool ph = m == 0;
    for (auto* c : std::initializer_list<juce::Component*> { &analyse, &shift, &shiftL, &polarity, &apOn, &apFreq, &apFreqL, &apQ, &apQL })
        c->setVisible (ph);
    for (auto* c : std::initializer_list<juce::Component*> { &strength, &strengthL, &maxShift, &maxShiftL, &response, &responseL, &trim, &trimL })
        c->setVisible (! ph);
}

void AlignEditor::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto top = r.removeFromTop (28);
    top.removeFromLeft (190);
    mode.setBounds (top.removeFromLeft (190)); top.removeFromLeft (8);
    analyse.setBounds (top.removeFromLeft (90)); top.removeFromLeft (8);
    bypass.setBounds (top.removeFromRight (80)); top.removeFromRight (8);
    listen.setBounds (top.removeFromRight (180));
    r.removeFromTop (8);

    auto left = r.removeFromLeft (600);
    r.removeFromLeft (10);
    auto right = r;
    const bool ph = shownMode == 0;
    if (ph)
    {
        left1 = left.removeFromTop (176); left.removeFromTop (6);
        left2 = left.removeFromTop (176); left.removeFromTop (6);
        left3 = left;
        right1 = right.removeFromTop (226); right.removeFromTop (6);
        right2 = right;
    }
    else
    {
        left1 = left.removeFromTop (260); left.removeFromTop (6);
        left2 = left; left3 = {};
        right1 = right.removeFromTop (226); right.removeFromTop (6);
        right2 = right;
    }

    auto c = right2.reduced (10, 24);
    auto row = [&c] (juce::Label& l, juce::Slider& s)
    {
        auto rr = c.removeFromTop (24); c.removeFromTop (4);
        l.setBounds (rr.removeFromLeft (84)); s.setBounds (rr);
    };
    if (ph)
    {
        row (shiftL, shift);
        auto tg = c.removeFromTop (24); c.removeFromTop (4);
        polarity.setBounds (tg.removeFromLeft (140)); apOn.setBounds (tg.removeFromLeft (100));
        row (apFreqL, apFreq);
        row (apQL, apQ);
        apPlot = c.reduced (0, 2);
    }
    else
    {
        row (strengthL, strength);
        row (maxShiftL, maxShift);
        row (responseL, response);
        row (trimL, trim);
        tipArea = c;
    }
}

void AlignEditor::panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title) const
{
    g.setColour (panelC); g.fillRoundedRectangle (r.toFloat(), 6.f);
    g.setColour (line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.f, 1.f);
    g.setColour (dim); g.setFont (font (11.f, true));
    g.drawText (title.toUpperCase(), r.getX() + 10, r.getY() + 5, r.getWidth() - 20, 16, juce::Justification::left);
}

void AlignEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (text); g.setFont (font (20.f, true));
    g.drawText ("Align", 14, 8, 80, 28, juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("phase + timing", 74, 12, 110, 20, juce::Justification::left);
    if (proc.ui.sidechainOn.load() == 0)
    {
        g.setColour (refC); g.setFont (font (11.f, true));
        g.drawText ("No sidechain: set the reference in the device's Sidechain / Audio From", 10, getHeight() - 18, 600, 14, juce::Justification::left);
    }
    if (shownMode == 0) paintPhase (g); else paintTiming (g);
}

// --------------------------------------------------------------------------------------------- Phase
void AlignEditor::paintPhase (juce::Graphics& g)
{
    panel (g, left1, "Cross-correlation (GCC-PHAT)");
    drawCorrelation (g, left1.reduced (10, 24).withTrimmedBottom (-6));
    panel (g, left2, "Waveforms at the loudest hit");
    drawWaves (g, left2.reduced (10, 24).withTrimmedBottom (-6));
    panel (g, left3.withTrimmedBottom (14), "Live correlation with the reference");
    drawLive (g, left3.withTrimmedBottom (14).reduced (12, 24));
    panel (g, right1, "Analysis");
    drawResult (g, right1.reduced (12, 26));
    panel (g, right2.withTrimmedBottom (14), "Controls");
    drawAllpass (g, apPlot.withTrimmedBottom (14));
}

void AlignEditor::drawCorrelation (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedBottom (14);
    const auto& s = proc.shown;
    const double maxMs = al::kPhaseLookSec * 1000.0;
    auto xOf = [&] (double lagMs) { return r.getX() + (float) ((lagMs + maxMs) / (2 * maxMs)) * r.getWidth(); };
    g.setColour (line);
    for (int t = -25; t <= 25; t += 5)
    {
        const float x = xOf (t);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (juce::String (t), (int) x - 15, (int) r.getBottom() + 1, 30, 12, juce::Justification::centred);
        g.setColour (line);
    }
    const float y0 = r.getCentreY();
    g.drawHorizontalLine ((int) y0, r.getX(), r.getRight());
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("this track earlier", r.toNearestInt().removeFromTop (12).removeFromLeft (120), juce::Justification::left);
    g.drawText ("this track later", r.toNearestInt().removeFromTop (12).removeFromRight (120), juce::Justification::right);
    if (! s.valid)
    {
        g.setColour (dim); g.setFont (font (13.f));
        g.drawText ("Press Analyze while both signals play", r.toNearestInt(), juce::Justification::centred);
        return;
    }
    juce::Path p;
    for (int i = 0; i < al::kCurve; ++i)
    {
        const float x = r.getX() + (i + 0.5f) / al::kCurve * r.getWidth();
        const float y = y0 - s.curve[i] * (r.getHeight() * 0.46f);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (mainC); g.strokePath (p, juce::PathStrokeType (1.4f));
    const double lagMs = s.lag * 1000.0 / proc.sampleRate();
    g.setColour (refC);
    g.drawVerticalLine ((int) xOf (lagMs), r.getY(), r.getBottom());
    // where the Shift control is now (shift is the opposite of the lag)
    const double nowMs = -proc.apvts.getRawParameterValue ("shift")->load();
    g.setColour (text.withAlpha (0.7f));
    const float xn = xOf (nowMs);
    for (float y = r.getY(); y < r.getBottom(); y += 6) g.drawLine (xn, y, xn, std::min (y + 3, r.getBottom()), 1.f);
    g.setFont (font (10.f, true)); g.setColour (refC);
    g.drawText ("found " + ms (lagMs), (int) xOf (lagMs) + 4, (int) r.getY() + 14, 110, 12, juce::Justification::left);
}

void AlignEditor::drawWaves (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedBottom (14);
    const auto& s = proc.shown;
    g.setColour (line); g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    if (! s.valid)
    {
        g.setColour (dim); g.setFont (font (13.f));
        g.drawText ("The reference and this track, before and after, appear here", r.toNearestInt(), juce::Justification::centred);
        return;
    }
    auto trace = [&] (const float* w, juce::Colour c, float thick)
    {
        juce::Path p;
        for (int i = 0; i < al::kWave; ++i)
        {
            const float x = r.getX() + (float) i / (al::kWave - 1) * r.getWidth(), y = r.getCentreY() - w[i] * r.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (thick));
    };
    trace (s.wRaw, rawC, 1.f);
    trace (s.wRef, refC, 1.6f);
    trace (s.wAligned, mainC, 1.6f);
    g.setFont (font (10.f));
    auto lg = ri.removeFromBottom (12);
    g.setColour (refC); g.drawText ("reference", lg.removeFromLeft (70), juce::Justification::left);
    g.setColour (rawC); g.drawText ("this track as recorded", lg.removeFromLeft (130), juce::Justification::left);
    g.setColour (mainC); g.drawText ("this track aligned", lg.removeFromLeft (120), juce::Justification::left);
    g.setColour (dim); g.drawText (juce::String (s.waveMs, 1) + " ms shown", lg, juce::Justification::right);
}

void AlignEditor::drawLive (juce::Graphics& g, juce::Rectangle<int> r)
{
    auto bar = [&] (juce::Rectangle<int> row, const juce::String& name, float v)
    {
        g.setColour (dim); g.setFont (font (12.f));
        g.drawText (name, row.removeFromLeft (110), juce::Justification::left);
        auto val = row.removeFromRight (60);
        auto b = row.toFloat().reduced (0, 4);
        g.setColour (line); g.fillRoundedRectangle (b, 3.f);
        const float cx = b.getCentreX(), x = cx + juce::jlimit (-1.f, 1.f, v) * b.getWidth() * 0.5f;
        g.setColour (v < 0 ? red : (v > 0.7f ? green : refC));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (std::min (cx, x), b.getY(), std::max (cx, x), b.getBottom()));
        g.setColour (text.withAlpha (0.5f)); g.drawVerticalLine ((int) cx, b.getY(), b.getBottom());
        g.setColour (text); g.setFont (font (12.5f, true));
        g.drawText (juce::String (v, 2), val, juce::Justification::right);
    };
    const float raw = proc.ui.corrRaw.load(), live = proc.ui.corrLive.load();
    bar (r.removeFromTop (26), "As recorded", raw);
    bar (r.removeFromTop (26), "With Align", live);
    r.removeFromTop (6);
    auto sumDb = [] (float c) { return 10.f * std::log10 (std::max (1e-4f, (1.f + c) * 0.5f)); };
    g.setColour (dim); g.setFont (font (12.f));
    g.drawText ("Summed with the reference (equal levels), compared with a perfect match:", r.removeFromTop (18), juce::Justification::left);
    g.setColour (text); g.setFont (font (12.5f, true));
    g.drawText ("as recorded " + juce::String (sumDb (raw), 1) + " dB,  with Align " + juce::String (sumDb (live), 1) + " dB",
                r.removeFromTop (18), juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("Near +1 the mics add up; near 0 or below they cancel (thin low end, hollow mids).", r.removeFromTop (18), juce::Justification::left);
}

void AlignEditor::drawResult (juce::Graphics& g, juce::Rectangle<int> r)
{
    const int st = proc.ui.analyseState.load();
    juce::String status;
    switch (st)
    {
        case 1: status = "Waiting for signal..."; break;
        case 2: status = "Listening... " + juce::String ((int) (proc.ui.captureProgress.load() * 100)) + "%"; break;
        case 3: status = "Analysing..."; break;
        case 5: status = proc.ui.sidechainOn.load() ? "Nothing to analyse: signals too quiet" : "Enable the sidechain first"; break;
        default: break;
    }
    const auto& s = proc.shown;
    if (! s.valid)
    {
        g.setColour (text); g.setFont (font (13.f, true));
        g.drawText (status.isEmpty() ? "Not analysed yet" : status, r.removeFromTop (20), juce::Justification::left);
        g.setColour (dim); g.setFont (font (12.f));
        g.drawFittedText ("Put Align on the mic to move (room, overhead, bottom snare, DI) and route the "
                          "reference mic (close mic, top snare, amp mic) to its sidechain. Play a loud passage "
                          "and press Analyze. Align sets Shift, Polarity and Allpass for you.",
                          r.removeFromTop (100), juce::Justification::topLeft, 7);
        return;
    }
    const double sr = proc.sampleRate();
    const double lagMs = s.lag * 1000.0 / sr;
    readout (g, r, "Arrives", s.lag >= 0 ? ms (std::abs (lagMs), 3) + " late" : ms (std::abs (lagMs), 3) + " early");
    readout (g, r, "In samples", juce::String (s.lag, 2) + " @ " + juce::String (sr / 1000.0, 1) + " kHz");
    readout (g, r, "Mic distance", juce::String (juce::roundToInt (std::abs (lagMs) * al::kSpeedOfSoundCmPerMs)) + " cm " + (s.lag >= 0 ? "further" : "closer"));
    readout (g, r, "Polarity", s.flip ? "inverted" : "normal", s.flip ? refC : text);
    readout (g, r, "Allpass", s.apUse ? juce::String (juce::roundToInt (s.apFreq)) + " Hz, Q " + juce::String (s.apQ, 1) : "not needed");
    readout (g, r, "Correlation", juce::String (s.corrRaw, 2) + "  ->  " + juce::String (s.corrFinal, 2), s.corrFinal > 0.7f ? green : refC);
    readout (g, r, "Confidence", juce::String ((int) std::lround (s.peak * 100)) + " %", s.peak > 0.4f ? text : refC);
    r.removeFromTop (4);
    g.setFont (font (11.5f, true));
    if (s.outOfRange) { g.setColour (red); g.drawText ("Offset is beyond +/-25 ms: clamped", r.removeFromTop (16), juce::Justification::left); }
    else if (status.isNotEmpty()) { g.setColour (dim); g.drawText (status, r.removeFromTop (16), juce::Justification::left); }
    else { g.setColour (dim); g.drawText ("Applied. Fine-tune with Shift or listen to the Sum.", r.removeFromTop (16), juce::Justification::left); }
}

void AlignEditor::drawAllpass (juce::Graphics& g, juce::Rectangle<int> ri)
{
    if (ri.getHeight() < 30) return;
    auto r = ri.toFloat();
    g.setColour (bg); g.fillRoundedRectangle (r, 4.f);
    r = r.reduced (4, 14);
    const bool on = proc.apvts.getRawParameterValue ("apon")->load() > 0.5f;
    const double sr = proc.sampleRate();
    const float fc = proc.apvts.getRawParameterValue ("apfreq")->load(), q = proc.apvts.getRawParameterValue ("apq")->load();
    auto xOf = [&] (double f) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); };
    g.setColour (line);
    for (double f : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("ALLPASS PHASE", ri.getX() + 6, ri.getY() + 2, 120, 12, juce::Justification::left);
    g.drawText ("100", (int) xOf (100) - 15, (int) r.getBottom() + 1, 30, 12, juce::Justification::centred);
    g.drawText ("1k", (int) xOf (1000) - 15, (int) r.getBottom() + 1, 30, 12, juce::Justification::centred);
    g.drawText ("10k", (int) xOf (10000) - 15, (int) r.getBottom() + 1, 30, 12, juce::Justification::centred);
    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 120.0);
        if (f > 0.49 * sr) break;
        const float ph = on ? al::allpassPhaseDeg (sr, fc, q, f) : 0.f;
        const float x = xOf (f), y = r.getCentreY() - ph / 180.f * r.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (on ? mainC : rawC); g.strokePath (p, juce::PathStrokeType (1.4f));
}

// --------------------------------------------------------------------------------------------- Timing
void AlignEditor::paintTiming (juce::Graphics& g)
{
    panel (g, left1, "Timing offset (last 6 s)");
    drawOffsets (g, left1.reduced (10, 24));
    panel (g, left2.withTrimmedBottom (14), "Envelopes");
    drawEnvelopes (g, left2.withTrimmedBottom (14).reduced (10, 24));
    panel (g, right1, "Status");
    drawStatus (g, right1.reduced (12, 26));
    panel (g, right2.withTrimmedBottom (14), "Controls");
    if (tipArea.getHeight() > 20)
    {
        g.setColour (dim); g.setFont (font (11.5f));
        g.drawFittedText ("Put Align on the double and route the lead vocal to its sidechain. Strength below 100% "
                          "keeps some looseness. Response sets how quickly the correction follows. Tail Trim ducks "
                          "the double wherever the lead is silent, so breaths and late word endings stop poking out. "
                          "Align adds 200 ms of latency here (Live compensates).",
                          tipArea.withTrimmedBottom (14).reduced (0, 4), juce::Justification::topLeft, 10);
    }
}

void AlignEditor::drawOffsets (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedLeft (34);
    const float range = proc.apvts.getRawParameterValue ("maxshift")->load();
    auto yOf = [&] (float v) { return r.getCentreY() - juce::jlimit (-1.f, 1.f, v / range) * r.getHeight() * 0.5f; };
    g.setColour (line);
    for (float v : { -range, -range / 2, 0.f, range / 2, range })
    {
        g.drawHorizontalLine ((int) yOf (v), r.getX(), r.getRight());
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (juce::String ((int) v), (int) ri.getX(), (int) yOf (v) - 6, 30, 12, juce::Justification::right);
        g.setColour (line);
    }
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("double late (ms)", r.toNearestInt().removeFromTop (12).removeFromRight (120), juce::Justification::right);
    g.drawText ("double early", r.toNearestInt().removeFromBottom (12).removeFromRight (120), juce::Justification::right);

    const int w = proc.ui.histWrite.load();
    juce::Path applied;
    for (int i = 0; i < UiData::kHist; ++i)
    {
        const int k = (w + i) % UiData::kHist;
        const float x = r.getX() + (float) i / (UiData::kHist - 1) * r.getWidth();
        const float ya = yOf (proc.ui.histApplied[(size_t) k].load());
        if (i == 0) applied.startNewSubPath (x, ya); else applied.lineTo (x, ya);
        if (proc.ui.histLead[(size_t) k].load() > -50.f)
        {
            g.setColour (refC.withAlpha (0.8f));
            g.fillEllipse (x - 1.5f, yOf (proc.ui.histRaw[(size_t) k].load()) - 1.5f, 3.f, 3.f);
        }
    }
    g.setColour (mainC); g.strokePath (applied, juce::PathStrokeType (1.8f));
    g.setFont (font (10.f));
    auto lg = r.toNearestInt().removeFromTop (12);
    g.setColour (refC); g.drawText ("detected", lg.removeFromLeft (60), juce::Justification::left);
    g.setColour (mainC); g.drawText ("correction applied", lg.removeFromLeft (120), juce::Justification::left);
}

void AlignEditor::drawEnvelopes (juce::Graphics& g, juce::Rectangle<int> ri)
{
    auto r = ri.toFloat().withTrimmedLeft (34).withTrimmedBottom (14);
    auto yOf = [&] (float db) { return r.getBottom() - juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f) * r.getHeight(); };
    g.setColour (line);
    for (float v : { 0.f, -20.f, -40.f, -60.f })
    {
        g.drawHorizontalLine ((int) yOf (v), r.getX(), r.getRight());
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (juce::String ((int) v), ri.getX(), (int) yOf (v) - 6, 30, 12, juce::Justification::right);
        g.setColour (line);
    }
    const int w = proc.ui.histWrite.load();
    auto trace = [&] (const std::array<std::atomic<float>, UiData::kHist>& h, juce::Colour c, float th)
    {
        juce::Path p;
        for (int i = 0; i < UiData::kHist; ++i)
        {
            const float x = r.getX() + (float) i / (UiData::kHist - 1) * r.getWidth(), y = yOf (h[(size_t) ((w + i) % UiData::kHist)].load());
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (th));
    };
    trace (proc.ui.histIn, rawC, 1.f);
    trace (proc.ui.histLead, refC, 1.5f);
    trace (proc.ui.histOut, mainC, 1.5f);
    g.setFont (font (10.f));
    auto lg = ri.removeFromBottom (12).withTrimmedLeft (34);
    g.setColour (refC); g.drawText ("lead", lg.removeFromLeft (40), juce::Justification::left);
    g.setColour (rawC); g.drawText ("double as sung", lg.removeFromLeft (100), juce::Justification::left);
    g.setColour (mainC); g.drawText ("double aligned", lg.removeFromLeft (100), juce::Justification::left);
}

void AlignEditor::drawStatus (juce::Graphics& g, juce::Rectangle<int> r)
{
    const float raw = proc.ui.rawMs.load(), app = proc.ui.appliedMs.load(), conf = proc.ui.confidence.load();
    double before = 0, after = 0; int cnt = 0;
    for (int i = 0; i < UiData::kHist; ++i)
        if (proc.ui.histLead[(size_t) i].load() > -50.f)
        {
            const float a = proc.ui.histRaw[(size_t) i].load(), b = proc.ui.histApplied[(size_t) i].load();
            before += std::abs (a); after += std::abs (a - b); ++cnt;
        }
    g.setColour (text); g.setFont (font (22.f, true));
    g.drawText (std::abs (raw) < 0.5f ? juce::String ("In time") : juce::String (std::abs (raw), 1) + " ms " + (raw > 0 ? "late" : "early"),
                r.removeFromTop (30), juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("where the double sits against the lead right now", r.removeFromTop (16), juce::Justification::left);
    r.removeFromTop (6);
    readout (g, r, "Correcting by", ms (app, 1));
    readout (g, r, "Match confidence", juce::String ((int) std::lround (conf * 100)) + " %", conf > 0.35f ? text : refC);
    readout (g, r, "Avg error, sung", cnt ? ms (before / cnt, 1) : juce::String ("-"));
    readout (g, r, "Avg error, aligned", cnt ? ms (after / cnt, 1) : juce::String ("-"), green);
    const float gd = proc.ui.gateDb.load();
    readout (g, r, "Tail Trim now", gd < -0.5f ? juce::String (gd, 1) + " dB" : juce::String ("open"));
}
