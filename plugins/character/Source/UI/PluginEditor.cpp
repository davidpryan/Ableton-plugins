#include "UI/PluginEditor.h"

namespace ch::ui
{
namespace
{
constexpr float kMinHz = 20.0f, kMaxHz = 20000.0f;
constexpr float kDbTop = 6.0f, kDbBottom = -84.0f;

juce::String freqText(float f)
{
    return f >= 1000.0f ? juce::String(f / 1000.0f, f >= 10000.0f ? 1 : 2) + "k" : juce::String((int) std::round(f));
}

void fillCombo(juce::ComboBox& box, const ParamDef& d)
{
    int id = 1;
    for (const auto& c : d.choices) box.addItem(c, id++);
}
} // namespace

// ---------------------------------------------------------------- Knob
Knob::Knob(CharacterProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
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
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(14));
    slider.setBounds(r);
}

// ---------------------------------------------------------------- BandDisplay
BandDisplay::BandDisplay(CharacterProcessor& p) : proc(p) {}

float BandDisplay::freqToX(float f) const
{
    return (float) getWidth() * std::log(f / kMinHz) / std::log(kMaxHz / kMinHz);
}
float BandDisplay::xToFreq(float x) const
{
    return kMinHz * std::pow(kMaxHz / kMinHz, juce::jlimit(0.0f, 1.0f, x / (float) getWidth()));
}
int BandDisplay::numBands() const { return (int) std::lround(proc.value(G_BANDS)) + 1; }

int BandDisplay::hitCrossover(float x) const
{
    for (int i = 0; i < numBands() - 1; ++i)
        if (std::abs(freqToX(proc.value(G_X1 + i)) - x) < 7.0f) return i;
    return -1;
}

void BandDisplay::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);

    const int nb = numBands();
    float edges[kMaxBands + 1];
    edges[0] = 0;
    for (int i = 1; i < nb; ++i) edges[i] = freqToX(proc.value(G_X1 + i - 1));
    edges[nb] = r.getWidth();

    // band regions
    for (int b = 0; b < nb; ++b)
    {
        auto region = juce::Rectangle<float>(edges[b], 0, edges[b + 1] - edges[b], r.getHeight());
        const bool muted = proc.value(bandParam(b, B_MUTE)) > 0.5f;
        g.setColour(colours::band(b).withAlpha(b == selectedBand ? 0.13f : 0.05f));
        g.fillRect(region);
        const float drive = proc.getEngine().bandDriveDb[b].load();
        const float h = juce::jlimit(0.0f, 1.0f, (drive + 6.0f) / 60.0f) * r.getHeight();
        g.setColour(colours::band(b).withAlpha(muted ? 0.05f : 0.10f));
        g.fillRect(region.withTop(r.getHeight() - h));
        g.setColour(colours::band(b).withAlpha(muted ? 0.4f : 1.0f));
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        const int style = (int) std::lround(proc.value(bandParam(b, B_STYLE)));
        g.drawFittedText(juce::String(b + 1) + "  " + styleNames()[(size_t) style] + (muted ? "  (muted)" : ""),
                         region.reduced(8, 6).toNearestInt(), juce::Justification::topLeft, 1);
    }

    // grid
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = freqToX(f);
        g.setColour(colours::outline.withAlpha(0.6f));
        g.drawVerticalLine((int) x, 18.0f, r.getHeight());
        g.setColour(colours::dim.withAlpha(0.7f));
        g.drawText(freqText(f), (int) x + 3, (int) r.getHeight() - 14, 40, 12, juce::Justification::left);
    }

    // spectrum
    if (!spectrum.empty() && binHz > 0)
    {
        juce::Path p;
        bool started = false;
        for (size_t i = 1; i < spectrum.size(); ++i)
        {
            const float f = (float) i * binHz;
            if (f < kMinHz) continue;
            if (f > kMaxHz) break;
            const float y = juce::jmap(juce::jlimit(kDbBottom, kDbTop, spectrum[i]), kDbBottom, kDbTop, r.getHeight(), 0.0f);
            const float x = freqToX(f);
            if (!started) { p.startNewSubPath(x, y); started = true; }
            else p.lineTo(x, y);
        }
        if (started)
        {
            juce::Path fill(p);
            fill.lineTo(r.getWidth(), r.getHeight());
            fill.lineTo(freqToX(std::max(kMinHz, binHz)), r.getHeight());
            fill.closeSubPath();
            g.setColour(colours::text.withAlpha(0.06f));
            g.fillPath(fill);
            g.setColour(colours::text.withAlpha(0.55f));
            g.strokePath(p, juce::PathStrokeType(1.2f));
        }
    }

    // crossover handles
    for (int i = 0; i < nb - 1; ++i)
    {
        const float x = edges[i + 1];
        const bool hot = i == dragging || i == hover;
        g.setColour(colours::text.withAlpha(hot ? 0.95f : 0.55f));
        g.drawLine(x, 0, x, r.getHeight(), hot ? 2.0f : 1.2f);
        auto tag = juce::Rectangle<float>(x - 24, r.getHeight() * 0.5f - 9, 48, 18);
        g.setColour(colours::panelHi);
        g.fillRoundedRectangle(tag, 4.0f);
        g.setColour(colours::text.withAlpha(hot ? 1.0f : 0.75f));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText(freqText(proc.value(G_X1 + i)), tag, juce::Justification::centred);
    }
    if (nb == 1)
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("Single band. Pick 2-4 bands above to split the spectrum.", r.reduced(10, 8), juce::Justification::topRight);
    }
}

