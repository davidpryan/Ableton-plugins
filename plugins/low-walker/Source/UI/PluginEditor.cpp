#include "PluginEditor.h"
#include "../Presets.h"

namespace lwui {
namespace col {
const juce::Colour bg { 0xff0e1a1c }, panel { 0xff152629 }, line { 0xff2a4348 }, text { 0xffe8f1ee },
                   dim { 0xff86a39f }, on { 0xff38d6b4 }, off { 0xff5aa9f2 }, accent { 0xffff8a5c }, edit { 0xffffd166 };
}
namespace {
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

void setValue (LowWalkerProcessor& p, const juce::String& id, float v) {
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}
void gesture (LowWalkerProcessor& p, const juce::String& id, bool begin) {
    if (auto* prm = p.apvts.getParameter (id)) { if (begin) prm->beginChangeGesture(); else prm->endChangeGesture(); }
}
}

Look::Look() {
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, col::bg);
    setColour (juce::ComboBox::outlineColourId, col::line);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::dim);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::line);
    setColour (juce::TextButton::buttonColourId, col::line);
    setColour (juce::TextButton::buttonOnColourId, col::on);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::bg);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::on);
    setColour (juce::ToggleButton::tickDisabledColourId, col::dim);
    setColour (juce::TooltipWindow::backgroundColourId, col::bg);
    setColour (juce::TooltipWindow::textColourId, col::text);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) {
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) / 2.f;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const bool bipolar = s.getMinimum() < 0.0;
    const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength (0.0) : a0;
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r, r, 0.f, a0, a1, true);
    value.addCentredArc (c.x, c.y, r, r, 0.f, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (col::line);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::on);
    g.strokePath (value, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::text);
    g.drawLine ({ c.getPointOnCircumference (r * 0.25f, angle), c.getPointOnCircumference (r * 0.8f, angle) }, 2.5f);
}

Dial::Dial (const juce::String& cap, const juce::String& tip) : caption (cap) {
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 15);
    slider.setTooltip (tip);
    addAndMakeVisible (slider);
}
void Dial::bind (juce::AudioProcessorValueTreeState& s, const juce::String& id) {
    attachment.reset();
    if (auto* p = s.getParameter (id)) {
        attachment = std::make_unique<juce::SliderParameterAttachment> (*p, slider);
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.updateText();
    }
}
void Dial::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (13)); }
void Dial::paint (juce::Graphics& g) {
    g.setColour (col::dim);
    g.setFont (font (11.f, true));
    g.drawText (caption, getLocalBounds().removeFromTop (13), juce::Justification::centred);
}

// ---- step view ----
StepView::StepView (LowWalkerProcessor& p) : proc (p) {
    setTooltip ("Pitch bars: drag up or down (shift-drag paints one pitch across, ctrl/cmd-click returns to the root). "
                "Circles: click to switch a note on or off, drag up or down for velocity. Squares: tie or slide into the next note.");
}
juce::Rectangle<float> StepView::tieArea() const { return getLocalBounds().toFloat().reduced (8.f).removeFromBottom (18.f); }
juce::Rectangle<float> StepView::noteArea() const {
    auto a = getLocalBounds().toFloat().reduced (8.f);
    a.removeFromBottom (20.f);
    return a.removeFromBottom (46.f);
}
juce::Rectangle<float> StepView::pitchArea() const { return getLocalBounds().toFloat().reduced (8.f).withTrimmedBottom (70.f); }
int StepView::columnAt (float x, int n) const {
    const auto a = pitchArea();
    return juce::jlimit (0, n - 1, (int) ((x - a.getX()) / (a.getWidth() / (float) n)));
}

