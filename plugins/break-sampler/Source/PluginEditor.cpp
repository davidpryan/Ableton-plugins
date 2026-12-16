#include "PluginEditor.h"

static const juce::Colour bgTop (0xff1d1a17), bgBot (0xff110f0d), panel (0xff26221d), amber (0xffffb347), rust (0xffe0603a), cream (0xffeee2c8), teal (0xff6fd3c2);

// ================================================================================================
BsLookAndFeel::BsLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff35302a));
    setColour (juce::TextButton::textColourOffId, cream);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2c2823));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff5a5145));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff2c2823));
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff35302a));
    setColour (juce::TooltipWindow::textColourId, cream);
}

void BsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.13f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.10f)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setGradientFill (juce::ColourGradient (amber, cx - r, cy, rust, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4238), cx, cy - ir, juce::Colour (0xff1c1915), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (cream); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (amber.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void BsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    g.setColour (on ? amber.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? amber : juce::Colours::grey); g.drawRoundedRectangle (r, 5.f, 1.2f);
    g.setColour (on ? juce::Colours::white : juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (juce::jmax (10.f, r.getHeight() * 0.5f))); g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

// ================================================================================================
WaveformView::WaveformView (BreakSamplerProcessor& p) : proc (p)
{
    setTooltip ("Click a slice to select and hear it (slices are also played by keys C1 upward). Drag a marker to move it. Double-click to add a marker, or double-click a marker to remove it. "
                "Drop an audio file here to load it.");
    refresh();
}

void WaveformView::refresh()
{
    model = proc.getModel();
    cacheValid = false; repaint();
}

int WaveformView::xOf (int s) const { return model && model->audio ? (int) ((double) s / std::max (1, model->audio->size()) * getWidth()) : 0; }
int WaveformView::sampleAt (int x) const { return model && model->audio ? (int) ((double) x / std::max (1, getWidth()) * model->audio->size()) : 0; }

int WaveformView::markerNear (int x) const
{
    if (! model) return -1;
    int best = -1, bd = 7;
    for (size_t i = 1; i < model->slices.size(); ++i)
    {
        const int d = std::abs (xOf (model->slices[i].start) - x);
        if (d < bd) { bd = d; best = (int) i; }
    }
    return best;
}

int WaveformView::sliceAt (int s) const
{
    if (! model) return -1;
    for (size_t i = 0; i < model->slices.size(); ++i) if (s >= model->slices[i].start && s < model->slices[i].end) return (int) i;
    return -1;
}

void WaveformView::rebuildCache()
{
    const int w = std::max (1, getWidth()), h = std::max (1, getHeight());
    cache = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (cache);
    cacheValid = true;
    if (! model || ! model->audio) return;
    const auto& d = *model->audio;
    for (size_t i = 0; i < model->slices.size(); ++i)
    {
        const int x0 = xOf (model->slices[i].start), x1 = xOf (model->slices[i].end);
        g.setColour ((i % 2 ? rust : amber).withAlpha (0.07f));
        g.fillRect (juce::Rectangle<int> (x0, 0, std::max (1, x1 - x0), h));
    }
    const float mid = (float) h * 0.5f, amp = (float) h * 0.46f;
    const double spp = (double) d.size() / w;
    g.setColour (cream.withAlpha (0.85f));
    for (int x = 0; x < w; ++x)
    {
        const int a = (int) (x * spp), b = std::min (d.size(), std::max (a + 1, (int) ((x + 1) * spp)));
        float mn = 0.f, mx = 0.f;
        const int stride = std::max (1, (b - a) / 64);
        for (int i = a; i < b; i += stride) { mn = std::min (mn, d.mono[(size_t) i]); mx = std::max (mx, d.mono[(size_t) i]); }
        g.drawVerticalLine (x, mid - mx * amp, std::max (mid - mx * amp + 1.f, mid - mn * amp));
    }
}

void WaveformView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff15130f)); g.fillRoundedRectangle (r, 6.f);
    if (! cacheValid || cache.getWidth() != getWidth() || cache.getHeight() != getHeight()) rebuildCache();
    g.drawImageAt (cache, 0, 0);
    if (model && model->audio)
    {
        const int sel = proc.getSelectedSlice(), ps = proc.playSlice.load();
        if (sel >= 0 && sel < (int) model->slices.size())
        {
            const int x0 = xOf (model->slices[(size_t) sel].start), x1 = xOf (model->slices[(size_t) sel].end);
            g.setColour (teal.withAlpha (0.14f)); g.fillRect (x0, 0, std::max (1, x1 - x0), getHeight());
        }
        if (ps >= 0 && ps < (int) model->slices.size() && proc.playStep.load() >= 0)
        {
            const int x0 = xOf (model->slices[(size_t) ps].start), x1 = xOf (model->slices[(size_t) ps].end);
            g.setColour (amber.withAlpha (0.18f)); g.fillRect (x0, 0, std::max (1, x1 - x0), getHeight());
        }
        g.setFont (juce::FontOptions (10.f));
        for (size_t i = 0; i < model->slices.size(); ++i)
        {
            const int x = xOf (model->slices[i].start);
            g.setColour (i > 0 ? amber.withAlpha (0.8f) : juce::Colours::transparentBlack);
            g.drawVerticalLine (x, 0.f, (float) getHeight());
            g.setColour (cream.withAlpha (0.75f)); g.drawText (juce::String ((int) i), x + 3, 2, 24, 12, juce::Justification::left);
        }
    }
    else { g.setColour (juce::Colours::grey); g.drawText ("Drop an audio loop here", getLocalBounds(), juce::Justification::centred); }
    if (dropHighlight) { g.setColour (amber); g.drawRoundedRectangle (r.reduced (1.f), 6.f, 2.f); }
}