void BandDisplay::mouseMove(const juce::MouseEvent& e)
{
    const int h = hitCrossover((float) e.x);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor(h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void BandDisplay::mouseDown(const juce::MouseEvent& e)
{
    dragging = hitCrossover((float) e.x);
    if (dragging >= 0)
    {
        if (auto* p = proc.param(G_X1 + dragging)) p->beginChangeGesture();
        return;
    }
    // select the band under the mouse
    const float f = xToFreq((float) e.x);
    int b = 0;
    for (int i = 0; i < numBands() - 1; ++i) if (f > proc.value(G_X1 + i)) b = i + 1;
    if (onBandSelected) onBandSelected(b);
}

void BandDisplay::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    float f = xToFreq((float) e.x);
    const int nb = numBands();
    if (dragging > 0) f = std::max(f, proc.value(G_X1 + dragging - 1) * 1.25f);
    if (dragging < nb - 2) f = std::min(f, proc.value(G_X1 + dragging + 1) / 1.25f);
    f = juce::jlimit(40.0f, 16000.0f, f);
    if (auto* p = proc.param(G_X1 + dragging)) p->setValueNotifyingHost(p->convertTo0to1(f));
    repaint();
}

void BandDisplay::mouseUp(const juce::MouseEvent&)
{
    if (dragging >= 0)
        if (auto* p = proc.param(G_X1 + dragging)) p->endChangeGesture();
    dragging = -1;
}

// ---------------------------------------------------------------- CurveView
void CurveView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    auto plot = r.reduced(12, 12).withTrimmedTop(14);
    const int style = (int) std::lround(proc.value(bandParam(band, B_STYLE)));
    const float drive = proc.getEngine().bandDriveDb[band].load();
    const auto col = colours::band(band);

    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("BAND " + juce::String(band + 1) + " CURVE", r.reduced(12, 6).removeFromTop(14), juce::Justification::left);
    g.drawText(juce::String(drive, 1) + " dB", r.reduced(12, 6).removeFromTop(14), juce::Justification::right);

    g.setColour(colours::outline);
    g.drawRect(plot, 1.0f);
    g.drawLine(plot.getCentreX(), plot.getY(), plot.getCentreX(), plot.getBottom(), 0.8f);
    g.drawLine(plot.getX(), plot.getCentreY(), plot.getRight(), plot.getCentreY(), 0.8f);
    g.setColour(colours::outline.brighter(0.3f));
    g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 0.8f); // unity

    juce::Path p;
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / (float) steps;
        const float y = juce::jlimit(-1.2f, 1.2f, transferPreview(style, drive, x));
        const float px = plot.getX() + (x + 1.0f) * 0.5f * plot.getWidth();
        const float py = plot.getCentreY() - y * 0.5f * plot.getHeight();
        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
    }
    g.saveState();
    g.reduceClipRegion(plot.toNearestInt());
    g.setColour(col.withAlpha(0.25f));
    g.strokePath(p, juce::PathStrokeType(5.0f));
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(2.0f));
    g.restoreState();
}

// ---------------------------------------------------------------- Meter
void Meter::push(float peak)
{
    level = std::max(peak, level * 0.86f);
    if (peak >= hold) { hold = peak; holdTicks = 45; }
    else if (--holdTicks < 0) hold *= 0.95f;
    repaint();
}

void Meter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto lab = r.removeFromBottom(14);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(label, lab, juce::Justification::centred);
    g.setColour(colours::panelHi);
    g.fillRoundedRectangle(r, 3.0f);
    auto toY = [&](float v)
    {
        const float db = juce::jlimit(-60.0f, 6.0f, gainToDb(v));
        return juce::jmap(db, -60.0f, 6.0f, r.getBottom(), r.getY());
    };
    const float y = toY(level);
    juce::ColourGradient grad(juce::Colour(0xff3fd5c2), 0, r.getBottom(), juce::Colour(0xffff4d4d), 0, r.getY(), false);
    grad.addColour(0.75, juce::Colour(0xffffcf4a));
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r.withTop(y), 3.0f);
    g.setColour(colours::text);
    g.fillRect(r.getX(), toY(hold) - 1.0f, r.getWidth(), 2.0f);
    g.setColour(colours::outline);
    g.drawHorizontalLine((int) toY(1.0f), r.getX(), r.getRight());
}

