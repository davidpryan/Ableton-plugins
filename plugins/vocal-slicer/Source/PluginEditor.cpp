#include "PluginEditor.h"

static const juce::Colour bg1 (0xff12101f), bg2 (0xff231a3d), accent (0xff7de0ff), accent2 (0xffc77dff), warm (0xffffb86b);

// ================================================================================================
VsLookAndFeel::VsLookAndFeel()
{
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2350));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c1637));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a3d80));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1c1637));
    setColour (juce::Slider::textBoxTextColourId, accent);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2b2350));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
}

void VsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.12f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setGradientFill (juce::ColourGradient (accent, cx - r, cy, accent2, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2f5e), cx, cy - ir, juce::Colour (0xff17122b), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void VsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6.f);
    g.setColour (on ? accent : juce::Colours::grey); g.drawRoundedRectangle (r, 6.f, 1.2f);
    g.setColour (on ? juce::Colours::white : juce::Colours::lightgrey);
    g.setFont (juce::FontOptions (juce::jmax (10.f, r.getHeight() * 0.46f))); g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void VsLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = (float) y + (float) h * 0.5f, th = 4.f;
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRoundedRectangle ((float) x, cy - th * 0.5f, (float) w, th, 2.f);
    g.setColour (accent.withAlpha (0.8f)); g.fillRoundedRectangle ((float) x, cy - th * 0.5f, pos - (float) x, th, 2.f);
    g.setColour (juce::Colours::white); g.fillEllipse (pos - 6.f, cy - 6.f, 12.f, 12.f);
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (pos - 7.f, cy - 7.f, 14.f, 14.f, 1.f); }
}

// ================================================================================================
WaveformView::WaveformView (VocalSlicerProcessor& p) : proc (p)
{
    setTooltip ("Click a slice to select and hear it. Drag a marker to move it. Double-click to add a marker, or double-click a marker to remove it. "
                "Mouse wheel zooms, Shift+wheel scrolls. Drop an audio file here to load it.");
    refresh();
}

void WaveformView::refresh()
{
    auto m = proc.getModel();
    const bool newAudio = ! model || ! m || model->audio != m->audio;
    model = m;
    if (newAudio) fit();
    cacheValid = false; repaint();
}

void WaveformView::fit()
{
    viewStart = 0; viewLen = model && model->audio ? std::max (1, model->audio->size()) : 1;
    cacheValid = false; repaint();
}

int WaveformView::xOf (double s) const { return juce::roundToInt ((s - viewStart) / viewLen * getWidth()); }
double WaveformView::sampleAt (int x) const { return viewStart + (double) x / std::max (1, getWidth()) * viewLen; }

int WaveformView::markerNear (int x) const
{
    if (! model) return -1;
    int best = -1, bd = 7;
    for (size_t i = 0; i < model->slices.size(); ++i)
    {
        const int d = std::abs (xOf (model->slices[i].start) - x);
        if (d < bd) { bd = d; best = (int) i; }
    }
    return best;
}

int WaveformView::sliceAt (double s) const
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
    if (! model || ! model->audio) { cacheValid = true; return; }
    const auto& d = *model->audio;
    const float mid = h * 0.5f, amp = h * 0.46f;
    // slice tint
    for (size_t i = 0; i < model->slices.size(); ++i)
    {
        const int x0 = xOf (model->slices[i].start), x1 = xOf (model->slices[i].end);
        g.setColour ((i % 2 ? accent2 : accent).withAlpha (0.07f));
        g.fillRect (juce::Rectangle<int> (x0, 0, std::max (1, x1 - x0), h));
    }
    const double spp = viewLen / w;
    std::vector<float> top ((size_t) w), bot ((size_t) w);
    for (int x = 0; x < w; ++x)
    {
        const int a = std::max (0, (int) (viewStart + x * spp)), b = std::min (d.size(), std::max (a + 1, (int) (viewStart + (x + 1) * spp)));
        float mn = 0.f, mx = 0.f;
        if (a < d.size()) { mn = mx = d.mono[(size_t) a]; for (int i = a; i < b; ++i) { mn = std::min (mn, d.mono[(size_t) i]); mx = std::max (mx, d.mono[(size_t) i]); } }
        top[(size_t) x] = mid - mx * amp; bot[(size_t) x] = mid - mn * amp;
    }
    for (int x = 0; x < w; ++x)
    {
        g.setColour (juce::Colour::fromHSV (0.52f + 0.17f * (float) x / (float) w, 0.55f, 1.f, 0.92f));
        g.fillRect ((float) x, top[(size_t) x], 1.f, std::max (1.f, bot[(size_t) x] - top[(size_t) x]));
    }
    cacheValid = true;
}