void StepView::paint (juce::Graphics& g) {
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    const int slot = proc.currentSlot();
    const auto s = proc.settingsFor (slot);
    const auto e = proc.editsFor (slot);
    const auto st = lw::resolve (s, e);
    const int n = juce::jlimit (lw::kMinSteps, lw::kMaxSteps, s.steps);
    const auto pa = pitchArea(), na = noteArea(), ta = tieArea();
    const float w = pa.getWidth() / (float) n;
    const float mid = pa.getCentreY(), unit = pa.getHeight() / 48.f;
    const int play = proc.playStep.load();

    for (int c = 0; c < n; ++c) {
        const float x = pa.getX() + c * w;
        if ((c / 4) % 2 == 0) { g.setColour (juce::Colours::white.withAlpha (0.025f)); g.fillRect (x, pa.getY(), w, ta.getBottom() - pa.getY()); }
        if (c == play) { g.setColour (col::text.withAlpha (0.14f)); g.fillRect (x, pa.getY(), w, ta.getBottom() - pa.getY()); }
    }
    g.setColour (col::line);
    for (int v : { -12, 12 }) g.drawHorizontalLine ((int) (mid - v * unit), pa.getX(), pa.getRight());
    g.setColour (col::dim);
    g.drawHorizontalLine ((int) mid, pa.getX(), pa.getRight());

    for (int c = 0; c < n; ++c) {
        const int src = (((c - s.shift) % n) + n) % n;
        const auto& step = st[(size_t) src];
        const float x = pa.getX() + c * w, cx = x + w / 2.f;
        const auto base = step.velocity > lw::kAccentThreshold ? col::accent : ((src & 1) != 0 ? col::off : col::on);
        const float alpha = step.on ? 1.f : 0.16f;
        const float y = mid - juce::jlimit (-24, 24, step.pitch) * unit;
        g.setColour (base.withAlpha (alpha * 0.45f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x + 1.5f, juce::jmin (y, mid), x + w - 1.5f, juce::jmax (y, mid)));
        g.setColour ((e.manualPitch ? col::edit : base).withAlpha (alpha));
        g.fillRoundedRectangle (x + 1.f, y - 3.f, w - 2.f, 6.f, 2.f);

        const float d = juce::jmin (w - 3.f, 15.f);
        const float ny = na.getBottom() - d / 2.f - (step.velocity / 127.f) * (na.getHeight() - d);
        juce::Rectangle<float> dot (cx - d / 2.f, ny - d / 2.f, d, d);
        if (step.on) {
            g.setColour (base);
            g.fillEllipse (dot);
            if (e.manualRhythm) { g.setColour (col::edit); g.drawEllipse (dot, 1.5f); }
        } else {
            g.setColour (col::line);
            g.drawEllipse (cx - d / 2.f, na.getBottom() - d, d, d, 1.2f);
        }
        const juce::Rectangle<float> sq (x + 2.f, ta.getY() + 4.f, w - 4.f, 10.f);
        g.setColour (step.tie && step.on ? col::edit : col::line);
        if (step.tie) g.fillRoundedRectangle (sq, 3.f); else g.drawRoundedRectangle (sq, 3.f, 1.f);
    }
    g.setColour (col::dim);
    g.setFont (font (10.f));
    g.drawText ("+12", pa.withHeight (12.f).withY (mid - 12 * unit - 12.f), juce::Justification::left);
    g.drawText ("-12", pa.withHeight (12.f).withY (mid + 12 * unit), juce::Justification::left);
}

void StepView::mouseDown (const juce::MouseEvent& e) {
    const auto p = e.position;
    zone = p.y >= tieArea().getY() ? Zone::tie : p.y >= noteArea().getY() ? Zone::note : Zone::pitch;
    apply (e, true);
}
void StepView::mouseDrag (const juce::MouseEvent& e) { apply (e, false); }

