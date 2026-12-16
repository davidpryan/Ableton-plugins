#include "UI/PluginEditor.h"

namespace mma::ui
{
namespace
{
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
constexpr float kCurveDb = 15.0f;            // curve axis: +-15 dB
constexpr float kSpecTop = 0.0f, kSpecBottom = -96.0f;
const juce::Colour kInCol { 0xff5d6470 }, kOutCol { 0xff4fb3ff }, kEqCol { 0xffffcf4a }, kAeqCol { 0xff3fd5c2 }, kResCol { 0xffff5a7a };

juce::String freqText(float f)
{
    return f >= 1000.0f ? juce::String(f / 1000.0f, f >= 10000.0f ? 0 : 1) + "k" : juce::String((int) std::round(f));
}
juce::String dbText(float v, int dec = 1)
{
    if (v <= -119.0f) return "-inf";
    const float q = std::pow(10.0f, (float) dec);
    if (std::abs(v) < 0.5f / q) return juce::String(0.0, dec); // never show "-0.0"
    return juce::String(v, dec);
}
} // namespace

// ---------------------------------------------------------------- small widgets
Knob::Knob(MmaProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 74, 16);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible(slider);
    name.setText(label, juce::dontSendNotification);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    name.setColour(juce::Label::textColourId, colours::dim);
    name.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(name);
    att = std::make_unique<SliderAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, slider);
    slider.setDoubleClickReturnValue(true, paramDefs()[(size_t) paramIndex].def);
    slider.setTooltip(paramDefs()[(size_t) paramIndex].name);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(14));
    slider.setBounds(r);
}

Choice::Choice(MmaProcessor& p, int paramIndex, const juce::String& label)
{
    int id = 1;
    for (const auto& c : paramDefs()[(size_t) paramIndex].choices) box.addItem(c, id++);
    addAndMakeVisible(box);
    name.setText(label, juce::dontSendNotification);
    name.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    name.setColour(juce::Label::textColourId, colours::dim);
    addAndMakeVisible(name);
    att = std::make_unique<ComboAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(14));
    box.setBounds(r.removeFromTop(24));
}

Toggle::Toggle(MmaProcessor& p, int paramIndex, const juce::String& text, juce::Colour on)
{
    setButtonText(text);
    setClickingTogglesState(true);
    setColour(juce::TextButton::buttonOnColourId, on);
    att = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, *this);
    setTooltip(paramDefs()[(size_t) paramIndex].name);
}

// ---------------------------------------------------------------- spectrum
float SpectrumView::freqToX(float f) const { return (float) getWidth() * std::log(f / kMinHz) / std::log(kMaxHz / kMinHz); }
float SpectrumView::xToFreq(float x) const { return kMinHz * std::pow(kMaxHz / kMinHz, juce::jlimit(0.0f, 1.0f, x / (float) getWidth())); }
float SpectrumView::gainToY(float db) const { return (float) getHeight() * (0.5f - db / (2.0f * kCurveDb) * 0.9f); }
float SpectrumView::yToGain(float y) const { return (0.5f - y / (float) getHeight()) / 0.9f * 2.0f * kCurveDb; }
float SpectrumView::specToY(float db) const { return (float) getHeight() * (kSpecTop - db) / (kSpecTop - kSpecBottom); }

int SpectrumView::hitNode(juce::Point<float> p) const
{
    for (int b = 0; b < kEqBands; ++b)
    {
        const float x = freqToX(proc.value(eqParam(b, EQ_FREQ))), y = gainToY(proc.value(eqParam(b, EQ_GAIN)));
        if (p.getDistanceFrom({ x, y }) < 10.0f) return b;
    }
    return -1;
}