// ---------------------------------------------------------------- BandStrip
BandStrip::BandStrip(CharacterProcessor& p, int b) : band(b)
{
    const auto col = colours::band(b);
    fillCombo(style, paramDefs()[(size_t) bandParam(b, B_STYLE)]);
    fillCombo(stereo, paramDefs()[(size_t) bandParam(b, B_STEREO)]);
    addAndMakeVisible(style);
    addAndMakeVisible(stereo);
    styleAtt = std::make_unique<ComboAtt>(p.apvts, paramDefs()[(size_t) bandParam(b, B_STYLE)].id, style);
    stereoAtt = std::make_unique<ComboAtt>(p.apvts, paramDefs()[(size_t) bandParam(b, B_STEREO)].id, stereo);
    for (auto* btn : { &mute, &solo })
    {
        btn->setClickingTogglesState(true);
        addAndMakeVisible(*btn);
    }
    mute.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffff5a5a));
    solo.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffffcf4a));
    mute.setTooltip("Mute this band");
    solo.setTooltip("Solo this band");
    muteAtt = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) bandParam(b, B_MUTE)].id, mute);
    soloAtt = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) bandParam(b, B_SOLO)].id, solo);

    drive = std::make_unique<Knob>(p, bandParam(b, B_DRIVE), "DRIVE", col);
    tone = std::make_unique<Knob>(p, bandParam(b, B_TONE), "TONE", col);
    level = std::make_unique<Knob>(p, bandParam(b, B_LEVEL), "LEVEL", col);
    feedback = std::make_unique<Knob>(p, bandParam(b, B_FEEDBACK), "FEEDBACK", col);
    dynamics = std::make_unique<Knob>(p, bandParam(b, B_DYNAMICS), "DYNAMICS", col);
    lfo = std::make_unique<Knob>(p, bandParam(b, B_LFO), "LFO", col);
    mix = std::make_unique<Knob>(p, bandParam(b, B_MIX), "MIX", col);
    for (auto* k : { drive.get(), tone.get(), level.get(), feedback.get(), dynamics.get(), lfo.get(), mix.get() })
        addAndMakeVisible(*k);
    drive->slider.setTooltip("Saturation amount");
    feedback->slider.setTooltip("Feeds the saturated signal back through a resonator at the band's centre");
    dynamics->slider.setTooltip("Positive: loud parts drive harder. Negative: quiet parts drive harder");
    lfo->slider.setTooltip("How far the LFO moves this band's drive");
}

void BandStrip::setActive(bool a)
{
    if (active == a) return;
    active = a;
    setEnabled(a);
    setAlpha(a ? 1.0f : 0.35f);
    repaint();
}

void BandStrip::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto col = colours::band(band);
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    if (selected)
    {
        g.setColour(col.withAlpha(0.7f));
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.5f);
    }
    auto head = r.removeFromTop(26).reduced(10, 0);
    g.setColour(col);
    g.fillEllipse(head.getX(), head.getCentreY() - 4.0f, 8.0f, 8.0f);
    // activity glow
    g.setColour(col.withAlpha(juce::jlimit(0.0f, 0.9f, activity)));
    g.fillEllipse(head.getX() - 2.0f, head.getCentreY() - 6.0f, 12.0f, 12.0f);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    g.drawText("BAND " + juce::String(band + 1), head.withTrimmedLeft(14), juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(range, head.withTrimmedLeft(72).withTrimmedRight(58), juce::Justification::centredLeft);
}

void BandStrip::resized()
{
    auto r = getLocalBounds().reduced(8, 0);
    auto head = r.removeFromTop(26);
    solo.setBounds(head.removeFromRight(24).reduced(0, 4));
    head.removeFromRight(4);
    mute.setBounds(head.removeFromRight(24).reduced(0, 4));
    auto row = r.removeFromTop(26);
    stereo.setBounds(row.removeFromRight(78).reduced(0, 1));
    row.removeFromRight(6);
    style.setBounds(row.reduced(0, 1));
    r.removeFromTop(6);
    auto top = r.removeFromTop(128);
    const int big = juce::jmin(104, top.getWidth() * 2 / 5);
    drive->setBounds(top.removeFromLeft(big));
    tone->setBounds(top.removeFromLeft(top.getWidth() / 2).withTrimmedTop(18));
    level->setBounds(top.withTrimmedTop(18));
    r.removeFromTop(4);
    auto bottom = r.removeFromTop(104);
    const int w = bottom.getWidth() / 4;
    feedback->setBounds(bottom.removeFromLeft(w));
    dynamics->setBounds(bottom.removeFromLeft(w));
    lfo->setBounds(bottom.removeFromLeft(w));
    mix->setBounds(bottom);
}


// ---------------------------------------------------------------- ColourPanel
juce::Colour ColourPanel::typeColour(int type)
{
    static const juce::Colour c[kNumColourTypes] = { colours::dim, juce::Colour(0xffe8b04a), juce::Colour(0xffff6a3d),
                                                     juce::Colour(0xff5ec8ff), juce::Colour(0xff7fe07a), juce::Colour(0xffff4d6d) };
    return c[juce::jlimit(0, kNumColourTypes - 1, type)];
}