void StepView::apply (const juce::MouseEvent& ev, bool first) {
    const int slot = proc.currentSlot();
    const auto s = proc.settingsFor (slot);
    auto e = proc.editsFor (slot);
    const int n = juce::jlimit (lw::kMinSteps, lw::kMaxSteps, s.steps);
    const int column = columnAt (ev.position.x, n);
    const int src = (((column - s.shift) % n) + n) % n;
    const auto area = pitchArea();
    const float unit = area.getHeight() / 48.f;

    if (zone == Zone::pitch) {
        // a plain click that does not move should not freeze anything
        if (first) {
            startStep = src;
            startPitch = lw::resolve (s, e)[(size_t) src].pitch;
            if (! ev.mods.isCommandDown() && ! ev.mods.isCtrlDown()) return;
        }
        lw::freezePitch (s, e);
        if (ev.mods.isCommandDown() || ev.mods.isCtrlDown()) e.steps[(size_t) src].pitch = 0;
        else if (ev.mods.isShiftDown())
            e.steps[(size_t) src].pitch = juce::jlimit (-24, 24, juce::roundToInt ((area.getCentreY() - ev.position.y) / unit));
        else
            e.steps[(size_t) startStep].pitch = juce::jlimit (-24, 24, startPitch - juce::roundToInt (ev.getDistanceFromDragStartY() / unit));
    } else if (zone == Zone::note) {
        if (first) {
            startStep = src;
            const auto now = lw::resolve (s, e)[(size_t) src];
            startOn = now.on;
            startVelocity = now.velocity;
            lw::freezeRhythm (s, e);
            e.steps[(size_t) src].on = true;
        } else {
            if (std::abs (ev.getDistanceFromDragStartY()) < 3) return;
            lw::freezeRhythm (s, e);
            e.steps[(size_t) startStep].velocity = juce::jlimit (1, 127, startVelocity - ev.getDistanceFromDragStartY());
        }
        // a click (no drag) on a sounding note switches it off
        if (first && startOn) e.steps[(size_t) src].on = false;
        else e.steps[(size_t) startStep].on = true;
    } else if (zone == Zone::tie) {
        lw::freezeRhythm (s, e);
        if (first) tieValue = ! e.steps[(size_t) src].tie;
        e.steps[(size_t) src].tie = tieValue;
    } else return;

    proc.setEdits (slot, e);
    repaint();
}

// ---- groove pad ----
void GroovePad::paint (juce::Graphics& g) {
    const auto s = proc.settingsFor (proc.currentSlot());
    const auto a = pad();
    g.setColour (col::bg);
    g.fillRoundedRectangle (a, 6.f);
    g.setColour (col::line);
    for (int i = 1; i < 8; ++i) {
        g.drawVerticalLine ((int) (a.getX() + a.getWidth() * i / 8.f), a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * i / 8.f), a.getX(), a.getRight());
    }
    const float x = a.getX() + a.getWidth() * (s.onGroove + 0.5f) / 64.f;
    const float y = a.getBottom() - a.getHeight() * (s.offGroove + 0.5f) / 64.f;
    g.setColour (col::on.withAlpha (0.6f));  g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
    g.setColour (col::off.withAlpha (0.6f)); g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
    g.setColour (col::text);
    g.fillEllipse (x - 6.f, y - 6.f, 12.f, 12.f);

    // the two chosen source rhythms
    auto strips = getLocalBounds().toFloat().removeFromBottom (30.f).reduced (2.f, 0.f);
    for (int off = 0; off < 2; ++off) {
        auto row = strips.removeFromTop (14.f);
        for (int i = 0; i < 16; ++i) {
            const bool hit = lw::grooveHit (off != 0, off ? s.offBank : s.onBank, off ? s.offGroove : s.onGroove, i);
            g.setColour (hit ? (off ? col::off : col::on) : col::line);
            g.fillRoundedRectangle (row.getX() + i * row.getWidth() / 16.f + 1.f, row.getY() + 2.f, row.getWidth() / 16.f - 2.f, 9.f, 2.f);
        }
    }
}
void GroovePad::mouseDown (const juce::MouseEvent& e) {
    draggingSlot = proc.currentSlot();
    gesture (proc, ids::slotId (draggingSlot, ids::OnGroove), true);
    gesture (proc, ids::slotId (draggingSlot, ids::OffGroove), true);
    set (e);
}
void GroovePad::mouseDrag (const juce::MouseEvent& e) { set (e); }
void GroovePad::mouseUp (const juce::MouseEvent&) {
    if (draggingSlot < 0) return;
    gesture (proc, ids::slotId (draggingSlot, ids::OnGroove), false);
    gesture (proc, ids::slotId (draggingSlot, ids::OffGroove), false);
    draggingSlot = -1;
}
void GroovePad::set (const juce::MouseEvent& e) {
    if (draggingSlot < 0) return;
    const auto a = pad();
    setValue (proc, ids::slotId (draggingSlot, ids::OnGroove), (float) juce::jlimit (0, 63, (int) ((e.position.x - a.getX()) / a.getWidth() * 64.f)));
    setValue (proc, ids::slotId (draggingSlot, ids::OffGroove), (float) juce::jlimit (0, 63, (int) ((a.getBottom() - e.position.y) / a.getHeight() * 64.f)));
    repaint();
}