void SpectrumView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    const float w = r.getWidth(), h = r.getHeight();

    // grid
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    for (float f : { 30.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        const float x = freqToX(f);
        g.setColour(colours::outline.withAlpha(0.6f));
        g.drawVerticalLine((int) x, 0, h);
        g.setColour(colours::dim.withAlpha(0.7f));
        g.drawText(freqText(f), (int) x + 3, (int) h - 15, 40, 12, juce::Justification::left);
    }
    for (float db : { -12.f, -6.f, 0.f, 6.f, 12.f })
    {
        const float y = gainToY(db);
        g.setColour(db == 0 ? colours::outline.brighter(0.3f) : colours::outline.withAlpha(0.5f));
        g.drawHorizontalLine((int) y, 0, w);
        g.setColour(colours::dim.withAlpha(0.6f));
        g.drawText((db > 0 ? "+" : "") + juce::String((int) db), (int) w - 30, (int) y - 12, 26, 12, juce::Justification::right);
    }

    // spectra (tilted +3 dB/oct around 1 kHz so a balanced mix looks flat)
    auto specPath = [&](const std::vector<float>& db, bool close)
    {
        juce::Path p;
        if (db.empty() || binHz <= 0) return p;
        bool started = false;
        for (float x = 0; x <= w; x += 2.0f)
        {
            const float f = xToFreq(x);
            const float bin = f / binHz;
            const int b0 = juce::jlimit(1, (int) db.size() - 2, (int) bin);
            const int b1 = juce::jlimit(b0, (int) db.size() - 1, (int) (xToFreq(x + 2.0f) / binHz));
            float v = -200;
            for (int b = b0; b <= b1; ++b) v = std::max(v, db[(size_t) b]);
            v += 3.0f * std::log2(f / 1000.0f);
            const float y = juce::jlimit(0.0f, h, specToY(v));
            if (!started) { p.startNewSubPath(x, close ? h : y); if (close) p.lineTo(x, y); started = true; }
            else p.lineTo(x, y);
        }
        if (close) { p.lineTo(w, h); p.closeSubPath(); }
        return p;
    };
    g.setColour(kInCol.withAlpha(0.35f));
    g.fillPath(specPath(inDb, true));
    g.setColour(kOutCol.withAlpha(0.85f));
    g.strokePath(specPath(outDb, false), juce::PathStrokeType(1.3f));

    // resonance suppression (downward fill from the 0 dB line)
    if (proc.value(P_RES_ON) > 0.5f)
    {
        juce::Path p;
        const float y0 = gainToY(0);
        p.startNewSubPath(0, y0);
        for (int d = 0; d < ResonanceSuppressor::kDisplayBins; ++d)
        {
            const float f = 20.0f * std::pow(1000.0f, ((float) d + 0.5f) / ResonanceSuppressor::kDisplayBins);
            p.lineTo(freqToX(f), gainToY(std::max(-kCurveDb, proc.getEngine().res.display[d].load())));
        }
        p.lineTo(w, y0);
        p.closeSubPath();
        g.setColour(kResCol.withAlpha(0.35f));
        g.fillPath(p);
        g.setColour(kResCol);
        g.strokePath(p, juce::PathStrokeType(1.0f));
    }

    // auto EQ
    if (proc.value(P_AEQ_ON) > 0.5f)
    {
        juce::Path p;
        for (int b = 0; b < AutoEq::kBands; ++b)
        {
            const float x = freqToX((float) AutoEq::bandHz(b)), y = gainToY(proc.getEngine().aeq.gainDb[b].load());
            if (b == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(kAeqCol);
        g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved));
    }

    // EQ curve and nodes
    std::vector<float> v = proc.currentValues();
    const auto ep = EngineParams::fromValues(v.data());
    const double fs = std::max(44100.0, proc.getSampleRateSafe());
    const bool eqOn = ep.eq.on;
    juce::Path curve;
    for (float x = 0; x <= w; x += 2.0f)
    {
        const float db = (float) ParamEq::responseDb(ep.eq, xToFreq(x), fs);
        const float y = juce::jlimit(0.0f, h, gainToY(db));
        if (x == 0) curve.startNewSubPath(x, y); else curve.lineTo(x, y);
    }
    g.setColour(kEqCol.withAlpha(eqOn ? 1.0f : 0.35f));
    g.strokePath(curve, juce::PathStrokeType(2.0f));
    for (int b = 0; b < kEqBands; ++b)
    {
        const float x = freqToX(ep.eq.freq[b]), y = gainToY(ep.eq.gain[b]);
        const bool sel = b == selectedBand, hov = b == hover || b == dragging;
        g.setColour(sel ? kEqCol : colours::panelHi);
        g.fillEllipse(x - 7, y - 7, 14, 14);
        g.setColour(hov || sel ? juce::Colours::white : kEqCol);
        g.drawEllipse(x - 7, y - 7, 14, 14, 1.5f);
        g.setColour(sel ? juce::Colours::black : colours::text);
        g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
        g.drawText(juce::String(b + 1), (int) x - 7, (int) y - 7, 14, 14, juce::Justification::centred);
    }

    // legend
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    int lx = 10;
    auto legend = [&](juce::Colour c, const juce::String& t)
    {
        g.setColour(c); g.fillRect(lx, 10, 10, 3);
        g.setColour(colours::dim); g.drawText(t, lx + 14, 4, 90, 14, juce::Justification::left);
        lx += 18 + (int) juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), t) + 10;
    };
    legend(kInCol, "Input"); legend(kOutCol, "Output"); legend(kEqCol, "EQ");
    if (proc.value(P_AEQ_ON) > 0.5f) legend(kAeqCol, "Auto EQ");
    if (proc.value(P_RES_ON) > 0.5f) legend(kResCol, "Resonance cut");
}