void WaveformView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0d0a1a)); g.fillRoundedRectangle (b, 8.f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (0.f, b.getCentreY(), b.getWidth(), b.getCentreY());
    if (! cacheValid || cache.getWidth() != getWidth() || cache.getHeight() != getHeight()) rebuildCache();
    g.setOpacity (1.0f);   // drawImageAt honours the current colour's alpha
    g.drawImageAt (cache, 0, 0);
    if (model && model->audio)
    {
        const int sel = proc.getSelectedSlice();
        g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        for (size_t i = 0; i < model->slices.size(); ++i)
        {
            const auto& s = model->slices[i];
            const int x0 = xOf (s.start), x1 = xOf (s.end);
            if (x1 < 0 || x0 > getWidth()) continue;
            if ((int) i == sel)
            {
                g.setColour (warm.withAlpha (0.16f)); g.fillRect (juce::Rectangle<int> (x0, 0, std::max (1, x1 - x0), getHeight()));
                g.setColour (warm.withAlpha (0.8f)); g.drawRect (juce::Rectangle<int> (x0, 0, std::max (1, x1 - x0), getHeight()), 1);
            }
            g.setColour ((int) i == sel ? warm : juce::Colours::white.withAlpha (0.55f));
            g.drawLine ((float) x0, 0.f, (float) x0, (float) getHeight(), (int) i == hoverMarker ? 2.f : 1.f);
            juce::Path tri; tri.addTriangle ((float) x0, 0.f, (float) x0 + 9.f, 0.f, (float) x0, 9.f); g.fillPath (tri);
            if (x1 - x0 > 16) g.drawText (juce::String ((int) i + 1), x0 + 3, getHeight() - 16, 24, 14, juce::Justification::left);
        }
        const int ps = proc.playSlice.load(); const double pp = proc.playPos.load();
        if (ps >= 0 && pp >= 0.0)
        {
            const int px = xOf (pp);
            g.setColour (juce::Colours::white); g.drawLine ((float) px, 0.f, (float) px, (float) getHeight(), 1.5f);
        }
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (16.f);
        g.drawText ("Drop a vocal sample here, or press Load...", getLocalBounds(), juce::Justification::centred);
    }
    if (dropHighlight) { g.setColour (accent.withAlpha (0.25f)); g.fillRoundedRectangle (b, 8.f); g.setColour (accent); g.drawRoundedRectangle (b.reduced (1.f), 8.f, 2.f); }
}

int WaveformView::auditionNote (int slice) const
{
    return proc.apvts.getRawParameterValue ("mode")->load() > 0.5f ? juce::roundToInt (proc.apvts.getRawParameterValue ("root")->load())
                                                                      : vs::kSliceBaseNote + slice;
}

void WaveformView::stopAudition()
{
    if (heldNote >= 0) { proc.keyState.noteOff (1, heldNote, 0.f); heldNote = -1; }
}

void WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (! model || ! model->audio) return;
    if (e.mods.isPopupMenu())
    {
        const int near = markerNear (e.x), at = sliceAt (sampleAt (e.x)), px = e.x;
        juce::PopupMenu m;
        m.addItem (1, "Add marker here");
        m.addItem (2, "Remove marker", near > 0);
        m.addItem (3, "Set root note from this slice's pitch", at >= 0 && proc.getSlicePitchHz (at) > 0.f);
        m.addItem (4, "Zoom to fit");
        m.showMenuAsync ({}, [this, near, at, px] (int r)
        {
            if (r == 1) proc.addMarker ((int) sampleAt (px));
            else if (r == 2) proc.removeMarker (near);
            else if (r == 3) { proc.setSelectedSlice (at); proc.setRootFromSlice (at); }
            else if (r == 4) fit();
        });
        return;
    }
    dragMarker = markerNear (e.x);
    if (dragMarker >= 0) { proc.setSelectedSlice (dragMarker); return; }
    const int at = sliceAt (sampleAt (e.x));
    if (at >= 0)
    {
        proc.setSelectedSlice (at);
        stopAudition();
        heldNote = auditionNote (at);
        proc.keyState.noteOn (1, heldNote, 0.8f);
    }
}

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMarker >= 0 && model) proc.moveMarker (dragMarker, (int) sampleAt (e.x));
}