void DragMidi::mouseDrag (const juce::MouseEvent& e) {
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ proc.createMidiExportFile().getFullPathName() }, false, this);
}
} // namespace lwui

// ---- editor ----
namespace col = lwui::col;

LowWalkerEditor::LowWalkerEditor (LowWalkerProcessor& p)
    : AudioProcessorEditor (p), proc (p), dragMidi (p), stepView (p), pad (p),
      root ("ROOT", "The note the line is built on. Notes you play override it while Follow pitch is on."),
      steps ("STEPS", "Pattern length, 16 to 64 steps."),
      shuffle ("SHUFFLE", "Delays every second step. 50% is straight."),
      shift ("SHIFT", "Rotates the whole line earlier or later."),
      onVel ("ON VEL", "Loudness of on-beat notes. 0 removes them."),
      offVel ("OFF VEL", "Loudness of off-beat notes. 0 removes them."),
      onLen ("ON LENGTH", "Length of on-beat notes, in steps. Long notes overlap into ties and slides."),
      offLen ("OFF LENGTH", "Length of off-beat notes, in steps."),
      onVary ("ON BEATS", "How the variation shape changes on-beat notes: right adds, left removes."),
      offVary ("OFF BEATS", "How the variation shape changes off-beat notes: right adds, left removes."),
      range ("RANGE", "Squeezes or stretches the intervals around the root."),
      minor ("MINOR", "How dark the line leans. 0 major, 1 minor 7th, 2 minor 3rd, 3 minor 6th, 4 minor 2nd."),
      line ("LINE", "Which melodic line. Every number is a different one."),
      movement ("MOVEMENT", "How often the line leaves the root."),
      slide ("SLIDES", "Chance a note slides into the next one."),
      accent ("ACCENTS", "Chance of an accented note (velocity above 110)."),
      octave ("OCTAVE", "Shifts every pattern by octaves."),
      velAdj ("VEL ADJ", "Raises or lowers all velocities."),
      lenAdj ("LEN ADJ", "Lengthens or shortens all notes."),
      channel ("CHANNEL", "MIDI output channel."),
      synthVol ("SYNTH VOL", "Preview synth level."),
      synthTone ("TONE", "Preview synth filter.")
{
    setLookAndFeel (&look);
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &presetBox, &modeBox, &rateBox, &shapeBox, &onBankBox, &offBankBox, &prevBtn, &nextBtn, &runBtn, &saveBtn, &loadBtn,
             &diceBtn, &copyBtn, &clearBtn, &manualRhythm, &manualPitch, &followPitch, &followVel, &matchChord, &followOct,
             &midiOut, &synthOn, &dragMidi, &stepView, &pad, &root, &steps, &shuffle, &shift, &onVel, &offVel, &onLen, &offLen,
             &onVary, &offVary, &range, &minor, &line, &movement, &slide, &accent, &octave, &velAdj, &lenAdj, &channel,
             &synthVol, &synthTone })
        addAndMakeVisible (c);

    for (int i = 0; i < lw::numPresets(); ++i) presetBox.addItem (lw::presetName (i), i + 1);
    presetBox.setSelectedId (proc.currentPreset.load() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.loadPreset (presetBox.getSelectedId() - 1); };
    auto step = [this] (int d) { presetBox.setSelectedId ((proc.currentPreset.load() + d + lw::numPresets()) % lw::numPresets() + 1); };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };

    runBtn.setClickingTogglesState (true);
    runBtn.setToggleState (proc.audition.load(), juce::dontSendNotification);
    runBtn.setTooltip ("Play the pattern without the transport or a key.");
    runBtn.onClick = [this] { proc.audition = runBtn.getToggleState(); };
    saveBtn.onClick = [this] { chooseFile (true); };
    loadBtn.onClick = [this] { chooseFile (false); };
    dragMidi.setTooltip ("Drag from here onto a MIDI track to make a clip of the current pattern.");

    for (int i = 0; i < lw::kNumSlots; ++i) {
        auto& b = slotBtns[(size_t) i];
        b.setButtonText (juce::String (i + 1));
        b.onClick = [this, i] { { auto* prm = proc.apvts.getParameter (ids::slot);
                                  prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i + 1)); prm->endChangeGesture(); } };
        addAndMakeVisible (b);
    }
    diceBtn.setTooltip ("New rhythm, variation and melody for this pattern. Root, steps, rate, shuffle and shift stay.");
    diceBtn.onClick = [this] { proc.randomise (proc.currentSlot()); };
    clearBtn.onClick = [this] { proc.clearPattern (proc.currentSlot()); };
    copyBtn.onClick = [this] {
        juce::PopupMenu m;
        const int from = proc.currentSlot();
        for (int i = 0; i < lw::kNumSlots; ++i) m.addItem (i + 1, "Pattern " + juce::String (i + 1), i != from);
        // taken here: MSVC mistakes `this` in a nested lambda's init-capture for the outer closure
        juce::Component::SafePointer<LowWalkerEditor> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (copyBtn),
                         [safe, from] (int r) {
                             if (safe != nullptr && r > 0) safe->proc.copyPattern (from, r - 1); });
    };

    auto hold = [this] (juce::TextButton& b, bool rhythm) {
        b.setTooltip (rhythm ? "Keep the rhythm as it is now so the generator no longer changes it. Turning this off drops your rhythm edits."
                             : "Keep the pitches as they are now so the generator no longer changes them. Turning this off drops your pitch edits.");
        b.onClick = [this, rhythm] {
            const int slot = proc.currentSlot();
            auto e = proc.editsFor (slot);
            bool& flag = rhythm ? e.manualRhythm : e.manualPitch;
            if (flag) flag = false;
            else if (rhythm) lw::freezeRhythm (proc.settingsFor (slot), e);
            else lw::freezePitch (proc.settingsFor (slot), e);
            proc.setEdits (slot, e);
        };
    };
    hold (manualRhythm, true);
    hold (manualPitch, false);

    auto& s = proc.apvts;
    const std::pair<juce::ToggleButton*, const char*> toggles[] = {
        { &followPitch, ids::followPitch }, { &followVel, ids::followVel }, { &matchChord, ids::matchChord },
        { &followOct, ids::followOct }, { &midiOut, ids::midiOut }, { &synthOn, ids::synthOn } };
    for (auto& t : toggles)
        buttonAttachments.push_back (std::make_unique<juce::ButtonParameterAttachment> (*s.getParameter (t.second), *t.first));
    followPitch.setTooltip ("Move the line to the root of the note or chord you play.");
    followVel.setTooltip ("Play harder for a louder line.");
    matchChord.setTooltip ("When you hold a minor chord, the line leans at least to a minor 3rd.");
    followOct.setTooltip ("Use the octave you play in, instead of staying near the pattern's root.");

    modeBox.addItemList ({ "Seq: with transport", "Seq + Key: transport and a key", "Key: while a key is held" }, 1);
    modeAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter (ids::mode), modeBox);

    octave.bind (s, ids::octave); velAdj.bind (s, ids::velAdjust); lenAdj.bind (s, ids::lenAdjust);
    channel.bind (s, ids::outChannel); synthVol.bind (s, ids::synthVol); synthTone.bind (s, ids::synthTone);

    for (int i = 0; i < lw::kNumRates; ++i) rateBox.addItem (lw::rateName (i), i + 1);
    for (int i = 0; i < lw::kNumShapes; ++i) shapeBox.addItem (lw::shapeName (i), i + 1);
    onBankBox.addItemList ({ "On-beat bank A", "On-beat bank B" }, 1);
    offBankBox.addItemList ({ "Off-beat bank A", "Off-beat bank B" }, 1);
    shapeBox.setTooltip ("The shape of the variation across the pattern, and how many times it repeats.");
    rateBox.setTooltip ("Step length.");
    pad.setTooltip ("Across picks the on-beat rhythm, up picks the off-beat rhythm. Further is busier.");

    sendLookAndFeelChange();
    bindSlot (proc.currentSlot());
    setSize (1060, 700);
    startTimerHz (30);
}