void SpectrumView::mouseMove(const juce::MouseEvent& e)
{
    const int hv = hitNode(e.position);
    if (hv != hover) { hover = hv; repaint(); }
    setMouseCursor(hv >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void SpectrumView::mouseDown(const juce::MouseEvent& e)
{
    dragging = hitNode(e.position);
    if (dragging >= 0)
    {
        selectedBand = dragging;
        if (onBandSelected) onBandSelected(dragging);
        proc.param(eqParam(dragging, EQ_FREQ))->beginChangeGesture();
        proc.param(eqParam(dragging, EQ_GAIN))->beginChangeGesture();
    }
}

void SpectrumView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    auto* pf = proc.param(eqParam(dragging, EQ_FREQ));
    auto* pg = proc.param(eqParam(dragging, EQ_GAIN));
    pf->setValueNotifyingHost(pf->convertTo0to1(juce::jlimit(20.0f, 20000.0f, xToFreq(e.position.x))));
    pg->setValueNotifyingHost(pg->convertTo0to1(juce::jlimit(-12.0f, 12.0f, yToGain(e.position.y))));
    repaint();
}

void SpectrumView::mouseUp(const juce::MouseEvent&)
{
    if (dragging >= 0)
    {
        proc.param(eqParam(dragging, EQ_FREQ))->endChangeGesture();
        proc.param(eqParam(dragging, EQ_GAIN))->endChangeGesture();
    }
    dragging = -1;
}

void SpectrumView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int b = hitNode(e.position);
    if (b >= 0) proc.setValue(eqParam(b, EQ_GAIN), 0.0f);
}

void SpectrumView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wd)
{
    const int b = hitNode(e.position);
    if (b < 0) return;
    const float q = proc.value(eqParam(b, EQ_Q));
    proc.setValue(eqParam(b, EQ_Q), juce::jlimit(0.3f, 6.0f, q * std::pow(1.15f, wd.deltaY * 4.0f)));
}

// ---------------------------------------------------------------- meters
MeterPanel::MeterPanel(MmaProcessor& p) : proc(p)
{
    resetButton.setTooltip("Restart the integrated loudness and true-peak measurement");
    resetButton.onClick = [this] { proc.getEngine().resetMetersRequested = true; };
    addAndMakeVisible(resetButton);
}

void MeterPanel::resized() { resetButton.setBounds(getWidth() - 62, 6, 54, 20); }

void MeterPanel::paint(juce::Graphics& g)
{
    auto& e = proc.getEngine();
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    auto area = getLocalBounds().reduced(10, 8);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("LOUDNESS", area.removeFromTop(18), juce::Justification::left);

    const float target = (int) std::lround(proc.value(P_MODE)) == MODE_Master
        ? ((int) std::lround(proc.value(P_GENRE)) == (int) genreNames().size() - 1 && proc.hasReference() ? proc.getReference().lufs : proc.value(P_TARGET))
        : -100.0f;
    const float st = e.outShort.load(), integ = e.outIntegrated.load();
    auto big = area.removeFromTop(40);
    g.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    g.setColour(colours::text);
    g.drawText(dbText(st), big.removeFromLeft(120), juce::Justification::left);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.setColour(colours::dim);
    g.drawText("LUFS short-term", big, juce::Justification::centredLeft);

    auto row = [&](const juce::String& label, const juce::String& value, juce::Colour c)
    {
        auto rr = area.removeFromTop(18);
        g.setColour(colours::dim); g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(label, rr.removeFromLeft(110), juce::Justification::left);
        g.setColour(c); g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(value, rr, juce::Justification::left);
    };
    row("Momentary", dbText(e.outMomentary.load()) + " LUFS", colours::text);
    juce::String it = dbText(integ) + " LUFS";
    juce::Colour ic = colours::text;
    if (target > -50 && integ > -70)
    {
        const float d = integ - target;
        it << "  (" << (d >= 0 ? "+" : "") << juce::String(d, 1) << " vs target)";
        ic = std::abs(d) < 1.0f ? juce::Colour(0xff6fdc8c) : std::abs(d) < 3.0f ? juce::Colour(0xffffcf4a) : juce::Colour(0xffff7a5a);
    }
    row("Integrated", it, ic);
    const float tp = e.outTruePeak.load();
    row("True peak", dbText(tp) + " dBTP", tp > proc.value(P_LIM_CEILING) + 0.05f ? juce::Colour(0xffff7a5a) : colours::text);
    const float lra = e.outRange.load();
    row("Loudness range", lra < 0.0f ? juce::String("--") : juce::String(lra, 1) + " LU", colours::text);
    row("Input (short-term)", dbText(e.inShort.load()) + " LUFS", colours::dim);

    area.removeFromTop(4);
    auto bar = [&](const juce::String& label, float v01, juce::Colour c, const juce::String& txt, bool centred = false)
    {
        auto rr = area.removeFromTop(16);
        g.setColour(colours::dim); g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(label, rr.removeFromLeft(78), juce::Justification::left);
        auto txtR = rr.removeFromRight(52);
        auto b = rr.reduced(0, 4).toFloat();
        g.setColour(colours::panelHi); g.fillRoundedRectangle(b, 2.0f);
        g.setColour(c);
        if (centred)
        {
            const float cx = b.getCentreX(), x = b.getX() + b.getWidth() * juce::jlimit(0.0f, 1.0f, v01);
            g.fillRect(juce::Rectangle<float>(std::min(cx, x), b.getY(), std::abs(x - cx), b.getHeight()));
        }
        else g.fillRoundedRectangle(b.withWidth(b.getWidth() * juce::jlimit(0.0f, 1.0f, v01)), 2.0f);
        g.setColour(colours::text); g.drawText(txt, txtR, juce::Justification::right);
        area.removeFromTop(2);
    };
    const float corr = e.correlation.load();
    bar("Correlation", 0.5f + 0.5f * corr, corr < 0 ? juce::Colour(0xffff7a5a) : kAeqCol, juce::String(corr, 2), true);
    const float gr = e.limiterGr.load();
    bar("Limiter GR", -gr / 12.0f, kResCol, dbText(gr) + " dB");
    const char* names[4] = { "Low GR", "Low-mid GR", "High-mid GR", "High GR" };
    for (int b = 0; b < kMbBands; ++b)
    {
        const float v = e.mb.grDb[b].load();
        bar(names[b], -v / 12.0f, colours::band(b), dbText(v) + " dB");
    }
}

