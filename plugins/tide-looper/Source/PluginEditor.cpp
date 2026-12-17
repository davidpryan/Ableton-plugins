#include "PluginEditor.h"

using namespace tideui;
using tide::TState; using tide::Pending;

// ------------------------------------------------------------------ look and feel
TideLookAndFeel::TideLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, Palette::panel2());
    setColour (juce::ComboBox::textColourId, Palette::text());
    setColour (juce::ComboBox::outlineColourId, Palette::edge());
    setColour (juce::ComboBox::arrowColourId, Palette::dim());
    setColour (juce::PopupMenu::backgroundColourId, Palette::panel());
    setColour (juce::PopupMenu::textColourId, Palette::text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::teal().withAlpha (0.35f));
    setColour (juce::Label::textColourId, Palette::dim());
    setColour (juce::Slider::textBoxTextColourId, Palette::text());
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, Palette::text());
    setColour (juce::TextButton::textColourOnId, Palette::text());
}

void TideLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float d = juce::jmin (b.getWidth(), b.getHeight()), r = d * 0.5f;
    auto c = b.getCentre();
    g.setColour (Palette::panel2()); g.fillEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f);
    juce::Path track; track.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0.f, a0, a1, true);
    g.setColour (Palette::edge()); g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ang = a0 + pos * (a1 - a0);
    juce::Path val; val.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0.f, a0, ang, true);
    g.setColour (s.isEnabled() ? Palette::teal() : Palette::dim());
    g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path tick; tick.addRectangle (-1.5f, -r * 0.72f, 3.f, r * 0.34f);
    g.setColour (Palette::text()); g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void TideLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle st, juce::Slider& s)
{
    if (st != juce::Slider::LinearVertical) { LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, st, s); return; }
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (Palette::edge()); g.fillRoundedRectangle (cx - 3.f, (float) y, 6.f, (float) h, 3.f);
    g.setColour (Palette::teal().withAlpha (0.8f)); g.fillRoundedRectangle (cx - 3.f, pos, 6.f, (float) (y + h) - pos, 3.f);
    g.setColour (Palette::text()); g.fillRoundedRectangle (cx - 11.f, pos - 5.f, 22.f, 10.f, 3.f);
    g.setColour (Palette::bg()); g.fillRect (cx - 8.f, pos - 0.75f, 16.f, 1.5f);
}

void TideLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    juce::Colour tint = Palette::teal(); bool filled = false;
    if (auto* t = dynamic_cast<TriggerButton*> (&b)) { tint = t->tint; filled = t->filled; }
    auto fill = filled ? tint.withAlpha (down ? 0.95f : over ? 0.85f : 0.75f) : Palette::panel2().brighter (down ? 0.25f : over ? 0.1f : 0.f);
    g.setColour (fill); g.fillRoundedRectangle (r, 6.f);
    g.setColour (filled ? tint : Palette::edge()); g.drawRoundedRectangle (r, 6.f, 1.f);
}

void TideLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (on ? Palette::teal().withAlpha (0.85f) : Palette::panel2().brighter (over ? 0.1f : 0.f)); g.fillRoundedRectangle (r, 6.f);
    g.setColour (on ? Palette::teal() : Palette::edge()); g.drawRoundedRectangle (r, 6.f, 1.f);
    g.setColour (on ? Palette::bg() : Palette::text()); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void TideLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5.f, 1.f);
    juce::Path p; const float cx = (float) w - 12.f, cy = (float) h * 0.5f;
    p.addTriangle (cx - 4.f, cy - 2.f, cx + 4.f, cy - 2.f, cx, cy + 3.f);
    g.setColour (Palette::dim()); g.fillPath (p);
}

TriggerButton::TriggerButton (juce::RangedAudioParameter& p, const juce::String& text) : juce::TextButton (text), param (p) {}
void TriggerButton::clicked()
{
    param.beginChangeGesture(); param.setValueNotifyingHost (1.f); param.endChangeGesture();
    startTimer (120);
}
void TriggerButton::timerCallback()
{
    stopTimer();
    param.beginChangeGesture(); param.setValueNotifyingHost (0.f); param.endChangeGesture();
}

// double-click resets to the parameter's default; dragging shows the value (with units) in a bubble
static void setupSlider (juce::Slider& s, juce::AudioProcessorValueTreeState& a, const juce::String& id, bool popup)
{
    if (auto* p = a.getParameter (id))
        s.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    if (popup) s.setPopupDisplayEnabled (true, true, nullptr);
}