LowWalkerEditor::~LowWalkerEditor() { setLookAndFeel (nullptr); }

void LowWalkerEditor::bindSlot (int slot) {
    boundSlot = slot;
    auto& s = proc.apvts;
    const std::pair<lwui::Dial*, ids::Field> dials[] = {
        { &root, ids::Root }, { &steps, ids::Steps }, { &shuffle, ids::Shuffle }, { &shift, ids::Shift },
        { &onVel, ids::OnVel }, { &offVel, ids::OffVel }, { &onLen, ids::OnLen }, { &offLen, ids::OffLen },
        { &onVary, ids::OnVary }, { &offVary, ids::OffVary }, { &range, ids::Range }, { &minor, ids::Minor },
        { &line, ids::Line }, { &movement, ids::Movement }, { &slide, ids::Slide }, { &accent, ids::Accent } };
    for (auto& d : dials) d.first->bind (s, ids::slotId (slot, d.second));
    auto combo = [&] (std::unique_ptr<juce::ComboBoxParameterAttachment>& a, juce::ComboBox& b, ids::Field f) {
        a.reset();
        a = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter (ids::slotId (slot, f)), b);
    };
    combo (rateAttach, rateBox, ids::Rate);
    combo (shapeAttach, shapeBox, ids::Shape);
    combo (onBankAttach, onBankBox, ids::OnBank);
    combo (offBankAttach, offBankBox, ids::OffBank);
    for (int i = 0; i < lw::kNumSlots; ++i) slotBtns[(size_t) i].setToggleState (i == slot, juce::dontSendNotification);
}