juce::ComboBox& ColourPanel::makeCombo(juce::ComboBox& box, juce::Label& label, std::unique_ptr<ComboAtt>& att, int param, const juce::String& text)
{
    fillCombo(box, paramDefs()[(size_t) param]);
    addChildComponent(box);
    att = std::make_unique<ComboAtt>(proc.apvts, paramDefs()[(size_t) param].id, box);
    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    label.setColour(juce::Label::textColourId, colours::dim);
    label.setJustificationType(juce::Justification::centred);
    label.attachToComponent(&box, false);
    return box;
}

std::unique_ptr<Knob> ColourPanel::makeKnob(int param, const juce::String& text, int type)
{
    auto k = std::make_unique<Knob>(proc, param, text, typeColour(type));
    addChildComponent(*k);
    return k;
}

ColourPanel::ColourPanel(CharacterProcessor& p) : proc(p)
{
    const auto& names = colourTypeNames();
    for (int t = 0; t < kNumColourTypes; ++t)
    {
        auto& b = typeButtons[(size_t) t];
        b.setButtonText(juce::String(names[(size_t) t]).toUpperCase());
        b.setClickingTogglesState(false);
        b.setColour(juce::TextButton::buttonOnColourId, typeColour(t).withAlpha(t == 0 ? 0.5f : 0.9f));
        b.onClick = [this, t] { proc.setValue(colourParam(M_TYPE), (float) t); refresh(); };
        addAndMakeVisible(b);
    }
    typeButtons[CT_Tape].setTooltip("Tape machines: hysteresis saturation, head bump, gap loss, wow, flutter and hiss");
    typeButtons[CT_Tube].setTooltip("Tube stages modelled from triode curves: bias, grid blocking and power-supply sag");
    typeButtons[CT_Console].setTooltip("Console channels: transformers, amplifier stage, channel tolerances and crosstalk");
    typeButtons[CT_Inflator].setTooltip("Loudness inflator: more perceived level with very little audible distortion");
    typeButtons[CT_Destroy].setTooltip("Crushing compression, bit and sample-rate reduction, darkness and starved gating");

    fillCombo(posBox, paramDefs()[(size_t) colourParam(M_POS)]);
    addAndMakeVisible(posBox);
    posAtt = std::make_unique<ComboAtt>(proc.apvts, "col_pos", posBox);
    posBox.setTooltip("Pre: the unit colours the input before the bands. Post: it colours the sum of the bands");

    const auto acc = colours::text.withAlpha(0.85f);
    drive = std::make_unique<Knob>(proc, colourParam(M_DRIVE), "DRIVE", colours::accent);
    mix = std::make_unique<Knob>(proc, colourParam(M_MIX), "MIX", acc);
    trim = std::make_unique<Knob>(proc, colourParam(M_TRIM), "TRIM", acc);
    for (auto* k : { drive.get(), mix.get(), trim.get() }) addAndMakeVisible(*k);
    drive->slider.setTooltip("How hard the signal hits the unit");
    trim->slider.setTooltip("Output level of the unit");

    // tape
    perType[CT_Tape] = {
        { &makeCombo(tapeMachine, tapeMachineLabel, tapeMachineAtt, colourParam(M_TAPE_MACHINE), "MACHINE"), 138 },
        { &makeCombo(tapeSpeed, tapeSpeedLabel, tapeSpeedAtt, colourParam(M_TAPE_SPEED), "SPEED"), 0 } };
    tapeBias = makeKnob(colourParam(M_TAPE_BIAS), "BIAS", CT_Tape);
    tapeWow = makeKnob(colourParam(M_TAPE_WOW), "WOW", CT_Tape);
    tapeFlutter = makeKnob(colourParam(M_TAPE_FLUTTER), "FLUTTER", CT_Tape);
    tapeNoise = makeKnob(colourParam(M_TAPE_NOISE), "HISS", CT_Tape);
    tapeBias->slider.setTooltip("Negative under-biases the tape (grittier, brighter), positive over-biases it (cleaner, darker)");
    for (auto* k : { tapeBias.get(), tapeWow.get(), tapeFlutter.get(), tapeNoise.get() }) perType[CT_Tape].push_back({ k, 72 });
    // tube
    perType[CT_Tube] = { { &makeCombo(tubeModel, tubeModelLabel, tubeModelAtt, colourParam(M_TUBE_MODEL), "TUBE"), 140 } };
    tubeBias = makeKnob(colourParam(M_TUBE_BIAS), "BIAS", CT_Tube);
    tubeSag = makeKnob(colourParam(M_TUBE_SAG), "SAG", CT_Tube);
    tubeBias->slider.setTooltip("Negative runs the tube cold (cut-off clipping, sputter), positive runs it hot (grid conduction, more even harmonics)");
    tubeSag->slider.setTooltip("Power-supply sag and bias shift on loud passages");
    for (auto* k : { tubeBias.get(), tubeSag.get() }) perType[CT_Tube].push_back({ k, 80 });
    // console
    perType[CT_Console] = { { &makeCombo(conModel, conModelLabel, conModelAtt, colourParam(M_CON_MODEL), "DESK"), 132 } };
    conCrosstalk = makeKnob(colourParam(M_CON_CROSSTALK), "CROSSTALK", CT_Console);
    conVariance = makeKnob(colourParam(M_CON_VARIANCE), "VARIANCE", CT_Console);
    conNoise = makeKnob(colourParam(M_CON_NOISE), "NOISE", CT_Console);
    conVariance->slider.setTooltip("Component tolerances: left and right channels drift apart slightly");
    for (auto* k : { conCrosstalk.get(), conVariance.get(), conNoise.get() }) perType[CT_Console].push_back({ k, 80 });
    // inflator
    infEffect = makeKnob(colourParam(M_INF_EFFECT), "EFFECT", CT_Inflator);
    infCurve = makeKnob(colourParam(M_INF_CURVE), "CURVE", CT_Inflator);
    for (auto* b : { &infClip, &infSplit })
    {
        b->setClickingTogglesState(true);
        b->setColour(juce::TextButton::buttonOnColourId, typeColour(CT_Inflator).withAlpha(0.8f));
        addChildComponent(*b);
    }
    infClipAtt = std::make_unique<ButtonAtt>(proc.apvts, "inf_clip", infClip);
    infSplitAtt = std::make_unique<ButtonAtt>(proc.apvts, "inf_split", infSplit);
    infSplit.setTooltip("Inflates low, mid and high bands separately");
    perType[CT_Inflator] = { { infEffect.get(), 80 }, { infCurve.get(), 80 }, { &infClip, 116 }, { &infSplit, 0 } };
    // destroy
    dstCrush = makeKnob(colourParam(M_DST_CRUSH), "CRUSH", CT_Destroy);
    dstBits = makeKnob(colourParam(M_DST_BITS), "BITS", CT_Destroy);
    dstRate = makeKnob(colourParam(M_DST_RATE), "RATE", CT_Destroy);
    dstDark = makeKnob(colourParam(M_DST_DARK), "DARK", CT_Destroy);
    dstStarve = makeKnob(colourParam(M_DST_STARVE), "STARVE", CT_Destroy);
    dstStarve->slider.setTooltip("Starves the circuit so quiet signal sputters and gates");
    for (auto* k : { dstCrush.get(), dstBits.get(), dstRate.get(), dstDark.get(), dstStarve.get() }) perType[CT_Destroy].push_back({ k, 74 });

    for (int t = 0; t < kNumColourTypes; ++t)
        for (auto& it : perType[t]) allTypeComps.push_back(it.comp);
    refresh();
}