void WaveformView::stopAudition()
{
    if (heldNote >= 0) { proc.keyState.noteOff (1, heldNote, 0.f); heldNote = -1; }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    dragMarker = markerNear (e.x);
    if (dragMarker >= 0) return;
    const int s = sliceAt (sampleAt (e.x));
    if (s < 0) return;
    proc.setSelectedSlice (s);
    heldNote = bsm::kBaseNote + s;
    proc.keyState.noteOn (1, heldNote, 0.9f);
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMarker >= 0) { proc.moveMarker (dragMarker, sampleAt (e.x)); }
}

void WaveformView::mouseUp (const juce::MouseEvent&) { dragMarker = -1; stopAudition(); }

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    stopAudition();
    const int m = markerNear (e.x);
    if (m >= 0) proc.removeMarker (m); else proc.addMarker (sampleAt (e.x));
}

// ================================================================================================
int StepGrid::cellAt (int x) const { return juce::jlimit (0, bsm::kSteps - 1, x * bsm::kSteps / std::max (1, getWidth())); }

void StepGrid::paint (juce::Graphics& g)
{
    const int len = juce::roundToInt (proc.apvts.getRawParameterValue ("steps")->load());
    const int cur = proc.playStep.load(), ns = sliceCount();
    const float cw = (float) getWidth() / bsm::kSteps;
    for (int i = 0; i < bsm::kSteps; ++i)
    {
        const auto s = proc.getStep (i);
        auto c = juce::Rectangle<float> (cw * (float) i, 0.f, cw, (float) getHeight()).reduced (3.f);
        const bool inRange = i < len;
        g.setColour (juce::Colours::white.withAlpha (inRange ? 0.07f : 0.025f)); g.fillRoundedRectangle (c, 5.f);
        if (s.on && inRange)
        {
            g.setColour ((s.accent ? amber : rust).withAlpha (0.88f)); g.fillRoundedRectangle (c, 5.f);
            g.setColour (juce::Colours::black.withAlpha (0.85f));
            g.setFont (juce::FontOptions (juce::jmin (22.f, cw * 0.46f), juce::Font::bold));
            g.drawText (juce::String (s.slice % ns), c.withTrimmedBottom (c.getHeight() * 0.3f), juce::Justification::centred);
            g.setFont (juce::FontOptions (10.f));
            juce::String tag;
            if (s.ratchet > 1) tag << "x" << s.ratchet << " ";
            if (s.reverse) tag << "R ";
            if (s.prob < 100) tag << s.prob << "% ";
            if (s.pitch != 0) tag << (s.pitch > 0 ? "+" : "") << s.pitch;
            g.drawText (tag.trim(), c.removeFromBottom (c.getHeight() * 0.32f), juce::Justification::centred);
        }
        g.setColour ((i % 4 == 0 ? cream : juce::Colours::grey).withAlpha (inRange ? 0.7f : 0.25f));
        g.setFont (juce::FontOptions (9.f)); g.drawText (juce::String (i + 1), c.getX(), c.getY() + 1.f, c.getWidth(), 10.f, juce::Justification::centred);
        if (i == cur) { g.setColour (teal); g.drawRoundedRectangle (c.expanded (1.f), 5.f, 2.f); }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int i = cellAt (e.x);
    if (e.mods.isPopupMenu()) { menu (i); return; }
    auto s = proc.getStep (i);
    dragStep = i; dragStartSlice = s.slice; dragY = e.y; dragged = false; wasOn = s.on;
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStep < 0) return;
    const int dy = (dragY - e.y) / 8;
    if (std::abs (e.y - dragY) > 4) dragged = true;
    if (! dragged) return;
    auto s = proc.getStep (dragStep);
    s.slice = juce::jlimit (0, std::max (0, sliceCount() - 1), dragStartSlice + dy);
    s.on = true;
    proc.setStep (dragStep, s); repaint();
}

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = cellAt (e.x);
    auto s = proc.getStep (i);
    s.slice = juce::jlimit (0, std::max (0, sliceCount() - 1), s.slice + (w.deltaY > 0 ? 1 : -1));
    s.on = true; proc.setStep (i, s); repaint();
}