// ---------------------------------------------------------------- module panel
ModulePanel::ModulePanel(MmaProcessor& p, int onParam, const juce::String& t, const juce::String& b) : proc(p), title(t), blurb(b)
{
    if (onParam >= 0)
    {
        power = std::make_unique<Toggle>(p, onParam, "ON", colours::accent);
        addAndMakeVisible(*power);
    }
}

Knob& ModulePanel::addKnob(int param, const juce::String& label, juce::Colour c)
{
    knobs.push_back(std::make_unique<Knob>(proc, param, label, c));
    addAndMakeVisible(*knobs.back());
    return *knobs.back();
}
Choice& ModulePanel::addChoice(int param, const juce::String& label)
{
    choices.push_back(std::make_unique<Choice>(proc, param, label));
    addAndMakeVisible(*choices.back());
    return *choices.back();
}
Toggle& ModulePanel::addToggle(int param, const juce::String& text)
{
    toggles.push_back(std::make_unique<Toggle>(proc, param, text, colours::accent));
    addAndMakeVisible(*toggles.back());
    return *toggles.back();
}

void ModulePanel::paint(juce::Graphics& g)
{
    g.setColour(colours::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    auto head = getLocalBounds().reduced(10, 6).removeFromTop(24);
    if (power) head.removeFromLeft(48);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
    const int tw = (int) juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), title) + 12;
    g.drawText(title, head.removeFromLeft(tw), juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(blurb, head, juce::Justification::centredLeft);
    if (paintExtra) paintExtra(g);
}

void ModulePanel::resized()
{
    auto r = getLocalBounds().reduced(10, 6);
    auto head = r.removeFromTop(24);
    if (power) power->setBounds(head.removeFromLeft(40).reduced(0, 1));
    // toggles and choices sit at the right end of the header row and the row below
    auto top = head;
    for (auto it = toggles.rbegin(); it != toggles.rend(); ++it) { (*it)->setBounds(top.removeFromRight(76).reduced(2, 1)); top.removeFromRight(4); }
    r.removeFromTop(6);
    const int kw = std::min(96, r.getWidth() / std::max(1, knobsPerRow));
    const int kh = 86;
    int i = 0;
    juce::Rectangle<int> rowR;
    for (auto& k : knobs)
    {
        if (i % knobsPerRow == 0) rowR = r.removeFromTop(kh);
        k->setBounds(rowR.removeFromLeft(kw).reduced(2));
        ++i;
    }
    if (!choices.empty())
    {
        r.removeFromTop(6);
        auto cr = r.removeFromTop(40);
        for (auto& c : choices) { c->setBounds(cr.removeFromLeft(150)); cr.removeFromLeft(12); }
    }
    if (layoutExtra) layoutExtra(r);
}