// Items lay out left to right. An item with width 0 shares the previous item's column, stacked below it.
void ColourPanel::layoutItems(juce::Rectangle<int> area, const std::vector<Item>& items)
{
    juce::Rectangle<int> cell;
    for (size_t i = 0; i < items.size(); ++i)
    {
        const auto& it = items[i];
        const bool stackedNext = i + 1 < items.size() && items[i + 1].width == 0;
        if (it.width > 0) { cell = area.removeFromLeft(it.width); area.removeFromLeft(6); }
        const int w = cell.getWidth() - 8;
        const int cy = cell.getCentreY();
        if (dynamic_cast<juce::ComboBox*>(it.comp) != nullptr)
        {
            // a combo has its label above it: 16 px label + 24 px box
            const int y = it.width == 0 ? cy + 6 + 16 : (stackedNext ? cy - 40 + 16 : cy - 20 + 16);
            it.comp->setBounds(cell.getX() + 4, y - 4, w, 24);
        }
        else if (dynamic_cast<juce::TextButton*>(it.comp) != nullptr)
        {
            const int y = it.width == 0 ? cy + 4 : (stackedNext ? cy - 30 : cy - 13);
            it.comp->setBounds(cell.getX() + 4, y, w, 26);
        }
        else it.comp->setBounds(cell);
    }
}

void ColourPanel::resized()
{
    auto r = getLocalBounds().reduced(12, 8);
    auto left = r.removeFromLeft(172);
    auto title = left.removeFromTop(24);
    posBox.setBounds(title.removeFromRight(72).reduced(0, 1));
    left.removeFromTop(6);
    const int bw = (left.getWidth() - 4) / 2;
    for (int t = 0; t < kNumColourTypes; ++t)
    {
        const int row = t / 2, col = t % 2;
        typeButtons[(size_t) t].setBounds(left.getX() + col * (bw + 4), left.getY() + row * 27, bw, 24);
    }
    r.removeFromLeft(12);
    curveArea = r.removeFromLeft(120);
    r.removeFromLeft(10);
    trim->setBounds(r.removeFromRight(76));
    mix->setBounds(r.removeFromRight(76));
    r.removeFromRight(6);
    drive->setBounds(r.removeFromLeft(76));
    r.removeFromLeft(6);
    typeArea = r;
    for (int t = 0; t < kNumColourTypes; ++t) layoutItems(typeArea, perType[t]);
}