void StepGrid::menu (int i)
{
    auto s = proc.getStep (i);
    juce::PopupMenu m, prob, rat, pit;
    for (int p : { 100, 75, 50, 25 }) prob.addItem (100 + p, juce::String (p) + " %", true, s.prob == p);
    for (int r = 1; r <= 4; ++r) rat.addItem (200 + r, r == 1 ? juce::String ("Off") : "x" + juce::String (r), true, s.ratchet == r);
    for (int p : { -12, -7, -5, 0, 5, 7, 12 }) pit.addItem (300 + p + 50, (p > 0 ? "+" : "") + juce::String (p) + " st", true, s.pitch == p);
    m.addItem (1, "Step on", true, s.on);
    m.addItem (2, "Reverse", true, s.reverse);
    m.addItem (3, "Accent", true, s.accent);
    m.addSubMenu ("Probability", prob); m.addSubMenu ("Ratchet", rat); m.addSubMenu ("Pitch", pit);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, i] (int r)
    {
        if (r == 0) return;
        auto s2 = proc.getStep (i);
        if (r == 1) s2.on = ! s2.on; else if (r == 2) { s2.reverse = ! s2.reverse; s2.on = true; } else if (r == 3) { s2.accent = ! s2.accent; s2.on = true; }
        else if (r >= 300) s2.pitch = r - 350; else if (r >= 200) s2.ratchet = r - 200; else if (r >= 100) s2.prob = r - 100;
        proc.setStep (i, s2); repaint();
    });
}