// ---------------------------------------------------------------- assistant
AssistantPanel::AssistantPanel(MmaProcessor& p) : proc(p)
{
    mode = std::make_unique<Choice>(p, P_MODE, "MODE");
    genre = std::make_unique<Choice>(p, P_GENRE, "TARGET");
    target = std::make_unique<Knob>(p, P_TARGET, "LOUDNESS", colours::accent);
    amount = std::make_unique<Knob>(p, P_AMOUNT, "AMOUNT", colours::accent);
    for (juce::Component* c : { (juce::Component*) mode.get(), (juce::Component*) genre.get(), (juce::Component*) target.get(), (juce::Component*) amount.get() })
        addAndMakeVisible(c);
    learnButton.setClickingTogglesState(false);
    learnButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffff5a7a));
    learnButton.setTooltip("Listen to the music playing through the plug-in (play the fullest part), then press again to stop");
    applyButton.setTooltip("Set every module from what Learn heard, toward the target");
    undoButton.setTooltip("Put back the settings from before the last Apply");
    refButton.setTooltip("Load a reference track (WAV, AIFF, FLAC, MP3) and use it as the target");
    learnButton.onClick = [this]
    {
        if (proc.isLearning()) proc.stopLearning(); else proc.startLearning();
        tick();
    };
    applyButton.onClick = [this] { proc.applyAssistant(); };
    undoButton.onClick = [this] { proc.undoAssist(); };
    refButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser>("Load a reference track", juce::File::getSpecialLocation(juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (!f.existsAsFile()) return;
            juce::String err;
            if (!proc.loadReference(f, err)) proc.setAssistantText(err);
        });
    };
    for (auto* b : { &learnButton, &applyButton, &undoButton, &refButton }) addAndMakeVisible(*b);
    notes.setMultiLine(true, true);
    notes.setReadOnly(true);
    notes.setScrollbarsShown(true);
    notes.setCaretVisible(false);
    notes.setFont(juce::Font(juce::FontOptions(12.0f)));
    notes.setColour(juce::TextEditor::backgroundColourId, colours::bg);
    notes.setColour(juce::TextEditor::outlineColourId, colours::outline);
    notes.setColour(juce::TextEditor::textColourId, colours::text);
    addAndMakeVisible(notes);
    proc.addChangeListener(this);
    refresh();
}

AssistantPanel::~AssistantPanel() { proc.removeChangeListener(this); }

void AssistantPanel::refresh()
{
    auto t = proc.getAssistantText();
    if (t.isEmpty())
        t = "1. Play your song through the plug-in and press Learn.\n2. After 10 to 30 seconds of the fullest part, press Stop.\n3. Pick a target (genre or a reference track) and press Apply.\n\nEvery change comes with a note here explaining why. Undo puts things back.";
    notes.setText(t, false);
    tick();
    repaint();
}

void AssistantPanel::tick()
{
    if (proc.isLearning())
    {
        learnButton.setButtonText("Stop (" + juce::String((int) proc.learnSeconds()) + " s)");
        learnButton.setToggleState(true, juce::dontSendNotification);
    }
    else
    {
        learnButton.setButtonText("Learn");
        learnButton.setToggleState(false, juce::dontSendNotification);
    }
    applyButton.setEnabled(proc.hasLearned() && !proc.isLearning());
    undoButton.setEnabled(proc.canUndoAssist());
}

void AssistantPanel::paint(juce::Graphics& g)
{
    g.setColour(colours::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    auto r = getLocalBounds().reduced(10, 8);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    g.drawText("ASSISTANT", r.removeFromTop(18), juce::Justification::left);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.5f)));
    const auto refText = proc.hasReference() ? "Ref: " + proc.getReferenceName() + " (" + juce::String(proc.getReference().lufs, 1) + " LUFS)" : juce::String("No reference loaded");
    g.drawText(refText, refButton.getRight() + 6, refButton.getY(), getWidth() - refButton.getRight() - 14, refButton.getHeight(), juce::Justification::centredLeft);
}

void AssistantPanel::resized()
{
    auto r = getLocalBounds().reduced(10, 8);
    r.removeFromTop(22);
    auto row = r.removeFromTop(40);
    mode->setBounds(row.removeFromLeft(row.getWidth() / 2 - 4));
    row.removeFromLeft(8);
    genre->setBounds(row);
    r.removeFromTop(4);
    row = r.removeFromTop(86);
    target->setBounds(row.removeFromLeft(row.getWidth() / 2));
    amount->setBounds(row);
    r.removeFromTop(6);
    row = r.removeFromTop(28);
    const int bw = (row.getWidth() - 12) / 3;
    learnButton.setBounds(row.removeFromLeft(bw)); row.removeFromLeft(6);
    applyButton.setBounds(row.removeFromLeft(bw)); row.removeFromLeft(6);
    undoButton.setBounds(row);
    r.removeFromTop(6);
    refButton.setBounds(r.removeFromTop(24).removeFromLeft(96));
    r.removeFromTop(8);
    notes.setBounds(r);
}