void LowWalkerEditor::timerCallback() {
    if (proc.currentSlot() != boundSlot) bindSlot (proc.currentSlot());
    const auto e = proc.editsFor (boundSlot);
    manualRhythm.setToggleState (e.manualRhythm, juce::dontSendNotification);
    manualPitch.setToggleState (e.manualPitch, juce::dontSendNotification);
    if (presetBox.getSelectedId() != proc.currentPreset.load() + 1)
        presetBox.setSelectedId (proc.currentPreset.load() + 1, juce::dontSendNotification);
    stepView.repaint();
    pad.repaint();
    repaint (0, 0, getWidth(), 92);
}

void LowWalkerEditor::chooseFile (bool save) {
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("LowWalker");
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (save ? "Save Low Walker preset" : "Load Low Walker preset", dir, "*.lowwalker");
    const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
                    | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                            : juce::FileBrowserComponent::openMode);
    chooser->launchAsync (chooserFlags, [this, save] (const juce::FileChooser& fc) {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        juce::MemoryBlock data;
        if (save) { proc.getStateInformation (data); f.withFileExtension ("lowwalker").replaceWithData (data.getData(), data.getSize()); }
        else if (f.loadFileAsData (data)) proc.setStateInformation (data.getData(), (int) data.getSize());
    });
}

void LowWalkerEditor::paint (juce::Graphics& g) {
    g.fillAll (col::bg);
    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (24.f, juce::Font::bold)));
    g.drawText ("LOW WALKER", 16, 10, 180, 30, juce::Justification::centredLeft);
    // what the line is following
    const int live = proc.liveRoot.load();
    const auto s = proc.settingsFor (proc.currentSlot());
    const auto perf = proc.livePerformance (s);
    const int shown = (perf.rootNote >= 0 ? perf.rootNote : s.root) + 12 * perf.octave;
    g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
    g.setColour (live >= 0 && perf.rootNote >= 0 ? col::edit : col::dim);
    g.drawText ("Root " + juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, shown), true, true, 3)
                    + (perf.minorFloor > 0 ? " minor" : ""), 940, 56, 110, 24, juce::Justification::centredRight);

    for (auto& p : panels) {
        g.setColour (col::panel);
        g.fillRoundedRectangle (p.second.toFloat(), 8.f);
        g.setColour (col::dim);
        g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (p.first, p.second.reduced (10, 5).removeFromTop (14), juce::Justification::centredLeft);
    }
}