void WaveformView::mouseUp (const juce::MouseEvent&) { dragMarker = -1; stopAudition(); }

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    const int m = markerNear (e.x);
    if (m != hoverMarker) { hoverMarker = m; repaint(); }
    setMouseCursor (m >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! model || ! model->audio) return;
    stopAudition();
    const int m = markerNear (e.x);
    if (m > 0) proc.removeMarker (m);
    else if (m < 0) proc.addMarker ((int) sampleAt (e.x));
}

void WaveformView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! model || ! model->audio) return;
    const double n = model->audio->size();
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        viewStart += (std::abs (w.deltaX) > 0 ? w.deltaX : w.deltaY) * viewLen * -0.25;
    else
    {
        const double anchor = sampleAt (e.x), f = std::pow (0.75, (double) w.deltaY * 4.0);
        viewLen = std::max (256.0, std::min (n, viewLen * f));
        viewStart = anchor - (double) e.x / std::max (1, getWidth()) * viewLen;
    }
    viewStart = std::max (0.0, std::min (n - viewLen, viewStart));
    cacheValid = false; repaint();
}

// ================================================================================================
void DragMidiButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged || e.getDistanceFromDragStart() < 6) return;
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Vocal Slicer");
    dir.createDirectory();
    auto name = juce::File::createLegalFileName (proc.getSampleName());
    auto f = dir.getChildFile ((name.isEmpty() ? juce::String ("Vocal Slicer") : name) + " slices.mid");
    if (! proc.writeSliceMidiFile (f)) return;
    dragged = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

// ================================================================================================
void VocalSlicerEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setTooltip (tip);
    auto* par = proc.apvts.getParameter (id);
    k.s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
    k.s.onValueChange = [&k, par] { k.value.setText (par->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, accent);
    k.name.setInterceptsMouseClicks (false, false); k.value.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.value.setText (par->getCurrentValueAsText(), juce::dontSendNotification);
}