// ---------------------------------------------------------------- editor
MmaEditor::MmaEditor(MmaProcessor& p)
    : AudioProcessorEditor(&p), proc(p), spectrum(p), assistant(p), meters(p)
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(presetBox);
    presetBox.setTextWhenNothingSelected("Init");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactoryPreset(id - 1);
        else if (id >= 1000 && id - 1000 < userFiles.size()) proc.loadUserPreset(userFiles[id - 1000]);
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton }) addAndMakeVisible(*b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };

    addAndMakeVisible(spectrum);
    addAndMakeVisible(assistant);
    addAndMakeVisible(meters);
    spectrum.onBandSelected = [this](int b) { selectEqBand(b); showTab(2); };

    const char* tabNames[kTabs] = { "RESONANCE", "AUTO EQ", "EQ", "DYNAMICS + WIDTH", "LIMITER" };
    for (int t = 0; t < kTabs; ++t)
    {
        tabs[t].setButtonText(tabNames[t]);
        tabs[t].setRadioGroupId(77);
        tabs[t].setClickingTogglesState(true);
        tabs[t].onClick = [this, t] { showTab(t); };
        addAndMakeVisible(tabs[t]);
    }
    buildPanels();
    proc.addChangeListener(this);
    refreshPresetBox();
    showTab(2);
    setSize(1200, 780);
    startTimerHz(30);
}