void LowWalkerEditor::resized() {
    prevBtn.setBounds (210, 12, 28, 28);
    presetBox.setBounds (242, 12, 220, 28);
    nextBtn.setBounds (466, 12, 28, 28);
    saveBtn.setBounds (504, 12, 56, 28);
    loadBtn.setBounds (564, 12, 56, 28);
    runBtn.setBounds (650, 12, 70, 28);
    dragMidi.setBounds (728, 12, 100, 28);
    modeBox.setBounds (836, 12, 212, 28);

    for (int i = 0; i < lw::kNumSlots; ++i) slotBtns[(size_t) i].setBounds (12 + i * 34, 56, 30, 24);
    diceBtn.setBounds (292, 56, 90, 24);
    copyBtn.setBounds (386, 56, 84, 24);
    clearBtn.setBounds (474, 56, 54, 24);
    followPitch.setBounds (538, 56, 104, 24);
    followVel.setBounds (642, 56, 122, 24);
    matchChord.setBounds (764, 56, 144, 24);
    followOct.setBounds (538, 80, 130, 20);

    manualRhythm.setBounds (12, 80, 100, 20);
    manualPitch.setBounds (116, 80, 100, 20);
    stepView.setBounds (12, 104, getWidth() - 24, 270);

    panels.clear();
    const int top = 382;
    const juce::Rectangle<int> rhythm (12, top, 300, 306), shapeP (320, top, 190, 150), melody (518, top, 300, 150),
                               pattern (826, top, 222, 150), feel (320, top + 156, 334, 150), out (662, top + 156, 386, 150);
    panels = { { "RHYTHM", rhythm }, { "VARIATION", shapeP }, { "MELODY", melody }, { "PATTERN", pattern },
               { "NOTES", feel }, { "OUTPUT", out } };

    auto row = [] (juce::Rectangle<int> r, std::initializer_list<juce::Component*> cs) {
        const int w = r.getWidth() / (int) cs.size();
        for (auto* c : cs) c->setBounds (r.removeFromLeft (w));
    };
    {
        auto r = rhythm.reduced (8).withTrimmedTop (14);
        auto banks = r.removeFromTop (22);
        onBankBox.setBounds (banks.removeFromLeft (banks.getWidth() / 2).reduced (2, 0));
        offBankBox.setBounds (banks.reduced (2, 0));
        r.removeFromTop (4);
        row (r.removeFromBottom (74), { &onVel, &offVel, &onLen, &offLen });
        pad.setBounds (r.reduced (20, 0));
    }
    {
        auto r = shapeP.reduced (8).withTrimmedTop (14);
        shapeBox.setBounds (r.removeFromTop (24).reduced (4, 0));
        row (r.withTrimmedTop (10).withHeight (82), { &onVary, &offVary });
    }
    row (melody.reduced (6).withTrimmedTop (30).withHeight (82), { &range, &minor, &line, &movement });
    {
        auto r = pattern.reduced (6).withTrimmedTop (16);
        rateBox.setBounds (r.removeFromBottom (24).reduced (40, 0));
        row (r.withTrimmedTop (4).withHeight (78), { &root, &steps });
    }
    row (feel.reduced (6).withTrimmedTop (30).withHeight (82), { &slide, &accent, &shuffle, &shift });
    {
        auto r = out.reduced (6).withTrimmedTop (14);
        auto toggles = r.removeFromBottom (24);
        synthOn.setBounds (toggles.removeFromLeft (toggles.getWidth() / 2).reduced (20, 0));
        midiOut.setBounds (toggles.reduced (20, 0));
        row (r.withTrimmedTop (8).withHeight (80), { &octave, &velAdj, &lenAdj, &channel, &synthVol, &synthTone });
    }
}