void ColourPanel::refresh()
{
    const int type = juce::jlimit(0, kNumColourTypes - 1, (int) std::lround(proc.value(colourParam(M_TYPE))));
    for (int t = 0; t < kNumColourTypes; ++t)
        typeButtons[(size_t) t].setToggleState(t == type, juce::dontSendNotification);
    if (type != shownType)
    {
        shownType = type;
        for (auto* c : allTypeComps) c->setVisible(false);
        for (auto& it : perType[type]) it.comp->setVisible(true);
        const bool on = type != CT_Off;
        for (auto* k : { drive.get(), mix.get(), trim.get() }) { k->setEnabled(on); k->setAlpha(on ? 1.0f : 0.4f); }
        posBox.setEnabled(on);
    }
    const float lv = proc.getEngine().colourLevel.exchange(0.0f);
    activity = std::max(juce::jlimit(0.0f, 1.0f, lv * 4.0f), activity * 0.85f);
    repaint(curveArea.expanded(4));
    repaint(0, 0, 120, 36);
}

void ColourPanel::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    const int type = shownType < 0 ? 0 : shownType;
    const auto col = typeColour(type);

    auto title = getLocalBounds().reduced(12, 8).removeFromTop(24).toFloat();
    g.setColour(col.withAlpha(type == CT_Off ? 0.4f : 0.35f + 0.6f * activity));
    g.fillEllipse(title.getX(), title.getCentreY() - 4.0f, 8.0f, 8.0f);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::bold)));
    g.drawText("COLOUR", title.withTrimmedLeft(14), juce::Justification::centredLeft);

    // transfer curve of the unit as set
    auto c = curveArea.toFloat();
    g.setColour(colours::panelHi);
    g.fillRoundedRectangle(c, 4.0f);
    std::vector<float> values(paramDefs().size());
    for (size_t i = 0; i < values.size(); ++i) values[i] = proc.value((int) i);
    const auto ep = EngineParams::fromValues(values.data());
    juce::String caption;
    switch (type)
    {
        case CT_Tape: caption = juce::String(paramDefs()[(size_t) colourParam(M_TAPE_MACHINE)].choices[(size_t) ep.colour.tape.machine]) + ", "
                                + paramDefs()[(size_t) colourParam(M_TAPE_SPEED)].choices[(size_t) ep.colour.tape.speed]; break;
        case CT_Tube: caption = paramDefs()[(size_t) colourParam(M_TUBE_MODEL)].choices[(size_t) ep.colour.tube.model]; break;
        case CT_Console: caption = paramDefs()[(size_t) colourParam(M_CON_MODEL)].choices[(size_t) ep.colour.console.model]; break;
        case CT_Inflator: caption = ep.colour.inflator.split ? "3-band inflate" : "inflate"; break;
        case CT_Destroy: caption = juce::String(ep.colour.destroy.bits, 1) + " bit, " + freqText(ep.colour.destroy.rateHz) + " Hz"; break;
        default: caption = "bypassed"; break;
    }
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText(caption, c.reduced(6, 3).removeFromBottom(12), juce::Justification::centred);
    auto plot = c.reduced(8, 6).withTrimmedBottom(12);
    g.setColour(colours::outline);
    g.drawLine(plot.getX(), plot.getBottom(), plot.getRight(), plot.getY(), 0.7f);
    g.drawLine(plot.getCentreX(), plot.getY(), plot.getCentreX(), plot.getBottom(), 0.5f);
    g.drawLine(plot.getX(), plot.getCentreY(), plot.getRight(), plot.getCentreY(), 0.5f);
    if (type != CT_Off)
    {
        juce::Path p;
        for (int i = 0; i <= 100; ++i)
        {
            const float x = -1.0f + 0.02f * (float) i;
            const float y = juce::jlimit(-1.3f, 1.3f, ColourStage::preview(ep.colour, x));
            const float px = plot.getX() + (x + 1.0f) * 0.5f * plot.getWidth();
            const float py = plot.getCentreY() - y * 0.5f * plot.getHeight() / 1.15f;
            if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
        }
        g.saveState();
        g.reduceClipRegion(plot.toNearestInt());
        g.setColour(col.withAlpha(0.25f));
        g.strokePath(p, juce::PathStrokeType(4.0f));
        g.setColour(col);
        g.strokePath(p, juce::PathStrokeType(1.6f));
        g.restoreState();
    }
}