MmaEditor::~MmaEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void MmaEditor::buildPanels()
{
    using namespace mma;
    auto* res = new ModulePanel(proc, P_RES_ON, "RESONANCE SUPPRESSOR", "Finds ringing, harsh frequencies as they happen and pulls them down.");
    res->knobsPerRow = 8;
    res->addKnob(P_RES_DEPTH, "DEPTH", kResCol);
    res->addKnob(P_RES_SHARP, "SHARPNESS", kResCol);
    res->addKnob(P_RES_SELECT, "SELECTIVITY", kResCol);
    res->addKnob(P_RES_ATTACK, "ATTACK", kResCol);
    res->addKnob(P_RES_RELEASE, "RELEASE", kResCol);
    res->addKnob(P_RES_LO, "LOW", kResCol);
    res->addKnob(P_RES_HI, "HIGH", kResCol);
    res->addKnob(P_RES_MIX, "MIX", kResCol);
    res->addChoice(P_RES_MODE, "PROCESS");
    res->addToggle(P_RES_DELTA, "DELTA").setTooltip("Hear only what is being removed");
    panels[0].reset(res);

    auto* aeq = new ModulePanel(proc, P_AEQ_ON, "AUTO EQ", "Follows the music and keeps the tonal balance even, moment to moment.");
    aeq->knobsPerRow = 7;
    aeq->addKnob(P_AEQ_RECOVER, "RECOVER", kAeqCol);
    aeq->addKnob(P_AEQ_TAME, "TAME", kAeqCol);
    aeq->addKnob(P_AEQ_BIAS, "BIAS", kAeqCol);
    aeq->addKnob(P_AEQ_BRIGHTEN, "BRIGHTEN", kAeqCol);
    aeq->addKnob(P_AEQ_LO, "LOW LIMIT", kAeqCol);
    aeq->addKnob(P_AEQ_HI, "HIGH LIMIT", kAeqCol);
    aeq->addKnob(P_AEQ_SPEED, "SPEED", kAeqCol);
    aeq->paintExtra = [](juce::Graphics& g)
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawFittedText("Recover lifts frequencies that are missing, Tame pulls down ones that stick out. Bias tilts the balance darker or brighter.",
                         juce::Rectangle<int>(12, 140, 700, 40), juce::Justification::topLeft, 2);
    };
    panels[1].reset(aeq);

    auto* eq = new ModulePanel(proc, P_EQ_ON, "EQ", "Drag the numbered points in the display. Scroll on a point to change its width.");
    eq->knobsPerRow = 8;
    eq->addKnob(P_EQ_HP, "HIGH-PASS", kEqCol);
    eq->addKnob(P_EQ_LP, "LOW-PASS", kEqCol);
    const char* bandNames[kEqBands] = { "1 LOW", "2", "3", "4", "5", "6 HIGH" };
    for (int b = 0; b < kEqBands; ++b)
    {
        eqBandButtons[b].setButtonText(bandNames[b]);
        eqBandButtons[b].setRadioGroupId(88);
        eqBandButtons[b].setClickingTogglesState(true);
        eqBandButtons[b].setColour(juce::TextButton::buttonOnColourId, kEqCol);
        eqBandButtons[b].onClick = [this, b] { selectEqBand(b); };
        eq->addAndMakeVisible(eqBandButtons[b]);
    }
    eq->layoutExtra = [this](juce::Rectangle<int> r)
    {
        r.removeFromTop(10);
        auto row = r.removeFromTop(28);
        for (int b = 0; b < kEqBands; ++b) { eqBandButtons[b].setBounds(row.removeFromLeft(70).reduced(2, 0)); }
        r.removeFromTop(8);
        auto kr = r.removeFromTop(86);
        if (eqFreq) eqFreq->setBounds(kr.removeFromLeft(96).reduced(2));
        if (eqGain) eqGain->setBounds(kr.removeFromLeft(96).reduced(2));
        if (eqQ) eqQ->setBounds(kr.removeFromLeft(96).reduced(2));
    };
    panels[2].reset(eq);

    auto* mb = new ModulePanel(proc, P_MB_ON, "DYNAMICS + WIDTH", "Four-band compression, and stereo width per band.");
    mb->addToggle(P_IMG_ON, "IMAGER").setTooltip("Per-band stereo width");
    mb->addKnob(P_MB_X1, "XOVER 1");
    mb->addKnob(P_MB_X2, "XOVER 2");
    mb->addKnob(P_MB_X3, "XOVER 3");
    mb->addKnob(P_MB_ATTACK, "ATTACK");
    mb->addKnob(P_MB_RELEASE, "RELEASE");
    mb->addKnob(P_MB_MIX, "MIX");
    const char* bn[kMbBands] = { "LOW", "LO-MID", "HI-MID", "HIGH" };
    mb->knobsPerRow = 6;
    panels[3].reset(mb);
    auto grid = std::make_shared<std::vector<std::unique_ptr<Knob>>>();
    for (int b = 0; b < kMbBands; ++b)
    {
        const juce::String n = bn[b];
        grid->push_back(std::make_unique<Knob>(proc, mbParam(b, MB_THRESH), n + " THR", colours::band(b)));
        grid->push_back(std::make_unique<Knob>(proc, mbParam(b, MB_RATIO), n + " RATIO", colours::band(b)));
        grid->push_back(std::make_unique<Knob>(proc, mbParam(b, MB_GAIN), n + " GAIN", colours::band(b)));
        grid->push_back(std::make_unique<Knob>(proc, mbParam(b, MB_WIDTH), n + " WIDTH", colours::band(b)));
    }
    for (auto& k : *grid) mb->addAndMakeVisible(*k);
    mb->layoutExtra = [grid](juce::Rectangle<int> r)
    {
        r.removeFromTop(4);
        const int kw = std::min(96, r.getWidth() / 8);
        for (int row = 0; row < 2; ++row)
        {
            auto rr = r.removeFromTop(86);
            for (int i = 0; i < 8; ++i) (*grid)[(size_t) (row * 8 + i)]->setBounds(rr.removeFromLeft(kw).reduced(2));
        }
    };

    auto* lim = new ModulePanel(proc, P_LIM_ON, "LIMITER", "True-peak limiter: Gain raises loudness, Ceiling caps the peaks.");
    lim->knobsPerRow = 6;
    lim->addKnob(P_LIM_GAIN, "GAIN", kResCol);
    lim->addKnob(P_LIM_CEILING, "CEILING", kResCol);
    lim->addKnob(P_LIM_RELEASE, "RELEASE", kResCol);
    lim->addKnob(P_INPUT, "INPUT");
    lim->addKnob(P_OUTPUT, "OUTPUT");
    lim->addChoice(P_LIM_STYLE, "STYLE");
    lim->addChoice(P_LIM_DITHER, "DITHER");
    panels[4].reset(lim);

    for (auto& pnl : panels) addChildComponent(*pnl);
    selectEqBand(eqBand);
}

void MmaEditor::selectEqBand(int b)
{
    eqBand = juce::jlimit(0, kEqBands - 1, b);
    spectrum.selectedBand = eqBand;
    eqBandButtons[eqBand].setToggleState(true, juce::dontSendNotification);
    auto* eq = panels[2].get();
    eqFreq = std::make_unique<Knob>(proc, eqParam(eqBand, EQ_FREQ), "FREQ", kEqCol);
    eqGain = std::make_unique<Knob>(proc, eqParam(eqBand, EQ_GAIN), "GAIN", kEqCol);
    eqQ = std::make_unique<Knob>(proc, eqParam(eqBand, EQ_Q), eqBand == 0 || eqBand == kEqBands - 1 ? "SLOPE (Q)" : "Q", kEqCol);
    for (auto* k : { eqFreq.get(), eqGain.get(), eqQ.get() }) eq->addAndMakeVisible(*k);
    eq->resized();
    spectrum.repaint();
}