// ------------------------------------------------------------------ one track
class TrackStrip : public juce::Component
{
public:
    TrackStrip (TideLooperProcessor& p, int index) : proc (p), idx (index)
    {
        auto& a = proc.apvts;
        const juce::String n = "t" + juce::String (idx + 1) + "_";
        recB = std::make_unique<TriggerButton> (*a.getParameter (n + "rec"), "REC");
        recB->filled = true;
        stopB = std::make_unique<TriggerButton> (*a.getParameter (n + "stop"), "STOP");
        clearB = std::make_unique<TriggerButton> (*a.getParameter (n + "clear"), "CLEAR");
        for (auto* c : { (juce::Component*) recB.get(), (juce::Component*) stopB.get(), (juce::Component*) clearB.get() }) addAndMakeVisible (c);
        rev.setButtonText ("REV"); addAndMakeVisible (rev); revA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, n + "rev", rev);
        inFx.setButtonText ("IN FX"); inFx.setTooltip ("Record this track through the input FX"); addAndMakeVisible (inFx);
        inFxA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (a, n + "infx", inFx);
        src.addItemList ({ "In: stereo", "In: left", "In: right", "In: mono", "In: resample" }, 1); addAndMakeVisible (src);
        srcA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, n + "src", src);
        speed.addItemList ({ "Half speed", "Normal", "Double speed" }, 1); addAndMakeVisible (speed);
        speedA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, n + "speed", speed);
        for (int i = 0; i < tide::FxCount; ++i) fx.addItem (i == 0 ? "FX: off" : juce::String ("FX: ") + tide::fxNames()[i], i + 1);
        addAndMakeVisible (fx); fxA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (a, n + "fx", fx);
        auto knob = [&] (juce::Slider& s, juce::Label& l, const char* id, const char* name, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& at)
        {
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            addAndMakeVisible (s); l.setText (name, juce::dontSendNotification); l.setJustificationType (juce::Justification::centred);
            l.setFont (juce::FontOptions (11.f)); addAndMakeVisible (l);
            at = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, n + id, s);
            setupSlider (s, a, n + id, true);
        };
        knob (amt, amtL, "fxamt", "AMOUNT", amtA); knob (rate, rateL, "fxrate", "RATE", rateA); knob (pan, panL, "pan", "PAN", panA);
        level.setSliderStyle (juce::Slider::LinearVertical); level.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (level); levelA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (a, n + "level", level);
        setupSlider (level, a, n + "level", true);
        level.setTextValueSuffix (" dB"); level.setTooltip ("Track level");
        pan.setTooltip ("Track pan"); amt.setTooltip ("Track FX amount"); rate.setTooltip ("Track FX rate / time");
        rev.setTooltip ("Play this track backwards"); speed.setTooltip ("Playback speed (tape-style: pitch follows)");
        src.setTooltip ("What this track records"); fx.setTooltip ("Track FX (shapes the playback)");
        stopB->setTooltip ("Stop this track (tap again to cancel a pending action)"); clearB->setTooltip ("Erase this track");
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        r.removeFromTop (22);
        wave = r.removeFromTop (92); r.removeFromTop (6);
        recB->setBounds (r.removeFromTop (50)); r.removeFromTop (6);
        auto row = r.removeFromTop (24); const int w3 = (row.getWidth() - 8) / 3;
        stopB->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (4); clearB->setBounds (row.removeFromLeft (w3)); row.removeFromLeft (4); rev.setBounds (row);
        r.removeFromTop (8);
        src.setBounds (r.removeFromTop (24)); r.removeFromTop (6);
        speed.setBounds (r.removeFromTop (24)); r.removeFromTop (6);
        fx.setBounds (r.removeFromTop (24)); r.removeFromTop (6);
        inFx.setBounds (r.removeFromTop (22)); r.removeFromTop (6);
        auto k = r.removeFromTop (74); const int kw = k.getWidth() / 2;
        auto k1 = k.removeFromLeft (kw), k2 = k;
        amtL.setBounds (k1.removeFromBottom (14)); amt.setBounds (k1); rateL.setBounds (k2.removeFromBottom (14)); rate.setBounds (k2);
        r.removeFromTop (4);
        auto bottom = r;
        auto left = bottom.removeFromLeft (bottom.getWidth() / 2);
        panL.setBounds (left.removeFromBottom (14)); pan.setBounds (left.removeFromTop (60).withTrimmedBottom (0));
        meter = bottom.removeFromRight (10).reduced (0, 6); level.setBounds (bottom);
        meterLeft = left;
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (Palette::panel()); g.fillRoundedRectangle (b, 10.f);
        const auto st = (TState) proc.engine.uiState[idx].load();
        const auto pe = (Pending) proc.engine.uiPending[idx].load();
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        juce::Colour col = Palette::edge(); juce::String label = "EMPTY";
        switch (st)
        {
            case TState::Recording:   col = Palette::red(); label = "RECORDING"; break;
            case TState::Playing:     col = Palette::teal(); label = "PLAYING"; break;
            case TState::Overdubbing: col = Palette::amber(); label = "OVERDUB"; break;
            case TState::Stopped:     col = Palette::dim(); label = "STOPPED"; break;
            default: break;
        }
        if (pe != Pending::None) { label = pe == Pending::Rec ? "ARMED" : pe == Pending::Dub ? "DUB NEXT" : "PLAY NEXT"; if (blink) col = Palette::text(); }
        g.setColour (col.withAlpha (0.9f)); g.fillRoundedRectangle (b.withHeight (4.f).reduced (10.f, 0.f), 2.f);
        g.setColour (Palette::text()); g.setFont (juce::FontOptions (13.f, juce::Font::bold));
        g.drawText ("TRACK " + juce::String (idx + 1), getLocalBounds().reduced (10, 8).removeFromTop (18), juce::Justification::centredLeft);
        g.setColour (col); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        g.drawText (label, getLocalBounds().reduced (10, 8).removeFromTop (18), juce::Justification::centredRight);

        // waveform
        auto w = wave.toFloat();
        g.setColour (Palette::bg()); g.fillRoundedRectangle (w, 6.f);
        const float mid = w.getCentreY(), hh = w.getHeight() * 0.46f;
        juce::Path wp;
        g.setColour (col.withAlpha (st == TState::Empty ? 0.2f : 0.85f));
        for (int i = 0; i < tide::kPeakBins; ++i)
        {
            const float x = w.getX() + 2.f + (w.getWidth() - 4.f) * ((float) i + 0.5f) / (float) tide::kPeakBins;
            const float v = juce::jmin (1.f, proc.engine.peaks[idx][i].load() * 1.2f) * hh;
            if (v > 0.4f) g.drawLine (x, mid - v, x, mid + v, 1.2f);
        }
        g.setColour (Palette::edge()); g.drawLine (w.getX(), mid, w.getRight(), mid, 0.5f);
        if (st != TState::Empty && st != TState::Stopped)
        {
            const float ph = proc.engine.uiPhase[idx].load();
            const float x = w.getX() + 2.f + (w.getWidth() - 4.f) * ph;
            g.setColour (Palette::text()); g.drawLine (x, w.getY() + 2.f, x, w.getBottom() - 2.f, 1.5f);
        }
        g.setColour (Palette::edge()); g.drawRoundedRectangle (w, 6.f, 1.f);

        // level meter
        const float lv = juce::jlimit (0.f, 1.f, proc.trackLevel[idx].load());
        g.setColour (Palette::bg()); g.fillRoundedRectangle (meter.toFloat(), 3.f);
        g.setColour (lv > 0.9f ? Palette::red() : Palette::teal());
        const float mh = meter.getHeight() * lv; g.fillRoundedRectangle (meter.toFloat().withTop (meter.getBottom() - mh), 3.f);
        updateRecLabel (st, pe);
    }