VocalSlicerEditor::VocalSlicerEditor (VocalSlicerProcessor& p)
    : AudioProcessorEditor (&p), proc (p), wave (p), dragMidi (p),
      keys (p.keyState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (wave);

    addKnob (tune, "tune", "TUNE", "Transposes the playback in semitones. Formant lock keeps the voice natural.");
    addKnob (fine, "fine", "FINE", "Fine tuning in cents.");
    addKnob (formant, "formant", "FORMANT", "Moves the vocal character without changing pitch (formant lock on). Up = smaller and brighter, down = bigger and darker.");
    addKnob (gain, "gain", "GAIN", "Output level.");
    addKnob (velocity, "velocity", "VELOCITY", "How much MIDI velocity changes the level.");
    addKnob (glide, "glide", "GLIDE", "Portamento time between notes in Mono mode (Chromatic play mode).");
    addKnob (attack, "attack", "ATTACK", "Time to fade in each note.");
    addKnob (decay, "decay", "DECAY", "Time to fall to the sustain level.");
    addKnob (sustain, "sustain", "SUSTAIN", "Level held while the key is down.");
    addKnob (release, "release", "RELEASE", "Fade-out time after the key is released (Gate mode).");
    addKnob (root, "root", "ROOT NOTE", "The key that plays the slice at its original pitch in Chromatic mode.");

    auto tog = [this] (juce::ToggleButton& b, const char* id, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& a, const char* tip)
    { b.setTooltip (tip); addAndMakeVisible (b); a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b); };
    tog (lock, "lock", lockA, "On: pitch changes keep the voice natural (formant-preserving). Off: tape-style varispeed, where pitch, formants and duration move together.");
    tog (mono, "mono", monoA, "One note at a time. In Chromatic mode, overlapping notes glide.");
    tog (reverse, "reverse", reverseA, "Play slices backwards.");
    tog (oneshot, "oneshot", oneshotA, "On: each slice plays to its end, key release is ignored. Off: Gate mode, the note stops when you let go.");

    modeBox.addItemList ({ "Slice (keys C1 up = slices)", "Chromatic (selected slice on all keys)" }, 1);
    modeBox.setTooltip ("Slice: each key from C1 upwards plays one slice. Chromatic: the selected slice is played across the keyboard.");
    addAndMakeVisible (modeBox); modeA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);

    sliceModeBox.addItemList ({ "Transient", "Beat", "Manual" }, 1);
    sliceModeBox.setTooltip ("How slices are found. Transient follows the onsets in the audio. Beat divides the sample evenly. Manual keeps your own markers.");
    addAndMakeVisible (sliceModeBox); sliceModeA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "slicemode", sliceModeBox);
    divBox.addItemList ({ "2", "4", "8", "16", "32", "64" }, 1);
    divBox.setTooltip ("Number of equal slices in Beat mode.");
    addAndMakeVisible (divBox); divA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "div", divBox);
    sens.setSliderStyle (juce::Slider::LinearHorizontal); sens.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    sens.setTooltip ("Transient mode: higher finds more, smaller slices.");
    addAndMakeVisible (sens); sensA = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "sens", sens);
    sens.onValueChange = [this] { if (proc.apvts.getRawParameterValue ("slicemode")->load() < 0.5f) proc.autoSlice(); };
    sliceModeBox.onChange = [this] { if (sliceModeBox.getSelectedItemIndex() != 2) proc.autoSlice(); };
    divBox.onChange = [this] { if (sliceModeBox.getSelectedItemIndex() == 1) proc.autoSlice(); };

    auto lab = [this] (juce::Label& l, const juce::String& t, juce::Justification j = juce::Justification::centredRight)
    { l.setText (t, juce::dontSendNotification); l.setJustificationType (j); l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f)); addAndMakeVisible (l); };
    lab (sensLabel, "Sensitivity"); lab (divLabel, "Divisions"); lab (modeLabel, "Play mode", juce::Justification::centredLeft);
    lab (fileLabel, "", juce::Justification::centredLeft); lab (sliceInfo, "", juce::Justification::centredLeft);
    lab (lStart, "Start"); lab (lEnd, "End"); lab (lFadeIn, "Fade in"); lab (lFadeOut, "Fade out");
    fileLabel.setColour (juce::Label::textColourId, accent); sliceInfo.setColour (juce::Label::textColourId, warm);

    for (auto* s : { &sStart, &sEnd, &sFadeIn, &sFadeOut })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
        addAndMakeVisible (*s);
    }
    sStart.setTooltip ("Start of the selected slice."); sEnd.setTooltip ("End of the selected slice.");
    sFadeIn.setTooltip ("Fade-in at the start of the slice, in milliseconds. Removes clicks."); sFadeOut.setTooltip ("Fade-out at the end of the slice, in milliseconds.");
    sFadeIn.setRange (0.0, 100.0, 0.1); sFadeOut.setRange (0.0, 200.0, 0.1);
    sFadeIn.setTextValueSuffix (" ms"); sFadeOut.setTextValueSuffix (" ms");
    sFadeIn.setSkewFactorFromMidPoint (10.0); sFadeOut.setSkewFactorFromMidPoint (20.0);
    sStart.onValueChange = [this] { if (! updatingSlice) editSelected ([this] (vs::Slice& s) { s.start = (int) (sStart.getValue() * proc.getModel()->audio->sr); }); };
    sEnd.onValueChange = [this] { if (! updatingSlice) editSelected ([this] (vs::Slice& s) { s.end = (int) (sEnd.getValue() * proc.getModel()->audio->sr); }); };
    sFadeIn.onValueChange = [this] { if (! updatingSlice) editSelected ([this] (vs::Slice& s) { s.fadeInMs = (float) sFadeIn.getValue(); }); };
    sFadeOut.onValueChange = [this] { if (! updatingSlice) editSelected ([this] (vs::Slice& s) { s.fadeOutMs = (float) sFadeOut.getValue(); }); };
    for (auto* s : { &sStart, &sEnd })
    {
        s->setTextValueSuffix (" s");
        s->textFromValueFunction = [] (double v) { return juce::String (v, 3); };
    }

    load.setTooltip ("Load a WAV, AIFF, FLAC, OGG or MP3 file. The sample is saved inside your Live set."); load.onClick = [this] { chooseFile(); };
    slice.setTooltip ("Slice again with the current mode and settings."); slice.onClick = [this] { applySlicing(); };
    fitBtn.setTooltip ("Show the whole sample."); fitBtn.onClick = [this] { wave.fit(); };
    rootFromSlice.setTooltip ("Detects the pitch of the selected slice and sets the root note, so the slice sounds at its own pitch on that key.");
    rootFromSlice.onClick = [this] { proc.setRootFromSlice (proc.getSelectedSlice()); };
    dragMidi.setTooltip ("Drag this into a MIDI track: it creates a clip that plays the slices in their original order and timing (at the host tempo).");
    for (auto* b : { &load, &slice, &fitBtn, &rootFromSlice }) addAndMakeVisible (*b);
    addAndMakeVisible (dragMidi);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
    };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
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

    keys.setAvailableRange (24, 108); keys.setLowestVisibleKey (36); keys.setKeyWidth (16.f);
    keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent.withAlpha (0.6f));
    keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha (0.25f));
    addAndMakeVisible (keys);

    help.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset. Right-click the waveform for more options.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (645, 465, 1720, 1240);
    getConstrainer()->setFixedAspectRatio (860.0 / 620.0);
    setSize (860, 620);
    proc.addChangeListener (this);
    refreshSliceControls();
    startTimerHz (30);
}