void MmaEditor::showTab(int t)
{
    currentTab = juce::jlimit(0, kTabs - 1, t);
    for (int i = 0; i < kTabs; ++i)
    {
        panels[i]->setVisible(i == currentTab);
        tabs[i].setToggleState(i == currentTab, juce::dontSendNotification);
    }
}

void MmaEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& fp = factoryPresets();
    juce::String lastCat;
    for (size_t i = 0; i < fp.size(); ++i)
    {
        if (fp[i].category != lastCat.toStdString()) { presetBox.addSectionHeading(fp[i].category); lastCat = fp[i].category; }
        presetBox.addItem(fp[i].name, (int) i + 1);
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        presetBox.addSectionHeading("User");
        for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem(userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
    presetBox.setText(proc.getPresetName(), juce::dontSendNotification);
}

void MmaEditor::stepPreset(int delta)
{
    const int n = proc.getNumPrograms();
    proc.applyFactoryPreset(((proc.getCurrentProgram() + delta) % n + n) % n);
}

void MmaEditor::savePreset()
{
    auto dir = MmaProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".mmapreset"), "*.mmapreset");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension("mmapreset"));
                             refreshPresetBox();
                         });
}

void MmaEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", MmaProcessor::userPresetDirectory(), "*.mmapreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                             refreshPresetBox();
                         });
}

void MmaEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    auto head = getLocalBounds().removeFromTop(48).reduced(14, 0);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText("MIX AND MASTER ASSISTANT", head.removeFromLeft(320), juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("resonance, auto EQ, EQ, dynamics, width, limiter", head.removeFromLeft(300), juce::Justification::centredLeft);
}

void MmaEditor::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop(48).reduced(12, 10);
    loadButton.setBounds(head.removeFromRight(56)); head.removeFromRight(6);
    saveButton.setBounds(head.removeFromRight(56)); head.removeFromRight(6);
    nextButton.setBounds(head.removeFromRight(28)); head.removeFromRight(4);
    presetBox.setBounds(head.removeFromRight(260)); head.removeFromRight(4);
    prevButton.setBounds(head.removeFromRight(28));

    r = r.reduced(12, 0);
    r.removeFromBottom(12);
    auto right = r.removeFromRight(290);
    r.removeFromRight(10);
    assistant.setBounds(right.removeFromTop(410));
    right.removeFromTop(8);
    meters.setBounds(right);

    spectrum.setBounds(r.removeFromTop(330));
    r.removeFromTop(8);
    auto tabRow = r.removeFromTop(28);
    const int tw = tabRow.getWidth() / kTabs;
    for (int t = 0; t < kTabs; ++t) tabs[t].setBounds(tabRow.removeFromLeft(tw).reduced(2, 0));
    r.removeFromTop(6);
    for (auto& p : panels) p->setBounds(r);
}

void MmaEditor::timerCallback()
{
    // analyser
    auto pull = [&](bool input, std::vector<float>& ring, int& pos, std::vector<float>& sm)
    {
        const int n = input ? proc.readInput(readBuf.data(), (int) readBuf.size()) : proc.readOutput(readBuf.data(), (int) readBuf.size());
        for (int i = 0; i < n; ++i) { ring[(size_t) pos] = readBuf[(size_t) i]; pos = (pos + 1) % kFftSize; }
        for (int i = 0; i < kFftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((pos + i) % kFftSize)];
        std::fill(fftData.begin() + kFftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable(fftData.data(), (size_t) kFftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());
        const float norm = 4.0f / (float) kFftSize;
        for (int b = 0; b < kFftSize / 2; ++b)
        {
            const float db = juce::Decibels::gainToDecibels(fftData[(size_t) b] * norm, -140.0f);
            sm[(size_t) b] = db > sm[(size_t) b] ? 0.5f * sm[(size_t) b] + 0.5f * db : 0.88f * sm[(size_t) b] + 0.12f * db;
        }
    };
    pull(true, ringIn, ringPosIn, smIn);
    pull(false, ringOut, ringPosOut, smOut);
    spectrum.setSpectra(smIn, smOut, (float) (proc.getSampleRateSafe() / kFftSize));
    meters.repaint();
    assistant.tick();
    const int onParams[kTabs] = { P_RES_ON, P_AEQ_ON, P_EQ_ON, P_MB_ON, P_LIM_ON };
    for (int t = 0; t < kTabs; ++t)
    {
        const bool on = proc.value(onParams[t]) > 0.5f || (t == 3 && proc.value(P_IMG_ON) > 0.5f);
        tabs[t].setColour(juce::TextButton::textColourOffId, on ? colours::accent : colours::dim);
    }
}
} // namespace mma::ui