// ================================================================================================
BreakSamplerEditor::BreakSamplerEditor (BreakSamplerProcessor& p) : juce::AudioProcessorEditor (&p), proc (p), wave (p), grid (p)
{
    setLookAndFeel (&laf);
    setSize (900, 640);
    addAndMakeVisible (wave); addAndMakeVisible (grid);

    addKnob (bits, "bits", "Bits", "Converter bit depth. 12 is the classic sampler grit; lower is cruder.");
    addKnob (rate, "rate", "Rate", "Sample rate of the vintage converter. 26 kHz is SP-1200 territory.");
    addKnob (filter, "filter", "Filter", "Reconstruction low-pass after the converter. Lower is darker and dustier.");
    addKnob (drive, "drive", "Drive", "Analog-style saturation before the converter.");
    addKnob (noise, "noise", "Hiss", "Converter noise floor.");
    addKnob (alias, "alias", "Aliasing", "How leaky the anti-alias filter is. Higher keeps more metallic aliasing.");
    addKnob (mix, "mix", "Colour Mix", "Blend between the clean and the coloured signal.");
    addKnob (tune, "tune", "Tune", "Varispeed pitch for every slice.");
    addKnob (length, "length", "Length", "How much of each slice plays before it is cut.");
    addKnob (decay, "decay", "Decay", "Amplitude decay inside each slice. Fully right is off.");
    addKnob (gain, "gain", "Gain", "Output level.");
    addKnob (velocity, "velocity", "Velocity", "How much velocity and accents change the slice level.");
    addKnob (srcBpm, "srcbpm", "Source BPM", "Tempo at which the loop spans exactly 16 steps. Used by Fit tempo.");
    addKnob (sens, "sens", "Sens", "Transient slicing sensitivity.");
    addKnob (swing, "swing", "Swing", "Delays every second step.");
    addKnob (steps, "steps", "Steps", "Pattern length.");
    addKnob (freeTempo, "bpm", "Free BPM", "Tempo used for Free Run when the host gives none.");

    addToggle (compand, compandA, "compand", "MPC60-style companded converter: noise follows the signal level.");
    addToggle (fit, fitA, "fit", "Varispeed the slices so the loop follows the host tempo.");
    addToggle (choke, chokeA, "choke", "A new slice cuts the previous one.");
    addToggle (gate, gateA, "gate", "Cut a slice when its MIDI key is released.");
    addCombo (sliceModeBox, sliceModeA, "slicemode", "How the sample is cut into slices.");
    addCombo (divBox, divA, "div", "Number of slices for Even mode.");
    addCombo (runBox, runA, "run", "Host Sync follows the transport. Free Run plays on its own clock. Off leaves only MIDI triggering.");
    addCombo (gridBox, gridA, "grid", "Step size of the pattern.");
    sliceModeBox.onChange = [this] { proc.autoSlice(); };
    divBox.onChange = [this] { proc.autoSlice(); };
    sens.s.onValueChange = [this] { if (proc.apvts.getRawParameterValue ("slicemode")->load() > 0.5f && proc.apvts.getRawParameterValue ("slicemode")->load() < 1.5f) proc.autoSlice(); };

    modelBox.setTextWhenNothingSelected ("Converter model...");
    for (int i = 0; i < (int) bsm::colourModels().size(); ++i) modelBox.addItem (bsm::colourModels()[(size_t) i].name, i + 1);
    modelBox.onChange = [this] { proc.applyColourModel (modelBox.getSelectedId() - 1); modelBox.setSelectedId (0, juce::dontSendNotification); };
    modelBox.setTooltip ("Set the colour controls to a vintage converter character.");
    addAndMakeVisible (modelBox);

    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId(); const int nf = proc.getNumPrograms();
        if (id >= 1 && id <= nf) proc.applyFactory (id - 1);
        else if (id > 1000) proc.loadUserPreset (proc.listUserPresets()[id - 1001]);
    };
    addAndMakeVisible (presetBox);
    for (auto* b : { &prev, &next, &save, &load, &genOriginal, &genShuffle, &genRandom, &genRoll, &genClear }) addAndMakeVisible (*b);
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    save.onClick = [this] { savePreset(); };
    load.onClick = [this] { chooseFile(); };
    genOriginal.onClick = [this] { proc.generate (0); grid.repaint(); };
    genShuffle.onClick = [this] { proc.generate (1); grid.repaint(); };
    genRandom.onClick = [this] { proc.generate (2); grid.repaint(); };
    genRoll.onClick = [this] { proc.generate (3); grid.repaint(); };
    genClear.onClick = [this] { proc.generate (4); grid.repaint(); };
    genOriginal.setTooltip ("Put every slice back where it started in the loop.");
    genShuffle.setTooltip ("Shuffle which slice plays on each active step.");
    genRandom.setTooltip ("Generate a new random pattern.");
    genRoll.setTooltip ("Repeat one slice with rising ratchets on the last four steps.");
    genClear.setTooltip ("Clear the pattern.");
    load.setTooltip ("Load an audio loop (wav, aiff, flac, mp3, ogg). You can also drop a file on the waveform.");

    fileLabel.setColour (juce::Label::textColourId, juce::Colours::grey);
    fileLabel.setFont (juce::FontOptions (12.f));
    addAndMakeVisible (fileLabel);

    refreshPresetMenu();
    proc.addChangeListener (this);
    startTimerHz (30);
    changeListenerCallback (nullptr);
}