private:
    void updateRecLabel (TState st, Pending pe)
    {
        juce::String t = "REC";
        if (pe != Pending::None) t = "CANCEL";
        else switch (st)
        {
            case TState::Recording: t = "END REC"; break;
            case TState::Playing: t = "OVERDUB"; break;
            case TState::Overdubbing: t = "PLAY"; break;
            case TState::Stopped: t = "PLAY"; break;
            default: break;
        }
        recB->tint = st == TState::Recording ? Palette::red() : st == TState::Overdubbing ? Palette::amber()
                   : st == TState::Empty ? Palette::red() : Palette::teal();
        if (recB->getButtonText() != t) { recB->setButtonText (t); recB->repaint(); }
    }

    TideLooperProcessor& proc; int idx;
    juce::Rectangle<int> wave, meter, meterLeft;
    std::unique_ptr<TriggerButton> recB, stopB, clearB;
    juce::ToggleButton rev, inFx;
    juce::ComboBox speed, fx, src;
    juce::Slider amt, rate, pan, level; juce::Label amtL, rateL, panL;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> revA, inFxA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> speedA, fxA, srcA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amtA, rateA, panA, levelA;
};

// ------------------------------------------------------------------ editor
TideLooperEditor::Knob& TideLooperEditor::addKnob (const juce::String& id, const juce::String& label)
{
    auto k = std::make_unique<Knob>();
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 62, 14);
    k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k->s.setColour (juce::Slider::textBoxTextColourId, Palette::text());
    addAndMakeVisible (k->s);
    k->l.setText (label, juce::dontSendNotification); k->l.setJustificationType (juce::Justification::centred); k->l.setFont (juce::FontOptions (11.f));
    addAndMakeVisible (k->l);
    k->a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    setupSlider (k->s, proc.apvts, id, false);
    knobs.push_back (std::move (k)); return *knobs.back();
}
TideLooperEditor::Combo& TideLooperEditor::addCombo (const juce::String& id, const juce::String& label)
{
    auto c = std::make_unique<Combo>();
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c->c.addItemList (p->choices, 1);
    addAndMakeVisible (c->c);
    c->l.setText (label, juce::dontSendNotification); c->l.setFont (juce::FontOptions (11.f)); addAndMakeVisible (c->l);
    c->a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->c);
    combos.push_back (std::move (c)); return *combos.back();
}