// ---------------------------------------------------------------- Editor
CharacterEditor::CharacterEditor(CharacterProcessor& p)
    : AudioProcessorEditor(p), proc(p), display(p), curve(p), colourPanel(p)
{
    setLookAndFeel(&lnf);

    addAndMakeVisible(presetBox);
    presetBox.setTextWhenNothingSelected("Init");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.applyFactoryPreset(id - 1);
        else if (id - 1000 < userFiles.size()) proc.loadUserPreset(userFiles[id - 1000]);
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton, &punishButton, &autoButton })
        addAndMakeVisible(*b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };
    punishButton.setClickingTogglesState(true);
    autoButton.setClickingTogglesState(true);
    punishButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffff5a5a));
    punishButton.setTooltip("Adds 20 dB of drive to every band");
    autoButton.setTooltip("Keeps the output level close to the input level as you drive harder");
    punishAtt = std::make_unique<ButtonAtt>(proc.apvts, "punish", punishButton);
    autoAtt = std::make_unique<ButtonAtt>(proc.apvts, "autogain", autoButton);

    fillCombo(qualityBox, paramDefs()[G_QUALITY]);
    fillCombo(bandsBox, paramDefs()[G_BANDS]);
    addAndMakeVisible(qualityBox);
    addAndMakeVisible(bandsBox);
    qualityAtt = std::make_unique<ComboAtt>(proc.apvts, "quality", qualityBox);
    bandsAtt = std::make_unique<ComboAtt>(proc.apvts, "bands", bandsBox);
    for (auto* l : { &qualityLabel, &bandsLabel, &lfoSyncLabel, &lfoShapeLabel })
    {
        l->setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        l->setColour(juce::Label::textColourId, colours::dim);
        l->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(*l);
    }
    qualityLabel.setText("OVERSAMPLE", juce::dontSendNotification);
    bandsLabel.setText("BANDS", juce::dontSendNotification);
    lfoSyncLabel.setText("SYNC", juce::dontSendNotification);
    lfoShapeLabel.setText("SHAPE", juce::dontSendNotification);
    lfoSyncLabel.setJustificationType(juce::Justification::centred);
    lfoShapeLabel.setJustificationType(juce::Justification::centred);

    addAndMakeVisible(display);
    display.onBandSelected = [this](int b) { selectBand(b); };
    addAndMakeVisible(curve);
    addAndMakeVisible(colourPanel);

    for (int b = 0; b < kMaxBands; ++b)
    {
        strips[(size_t) b] = std::make_unique<BandStrip>(proc, b);
        strips[(size_t) b]->onSelect = [this, b] { selectBand(b); };
        addAndMakeVisible(*strips[(size_t) b]);
    }

    const auto acc = colours::text.withAlpha(0.85f);
    input = std::make_unique<Knob>(proc, G_INPUT, "INPUT", acc);
    lowCut = std::make_unique<Knob>(proc, G_LOWCUT, "LOW CUT", acc);
    thump = std::make_unique<Knob>(proc, G_THUMP, "THUMP", acc);
    highCut = std::make_unique<Knob>(proc, G_HIGHCUT, "HIGH CUT", acc);
    lfoRate = std::make_unique<Knob>(proc, G_LFO_RATE, "LFO RATE", acc);
    mix = std::make_unique<Knob>(proc, G_MIX, "MIX", colours::accent);
    output = std::make_unique<Knob>(proc, G_OUTPUT, "OUTPUT", acc);
    for (auto* k : { input.get(), lowCut.get(), thump.get(), highCut.get(), lfoRate.get(), mix.get(), output.get() })
        addAndMakeVisible(*k);
    thump->slider.setTooltip("Resonant bump at the low cut frequency");
    fillCombo(lfoSync, paramDefs()[G_LFO_SYNC]);
    fillCombo(lfoShape, paramDefs()[G_LFO_SHAPE]);
    addAndMakeVisible(lfoSync);
    addAndMakeVisible(lfoShape);
    lfoSyncAtt = std::make_unique<ComboAtt>(proc.apvts, "lfosync", lfoSync);
    lfoShapeAtt = std::make_unique<ComboAtt>(proc.apvts, "lfoshape", lfoShape);

    inMeter.label = "IN";
    outMeter.label = "OUT";
    addAndMakeVisible(inMeter);
    addAndMakeVisible(outMeter);

    proc.addChangeListener(this);
    refreshPresetBox();
    selectBand(0);
    setSize(1060, 838);
    startTimerHz(30);
}

CharacterEditor::~CharacterEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void CharacterEditor::refreshPresetBox()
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

void CharacterEditor::stepPreset(int delta)
{
    const int n = proc.getNumPrograms();
    proc.applyFactoryPreset(((proc.getCurrentProgram() + delta) % n + n) % n);
}

void CharacterEditor::savePreset()
{
    auto dir = CharacterProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".chpreset"), "*.chpreset");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension("chpreset"));
                             refreshPresetBox();
                         });
}

void CharacterEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", CharacterProcessor::userPresetDirectory(), "*.chpreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                             refreshPresetBox();
                         });
}

void CharacterEditor::selectBand(int b)
{
    selected = juce::jlimit(0, kMaxBands - 1, b);
    display.selectedBand = selected;
    curve.band = selected;
    for (int i = 0; i < kMaxBands; ++i) strips[(size_t) i]->setSelected(i == selected);
    display.repaint();
    curve.repaint();
}

void CharacterEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    auto head = getLocalBounds().removeFromTop(50).reduced(16, 0);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("CHARACTER", head.removeFromLeft(150), juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("analog saturation", head.removeFromLeft(110), juce::Justification::centredLeft);

    // footer panel
    auto foot = getLocalBounds().removeFromBottom(130).reduced(12, 8).toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(foot, 6.0f);
    const float ag = proc.getEngine().autoGainDb.load();
    if (proc.value(G_AUTOGAIN) > 0.5f)
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText("auto " + juce::String(ag, 1) + " dB", juce::Rectangle<float>(foot.getRight() - 140, foot.getY() + 4, 70, 14), juce::Justification::centredRight);
    }
}