BreakSamplerEditor::~BreakSamplerEditor()
{
    stopTimer(); proc.removeChangeListener (this); setLookAndFeel (nullptr);
}

void BreakSamplerEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 15);
    k.s.setColour (juce::Slider::textBoxTextColourId, amber);
    k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.s.setTooltip (tip);
    k.name.setText (title, juce::dontSendNotification);
    k.name.setJustificationType (juce::Justification::centred);
    k.name.setFont (juce::FontOptions (12.f));
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name);
}

void BreakSamplerEditor::addToggle (juce::ToggleButton& b, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& a, const juce::String& id, const juce::String& tip)
{
    b.setTooltip (tip);
    a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b);
    addAndMakeVisible (b);
}

void BreakSamplerEditor::addCombo (juce::ComboBox& c, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& a, const juce::String& id, const juce::String& tip)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c.addItemList (p->choices, 1);
    c.setTooltip (tip);
    a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c);
    addAndMakeVisible (c);
}

void BreakSamplerEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = bsp::getFactoryPresets();
    juce::String last;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (last != all[(size_t) i].category) { if (last.isNotEmpty()) presetBox.addSeparator(); presetBox.addSectionHeading (all[(size_t) i].category); last = all[(size_t) i].category; }
        presetBox.addItem (all[(size_t) i].name, i + 1);
    }
    auto users = proc.listUserPresets();
    if (! users.isEmpty()) { presetBox.addSeparator(); presetBox.addSectionHeading ("User"); for (int i = 0; i < users.size(); ++i) presetBox.addItem (users[i], 1001 + i); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void BreakSamplerEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory (((proc.getCurrentProgram() + d) % n + n) % n);
}

void BreakSamplerEditor::savePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for this preset (sound settings and pattern):", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.currentPresetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1) { proc.saveUserPreset (w->getTextEditorContents ("name")); refreshPresetMenu(); }
        delete w;
    }), false);
}

void BreakSamplerEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a loop", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile()) loadFile (c.getResult());
    });
}

void BreakSamplerEditor::loadFile (const juce::File& f)
{
    if (! proc.loadAudioFile (f)) fileLabel.setText ("Could not read " + f.getFileName(), juce::dontSendNotification);
}

bool BreakSamplerEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void BreakSamplerEditor::filesDropped (const juce::StringArray& files, int, int)
{
    wave.dropHighlight = false; wave.repaint();
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) { loadFile (juce::File (f)); break; }
}

void BreakSamplerEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    wave.refresh(); grid.repaint();
    auto m = proc.getModel();
    fileLabel.setText (proc.getSampleName() + (m ? "  -  " + juce::String ((int) m->slices.size()) + " slices" : juce::String()), juce::dontSendNotification);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void BreakSamplerEditor::timerCallback()
{
    level = std::max (proc.outLevel.exchange (0.f), level * 0.9f);
    wave.repaint(); grid.repaint();
    repaint (getWidth() - 22, 70, 14, 200);
}

void BreakSamplerEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0, 0, bgBot, 0, (float) getHeight(), false)); g.fillAll();
    g.setColour (cream); g.setFont (juce::FontOptions (22.f, juce::Font::bold)); g.drawText ("BREAK SAMPLER", 18, 8, 240, 30, juce::Justification::left);
    g.setColour (amber); g.setFont (juce::FontOptions (11.f)); g.drawText ("slice, resequence, 12-bit colour", 18, 32, 240, 14, juce::Justification::left);
    auto drawPanel = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (amber); g.setFont (juce::FontOptions (11.f, juce::Font::bold)); g.drawText (title, r.getX() + 10, r.getY() + 4, 200, 14, juce::Justification::left);
    };
    drawPanel (panelColour, "SAMPLER COLOUR");
    drawPanel (panelPlay, "PLAYBACK");
    drawPanel (panelSeq, "SLICING AND SEQUENCER");
    // level meter
    auto m = juce::Rectangle<float> ((float) getWidth() - 20.f, 72.f, 8.f, 190.f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (m, 3.f);
    const float lv = juce::jlimit (0.f, 1.f, level);
    g.setColour (lv > 0.9f ? rust : teal); g.fillRoundedRectangle (m.withTop (m.getBottom() - m.getHeight() * lv), 3.f);
}

void BreakSamplerEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto top = r.removeFromTop (34);
    top.removeFromLeft (250);
    load.setBounds (top.removeFromRight (70).reduced (2)); top.removeFromRight (6);
    save.setBounds (top.removeFromRight (56).reduced (2));
    next.setBounds (top.removeFromRight (30).reduced (2));
    presetBox.setBounds (top.removeFromRight (230).reduced (2));
    prev.setBounds (top.removeFromRight (30).reduced (2));
    modelBox.setBounds (top.removeFromRight (190).reduced (2));
    r.removeFromTop (6);
    fileLabel.setBounds (r.removeFromTop (14));
    r.removeFromRight (18);
    wave.setBounds (r.removeFromTop (150)); r.removeFromTop (6);
    grid.setBounds (r.removeFromTop (74)); r.removeFromTop (6);
    auto tools = r.removeFromTop (26);
    for (auto* b : { &genOriginal, &genShuffle, &genRandom, &genRoll, &genClear }) b->setBounds (tools.removeFromLeft (84).reduced (2));
    r.removeFromTop (6);

    // three panels in a row
    const int w = r.getWidth();
    panelColour = r.removeFromLeft (w * 40 / 100); r.removeFromLeft (8);
    panelPlay = r.removeFromLeft ((w - 16) * 28 / 100); r.removeFromLeft (8);
    panelSeq = r;
    auto place = [] (juce::Rectangle<int> area, std::initializer_list<Knob*> ks, int cols)
    {
        const int cw = area.getWidth() / cols, ch = area.getHeight() / (((int) ks.size() + cols - 1) / cols);
        int i = 0;
        for (auto* k : ks)
        {
            juce::Rectangle<int> c (area.getX() + (i % cols) * cw, area.getY() + (i / cols) * ch, cw, ch);
            k->name.setBounds (c.removeFromTop (14)); k->s.setBounds (c); ++i;
        }
    };
    auto pc = panelColour.reduced (8).withTrimmedTop (14);
    auto pcBottom = pc.removeFromBottom (28);
    place (pc, { &bits, &rate, &filter, &drive, &noise, &alias, &mix }, 4);
    compand.setBounds (pcBottom.removeFromLeft (110));
    auto pp = panelPlay.reduced (8).withTrimmedTop (14);
    auto ppBottom = pp.removeFromBottom (28);
    place (pp, { &tune, &length, &decay, &gain, &velocity, &srcBpm }, 3);
    {
        const int bw = ppBottom.getWidth() / 3;
        fit.setBounds (ppBottom.removeFromLeft (bw)); choke.setBounds (ppBottom.removeFromLeft (bw)); gate.setBounds (ppBottom);
    }
    auto ps = panelSeq.reduced (8).withTrimmedTop (14);
    {
        auto row = ps.removeFromTop (26);
        sliceModeBox.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (2)); divBox.setBounds (row.reduced (2));
        auto row2 = ps.removeFromTop (26);
        runBox.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (2)); gridBox.setBounds (row2.reduced (2));
    }
    place (ps, { &sens, &swing, &steps, &freeTempo }, 4);
}