TideLooperEditor::TideLooperEditor (TideLooperProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    for (int t = 0; t < tide::kTracks; ++t) { strips.push_back (std::make_unique<TrackStrip> (proc, t)); addAndMakeVisible (*strips.back()); }

    cBars = &addCombo ("bars", "LENGTH"); cQuant = &addCombo ("quant", "QUANTIZE"); cAfter = &addCombo ("afterrec", "AFTER REC"); cMode = &addCombo ("mode", "PLAY MODE");
    kKeep = &addKnob ("feedback", "OVERDUB KEEP");
    countIn.b.setButtonText ("COUNT-IN"); addAndMakeVisible (countIn.b);
    countIn.a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "countin", countIn.b);
    cInFx = &addCombo ("infx", "INPUT FX"); kInAmt = &addKnob ("infxamt", "AMOUNT"); kInRate = &addKnob ("infxrate", "RATE"); kInGain = &addKnob ("ingain", "INPUT GAIN");
    monitor.b.setButtonText ("MONITOR"); addAndMakeVisible (monitor.b);
    monitor.a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "monitor", monitor.b);
    cGuide = &addCombo ("guide", "RHYTHM GUIDE"); cPattern = &addCombo ("gpattern", "PATTERN"); kGVol = &addKnob ("gvol", "VOLUME");
    kMaster = &addKnob ("master", "MASTER");
    kMaster->s.setTextValueSuffix (" dB"); kMaster->s.setPopupDisplayEnabled (true, true, nullptr);
    countIn.b.setTooltip ("One bar of click before the very first recording");
    monitor.b.setTooltip ("Hear the (FX-processed) input at the output. Turn off if you monitor through the Live track");
    savedNote.setFont (juce::FontOptions (10.5f)); savedNote.setJustificationType (juce::Justification::centredLeft);
    savedNote.setColour (juce::Label::textColourId, Palette::dim()); addAndMakeVisible (savedNote);
    tooltipWindow.setMillisecondsBeforeTipAppears (600);

    auto trig = [&] (const char* id, const char* text, juce::Colour c = Palette::teal())
    {
        triggers.push_back (std::make_unique<TriggerButton> (*proc.apvts.getParameter (id), text));
        triggers.back()->tint = c; addAndMakeVisible (*triggers.back()); return triggers.back().get();
    };
    undoB = trig ("undo", "UNDO", Palette::amber()); redoB = trig ("redo", "REDO", Palette::amber());
    stopAllB = trig ("stopall", "STOP ALL"); playAllB = trig ("playall", "PLAY ALL"); clearAllB = trig ("clearall", "CLEAR ALL", Palette::red());
    undoB->setTooltip ("Undo the last recording / overdub pass"); redoB->setTooltip ("Redo");
    playAllB->setTooltip ("Start every stopped track at the next quantize point");

    addAndMakeVisible (presetBox); addAndMakeVisible (prevBtn); addAndMakeVisible (nextBtn); addAndMakeVisible (saveBtn);
    prevBtn.onClick = [this] { stepPreset (-1); }; nextBtn.onClick = [this] { stepPreset (1); }; saveBtn.onClick = [this] { savePresetDialog(); };
    presetBox.onChange = [this] { choosePreset (presetBox.getSelectedId()); };
    refreshPresetMenu();
    setSize (1180, 726);
    startTimerHz (30);
}