void CharacterEditor::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop(50).reduced(12, 12);
    head.removeFromLeft(250);
    prevButton.setBounds(head.removeFromLeft(24));
    head.removeFromLeft(4);
    presetBox.setBounds(head.removeFromLeft(196));
    head.removeFromLeft(4);
    nextButton.setBounds(head.removeFromLeft(24));
    head.removeFromLeft(6);
    saveButton.setBounds(head.removeFromLeft(48));
    head.removeFromLeft(4);
    loadButton.setBounds(head.removeFromLeft(48));
    autoButton.setBounds(head.removeFromRight(84));
    head.removeFromRight(6);
    punishButton.setBounds(head.removeFromRight(70));
    head.removeFromRight(12);
    qualityBox.setBounds(head.removeFromRight(58));
    head.removeFromRight(6);
    qualityLabel.setBounds(head.removeFromRight(80));
    head.removeFromRight(8);
    bandsBox.setBounds(head.removeFromRight(50));
    bandsLabel.setBounds(head.removeFromRight(48));

    auto foot = r.removeFromBottom(130).reduced(12, 8).reduced(10, 6);
    auto meters = foot.removeFromRight(56);
    inMeter.setBounds(meters.removeFromLeft(24));
    meters.removeFromLeft(8);
    outMeter.setBounds(meters.removeFromLeft(24));
    foot.removeFromRight(70);
    const int kw = 86;
    input->setBounds(foot.removeFromLeft(kw));
    foot.removeFromLeft(14);
    lowCut->setBounds(foot.removeFromLeft(kw));
    thump->setBounds(foot.removeFromLeft(kw));
    highCut->setBounds(foot.removeFromLeft(kw));
    foot.removeFromLeft(14);
    lfoRate->setBounds(foot.removeFromLeft(kw));
    auto lfoCol = foot.removeFromLeft(96).reduced(4, 6);
    lfoSyncLabel.setBounds(lfoCol.removeFromTop(14));
    lfoSync.setBounds(lfoCol.removeFromTop(24));
    lfoCol.removeFromTop(8);
    lfoShapeLabel.setBounds(lfoCol.removeFromTop(14));
    lfoShape.setBounds(lfoCol.removeFromTop(24));
    output->setBounds(foot.removeFromRight(kw));
    mix->setBounds(foot.removeFromRight(kw));

    colourPanel.setBounds(r.removeFromBottom(128).reduced(12, 0));
    r.removeFromBottom(10);
    auto mid = r.reduced(12, 0);
    auto top = mid.removeFromTop(210);
    curve.setBounds(top.removeFromRight(220));
    top.removeFromRight(10);
    display.setBounds(top);
    mid.removeFromTop(10);
    const int gap = 10;
    const int w = (mid.getWidth() - gap * (kMaxBands - 1)) / kMaxBands;
    for (int b = 0; b < kMaxBands; ++b)
    {
        strips[(size_t) b]->setBounds(mid.removeFromLeft(w));
        mid.removeFromLeft(gap);
    }
}

void CharacterEditor::timerCallback()
{
    auto& eng = proc.getEngine();
    inMeter.push(eng.inPeak.exchange(0.0f));
    outMeter.push(eng.outPeak.exchange(0.0f));

    const int nb = (int) std::lround(proc.value(G_BANDS)) + 1;
    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& s = *strips[(size_t) b];
        s.setActive(b < nb);
        const float lv = eng.bandLevel[b].exchange(0.0f);
        s.activity = std::max(lv, s.activity * 0.85f);
        float lo = b == 0 ? 20.0f : proc.value(G_X1 + b - 1);
        float hi = b == nb - 1 ? 20000.0f : proc.value(G_X1 + b);
        s.setRangeText(b < nb ? freqText(lo) + " - " + freqText(hi) + " Hz" : juce::String("off"));
        s.repaint(0, 0, 40, 26);
    }
    if (selected >= nb) selectBand(nb - 1);
    colourPanel.refresh();

    // analyser
    const int got = proc.readAnalyser(readBuf.data(), (int) readBuf.size());
    for (int i = 0; i < got; ++i) { ring[(size_t) ringPos] = readBuf[(size_t) i]; ringPos = (ringPos + 1) % kFftSize; }
    if (got > 0)
    {
        for (int i = 0; i < kFftSize; ++i) fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % kFftSize)];
        std::fill(fftData.begin() + kFftSize, fftData.end(), 0.0f);
        window.multiplyWithWindowingTable(fftData.data(), (size_t) kFftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());
        const float norm = 4.0f / (float) kFftSize;
        for (int i = 0; i < kFftSize / 2; ++i)
        {
            const float db = gainToDb(fftData[(size_t) i] * norm);
            auto& s = smoothed[(size_t) i];
            s = db > s ? db : s + (db - s) * 0.25f;
        }
    }
    else
        for (auto& s : smoothed) s = std::max(-100.0f, s - 2.0f);
    display.setSpectrum(smoothed, (float) (proc.getSampleRateSafe() / kFftSize));
    curve.repaint();
    repaint(getWidth() - 200, getHeight() - 130, 200, 30);
}
} // namespace ch::ui