VocalSlicerEditor::~VocalSlicerEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void VocalSlicerEditor::timerCallback()
{
    wave.repaint();
}

void VocalSlicerEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    wave.refresh();
    refreshSliceControls();
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void VocalSlicerEditor::refreshSliceControls()
{
    auto m = proc.getModel();
    fileLabel.setText (m && m->audio ? juce::String (m->audio->name) + juce::String::formatted ("   %.2f s, %.1f kHz, %s", m->audio->size() / m->audio->sr, m->audio->sr / 1000.0, m->audio->numCh > 1 ? "stereo" : "mono") : "No sample", juce::dontSendNotification);
    const int sel = proc.getSelectedSlice();
    juce::ScopedValueSetter<bool> guard (updatingSlice, true);
    if (! m || ! m->audio || sel < 0 || sel >= (int) m->slices.size())
    {
        sliceInfo.setText ("", juce::dontSendNotification); return;
    }
    const auto& s = m->slices[(size_t) sel];
    const double dur = m->audio->size() / m->audio->sr, sr = m->audio->sr;
    sStart.setRange (0.0, dur, 0.0005); sEnd.setRange (0.0, dur, 0.0005);
    sStart.setValue (s.start / sr, juce::dontSendNotification); sEnd.setValue (s.end / sr, juce::dontSendNotification);
    sFadeIn.setValue (s.fadeInMs, juce::dontSendNotification); sFadeOut.setValue (s.fadeOutMs, juce::dontSendNotification);
    const float hz = proc.getSlicePitchHz (sel);
    juce::String info = "Slice " + juce::String (sel + 1) + " of " + juce::String ((int) m->slices.size()) + "   key " + vsNoteName (vs::kSliceBaseNote + sel)
                      + "   " + juce::String ((s.end - s.start) / sr, 2) + " s";
    if (hz > 0.f) info += "   pitch " + juce::String (hz, 1) + " Hz (" + vsNoteName (juce::roundToInt (69.f + 12.f * std::log2 (hz / 440.f))) + ")";
    sliceInfo.setText (info, juce::dontSendNotification);
}

void VocalSlicerEditor::editSelected (std::function<void (vs::Slice&)> fn)
{
    auto m = proc.getModel(); const int sel = proc.getSelectedSlice();
    if (! m || sel < 0 || sel >= (int) m->slices.size()) return;
    auto s = m->slices[(size_t) sel]; fn (s);
    proc.editSlice (sel, s);
}

void VocalSlicerEditor::applySlicing()
{
    if (sliceModeBox.getSelectedItemIndex() == 2)
    {   // Manual: re-run transient detection once as a starting point
        if (auto* p = proc.apvts.getParameter ("slicemode")) p->setValueNotifyingHost (0.f);
    }
    proc.autoSlice();
}

void VocalSlicerEditor::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a vocal sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult(); if (f.existsAsFile()) loadFile (f);
    });
}

void VocalSlicerEditor::loadFile (const juce::File& f)
{
    if (! proc.loadAudioFile (f))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Vocal Slicer", "Could not read that audio file.");
}

bool VocalSlicerEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) return true;
    return false;
}

void VocalSlicerEditor::filesDropped (const juce::StringArray& files, int, int)
{
    wave.dropHighlight = false; wave.repaint();
    for (auto& f : files) if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3")) { loadFile (juce::File (f)); break; }
}

void VocalSlicerEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = vsl::getFactoryPresets();
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu sub; juce::String subName;
    auto flush = [&] { if (sub.getNumItems() > 0) menu->addSubMenu (subName, sub); sub = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != all[i].category) { flush(); subName = all[i].category; }
        sub.addItem ((int) i + 1, all[i].name);
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void VocalSlicerEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void VocalSlicerEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 860.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("VOCAL SLICER", juce::roundToInt (16 * s), juce::roundToInt (8 * s), juce::roundToInt (260 * s), juce::roundToInt (32 * s), juce::Justification::left);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRoundedRectangle (14 * s, 352 * s, 560 * s, 162 * s, 8 * s);
    g.fillRoundedRectangle (586 * s, 352 * s, 260 * s, 162 * s, 8 * s);
}

void VocalSlicerEditor::resized()
{
    const float s = getWidth() / 860.f;
    auto R = [s] (float x, float y, float w, float h) { return juce::Rectangle<int> (juce::roundToInt (x * s), juce::roundToInt (y * s), juce::roundToInt (w * s), juce::roundToInt (h * s)); };
    auto font = [s] (float h, bool bold = false) { return juce::FontOptions (h * s, bold ? juce::Font::bold : juce::Font::plain); };

    // header
    save.setBounds (R (780, 10, 66, 28)); next.setBounds (R (746, 10, 30, 28)); prev.setBounds (R (712, 10, 30, 28));
    presetBox.setBounds (R (500, 10, 208, 28));
    fileLabel.setBounds (R (200, 10, 296, 28)); fileLabel.setFont (font (13));
    wave.setBounds (R (14, 48, 832, 196));

    // toolbar
    load.setBounds (R (14, 250, 70, 28)); slice.setBounds (R (88, 250, 56, 28)); fitBtn.setBounds (R (148, 250, 40, 28));
    sliceModeBox.setBounds (R (198, 250, 96, 28));
    sensLabel.setBounds (R (298, 250, 70, 28)); sensLabel.setFont (font (12)); sens.setBounds (R (370, 250, 90, 28));
    divLabel.setBounds (R (462, 250, 62, 28)); divLabel.setFont (font (12)); divBox.setBounds (R (526, 250, 50, 28));
    rootFromSlice.setBounds (R (588, 250, 130, 28)); dragMidi.setBounds (R (724, 250, 122, 28));

    // slice editor
    sliceInfo.setBounds (R (14, 282, 560, 20)); sliceInfo.setFont (font (13, true));
    auto row = [&] (juce::Label& l, juce::Slider& sl, float x, float y)
    {
        l.setBounds (R (x, y, 52, 22)); l.setFont (font (12));
        sl.setBounds (R (x + 54, y, 224, 22));
        sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::roundToInt (64 * s), juce::roundToInt (20 * s));
    };
    row (lStart, sStart, 14, 304); row (lEnd, sEnd, 296, 304);
    row (lFadeIn, sFadeIn, 14, 328); row (lFadeOut, sFadeOut, 296, 328);
    modeLabel.setBounds (R (594, 282, 120, 20)); modeLabel.setFont (font (12));
    modeBox.setBounds (R (594, 304, 244, 28));

    // knob panel
    auto place = [&] (Knob& k, float x, float y)
    {
        auto r = R (x, y, 100, 78);
        k.name.setBounds (r.removeFromTop (juce::roundToInt (15 * s))); k.value.setBounds (r.removeFromBottom (juce::roundToInt (15 * s))); k.s.setBounds (r);
        k.name.setFont (font (11, true)); k.value.setFont (font (11));
    };
    place (tune, 20, 356); place (fine, 128, 356); place (formant, 236, 356); place (gain, 344, 356); place (velocity, 452, 356);
    place (attack, 20, 434); place (decay, 128, 434); place (sustain, 236, 434); place (release, 344, 434); place (glide, 452, 434);
    lock.setBounds (R (594, 362, 122, 28)); mono.setBounds (R (722, 362, 118, 28));
    reverse.setBounds (R (594, 396, 122, 28)); oneshot.setBounds (R (722, 396, 118, 28));
    place (root, 670, 434);

    keys.setBounds (R (14, 522, 832, 60)); keys.setKeyWidth (16.f * s);
    help.setBounds (R (14, 588, 832, 26)); help.setFont (font (12));
}