TideLooperEditor::~TideLooperEditor() { setLookAndFeel (nullptr); }

void TideLooperEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = tide::factoryPresets();
    presetBox.addSectionHeading ("Factory");
    for (size_t i = 0; i < all.size(); ++i) presetBox.addItem (all[i].name, (int) i + 1);
    userPresets = proc.listUserPresets();
    if (userPresets.size() > 0) { presetBox.addSectionHeading ("User"); for (int i = 0; i < userPresets.size(); ++i) presetBox.addItem (userPresets[i], 1000 + i); }
    int id = 0;
    for (size_t i = 0; i < all.size(); ++i) if (all[i].name == proc.currentPresetName.toStdString()) id = (int) i + 1;
    for (int i = 0; i < userPresets.size(); ++i) if (userPresets[i] == proc.currentPresetName) id = 1000 + i;
    if (id) presetBox.setSelectedId (id, juce::dontSendNotification); else presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}
void TideLooperEditor::choosePreset (int id)
{
    if (id >= 1000) proc.loadUserPreset (userPresets[id - 1000]);
    else if (id >= 1) proc.applyFactory (id - 1);
}
void TideLooperEditor::stepPreset (int d)
{
    const int n = (int) tide::factoryPresets().size();
    const int cur = juce::jlimit (0, n - 1, proc.currentPreset);
    proc.applyFactory ((cur + d + n) % n); refreshPresetMenu();
}
void TideLooperEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName, "Name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1 && proc.saveUserPreset (w->getTextEditorContents ("name"))) refreshPresetMenu();
        delete w;
    }), false);
}

void TideLooperEditor::timerCallback()
{
    outShown = juce::jmax (proc.outLevel.load(), outShown * 0.85f);
    for (auto& s : strips) s->repaint();
    repaint (clockBox.getUnion (meterBox)); // cheap
    undoB->setEnabled (proc.engine.uiCanUndo.load()); redoB->setEnabled (proc.engine.uiCanRedo.load());
    undoB->setAlpha (undoB->isEnabled() ? 1.f : 0.45f); redoB->setAlpha (redoB->isEnabled() ? 1.f : 0.45f);
    const juce::String note = proc.loopsSaveTruncated.load() ? "Some loops were too long to save with the set"
                                                            : "Loops are saved with the Live set and resume on Play";
    if (savedNote.getText() != note) savedNote.setText (note, juce::dontSendNotification);
}

void TideLooperEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::bg());
    g.setColour (Palette::text()); g.setFont (juce::FontOptions (24.f, juce::Font::bold));
    g.drawText ("TIDE LOOPER", 16, 8, 220, 34, juce::Justification::centredLeft);
    g.setColour (Palette::teal()); g.fillRoundedRectangle (16.f, 42.f, 54.f, 3.f, 1.5f);

    for (auto* r : { &loopBox, &inputBox, &guideBox, &masterBox })
    {
        g.setColour (Palette::panel()); g.fillRoundedRectangle (r->toFloat(), 10.f);
    }
    g.setColour (Palette::dim()); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
    g.drawText ("LOOP", loopBox.reduced (10, 6).removeFromTop (14), juce::Justification::centredLeft);
    g.drawText ("INPUT", inputBox.reduced (10, 6).removeFromTop (14), juce::Justification::centredLeft);
    g.drawText ("RHYTHM GUIDE", guideBox.reduced (10, 6).removeFromTop (14), juce::Justification::centredLeft);

    // clock readout
    const double beat = proc.engine.uiBeat.load(), bpb = proc.uiBeatsPerBar.load();
    const int bar = (int) std::floor (beat / bpb) + 1; const int bt = (int) std::floor (std::fmod (beat, bpb)) + 1;
    g.setColour (Palette::text()); g.setFont (juce::FontOptions (15.f, juce::Font::bold));
    g.drawText (juce::String (proc.uiBpm.load(), 1) + " BPM    " + juce::String (juce::jmax (1, bar)) + "." + juce::String (juce::jmax (1, bt)),
                clockBox, juce::Justification::centredRight);
    // master meter
    auto m = meterBox.toFloat();
    g.setColour (Palette::bg()); g.fillRoundedRectangle (m, 3.f);
    const float lv = juce::jlimit (0.f, 1.f, outShown);
    g.setColour (lv > 0.9f ? Palette::red() : Palette::teal()); g.fillRoundedRectangle (m.withWidth (m.getWidth() * lv), 3.f);
    if (proc.engine.uiCountIn.load())
    {
        g.setColour (Palette::amber()); g.setFont (juce::FontOptions (13.f, juce::Font::bold));
        g.drawText ("COUNT-IN", clockBox.withTrimmedRight (170), juce::Justification::centredRight);
    }
}

void TideLooperEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (50).reduced (16, 8);
    top.removeFromLeft (220);
    saveBtn.setBounds (top.removeFromLeft (58).reduced (0, 2)); top.removeFromLeft (8);
    prevBtn.setBounds (top.removeFromLeft (28).reduced (0, 2)); top.removeFromLeft (4);
    presetBox.setBounds (top.removeFromLeft (260).reduced (0, 2)); top.removeFromLeft (4);
    nextBtn.setBounds (top.removeFromLeft (28).reduced (0, 2));
    clockBox = top.removeFromRight (190); meterBox = top.removeFromRight (90).reduced (0, 12); top.removeFromRight (10);
    clockBox = clockBox.withHeight (30).withY (10);
    kMaster->s.setBounds (top.removeFromRight (40).withHeight (38).withY (6)); kMaster->l.setBounds (top.removeFromRight (56).withHeight (30).withY (10));
    kMaster->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); kMaster->s.setTooltip ("Master level");

    auto body = r.reduced (12, 4); body.removeFromTop (2);
    auto strip = body.removeFromLeft (5 * 174);
    for (auto& s : strips) s->setBounds (strip.removeFromLeft (174).reduced (4, 0));
    auto side = body.reduced (4, 0); side.removeFromLeft (4);

    auto place = [] (juce::Rectangle<int>& area, int h) { auto a = area.removeFromTop (h); area.removeFromTop (8); return a; };
    auto c2 = [] (Combo* c, juce::Rectangle<int> b) { c->l.setBounds (b.removeFromTop (13)); c->c.setBounds (b.removeFromTop (24)); };
    loopBox = place (side, 196);
    {
        auto a = loopBox.reduced (10, 22);
        auto row1 = a.removeFromTop (40); c2 (cBars, row1.removeFromLeft (row1.getWidth() / 2 - 3)); row1.removeFromLeft (6); c2 (cQuant, row1);
        a.removeFromTop (6);
        auto row2 = a.removeFromTop (40); c2 (cAfter, row2.removeFromLeft (row2.getWidth() / 2 - 3)); row2.removeFromLeft (6); c2 (cMode, row2);
        a.removeFromTop (6);
        auto row3 = a.removeFromTop (76);
        countIn.b.setBounds (row3.removeFromLeft (110).removeFromTop (26));
        kKeep->l.setBounds (row3.removeFromTop (13)); kKeep->s.setBounds (row3);
    }
    inputBox = place (side, 156);
    {
        auto a = inputBox.reduced (10, 22);
        auto row1 = a.removeFromTop (40);
        auto left = row1.removeFromLeft (row1.getWidth() * 6 / 10); row1.removeFromLeft (6);
        c2 (cInFx, left); monitor.b.setBounds (row1.removeFromBottom (24));
        a.removeFromTop (2);
        const int w = a.getWidth() / 3;
        for (auto* k : { kInAmt, kInRate, kInGain }) { auto b = a.removeFromLeft (w); k->l.setBounds (b.removeFromTop (13)); k->s.setBounds (b); }
    }
    guideBox = place (side, 156);
    {
        auto a = guideBox.reduced (10, 22);
        c2 (cGuide, a.removeFromTop (40)); a.removeFromTop (4);
        auto row = a.removeFromTop (76);
        auto left = row.removeFromLeft (row.getWidth() * 55 / 100); row.removeFromLeft (6);
        c2 (cPattern, left.removeFromTop (40));
        kGVol->l.setBounds (row.removeFromTop (13)); kGVol->s.setBounds (row);
    }
    masterBox = side;
    {
        auto a = side.reduced (10, 8);
        auto row1 = a.removeFromTop (28);
        undoB->setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 3)); row1.removeFromLeft (6); redoB->setBounds (row1);
        a.removeFromTop (6);
        auto row2 = a.removeFromTop (28);
        stopAllB->setBounds (row2.removeFromLeft (row2.getWidth() / 2 - 3)); row2.removeFromLeft (6); playAllB->setBounds (row2);
        a.removeFromTop (6);
        clearAllB->setBounds (a.removeFromTop (28));
        savedNote.setBounds (a.withTrimmedTop (2));
    }
}
