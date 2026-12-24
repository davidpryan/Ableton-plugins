#include "PluginEditor.h"
#include "../Presets.h"

namespace {
namespace pal {
const juce::Colour bg     { 0xff15111d };
const juce::Colour panel  { 0xff211a2d };
const juce::Colour cell   { 0xff30263f };
const juce::Colour line   { 0xff443657 };
const juce::Colour coral  { 0xffff7a59 };
const juce::Colour lime   { 0xffc8f56a };
const juce::Colour text   { 0xfff3eef8 };
const juce::Colour dim    { 0xff9a8cab };
}
juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
using State = juce::AudioProcessorValueTreeState;

// A row of mutually exclusive buttons bound to a choice or integer parameter.
class Segments : public juce::Component, public juce::SettableTooltipClient {
public:
    Segments(State& s, const juce::String& id, juce::StringArray labels, int firstValue = 0)
        : names(std::move(labels)), first(firstValue),
          attachment(*s.getParameter(id), [this](float v) { selected = juce::roundToInt(v) - first; repaint(); }, nullptr) {
        attachment.sendInitialUpdate();
    }
    void paint(juce::Graphics& g) override {
        for (int i = 0; i < names.size(); ++i) {
            auto r = cellAt(i);
            g.setColour(i == selected ? pal::coral : pal::cell);
            g.fillRoundedRectangle(r, 4.f);
            g.setColour(i == selected ? pal::bg : pal::text);
            g.setFont(font(12.5f, true));
            g.drawText(names[i], r, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = juce::jlimit(0, names.size() - 1, e.x * names.size() / juce::jmax(1, getWidth()));
        attachment.setValueAsCompleteGesture((float) (i + first));
    }
private:
    juce::Rectangle<float> cellAt(int i) const {
        const float w = (float) getWidth() / (float) names.size();
        return { i * w + 1.5f, 1.f, w - 3.f, (float) getHeight() - 2.f };
    }
    juce::StringArray names;
    int first, selected = 0;
    juce::ParameterAttachment attachment;
};

class Knob : public juce::Component {
public:
    Knob(State& s, const juce::String& id, const juce::String& title, const juce::String& help)
        : caption(title), attachment(*s.getParameter(id), slider) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 16);
        slider.setTooltip(help);
        slider.updateText();
        addAndMakeVisible(slider);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText(caption, getLocalBounds().removeFromTop(14), juce::Justification::centred);
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(14)); }
    // The value boxes are built before the editor's look is inherited, so rebuild them once parented.
    void parentHierarchyChanged() override { slider.sendLookAndFeelChange(); }
    // A draggable number box instead of a knob, for small whole numbers.
    void asNumberBox() {
        slider.setSliderStyle(juce::Slider::LinearBar);
        slider.setColour(juce::Slider::trackColourId, pal::cell);
        slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 0, 0);
    }
    juce::Slider slider;
private:
    juce::String caption;
    juce::SliderParameterAttachment attachment;
};

class Toggle : public juce::TextButton {
public:
    Toggle(State& s, const juce::String& id, const juce::String& label, const juce::String& help)
        : juce::TextButton(label), attachment(*s.getParameter(id), *this) {
        setClickingTogglesState(true);
        setTooltip(help);
        attachment.sendInitialUpdate();
    }
private:
    juce::ButtonParameterAttachment attachment;
};

// The sixteen step pads. Click: on/rest. Shift-click or right-click: accent.
class Pattern : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit Pattern(ArpProcessor& p) : proc(p) {
        setTooltip("Click a step to mute it. Right-click (or shift-click) to accent it.");
        startTimerHz(30);
    }
    void paint(juce::Graphics& g) override {
        const int len = value(ids::patLen), playing = proc.uiStep.load();
        for (int i = 0; i < arp::kSteps; ++i) {
            auto r = cellAt(i);
            const int state = value(ids::step(i));
            const bool used = i < len;
            auto c = state == 0 ? pal::cell : state == 1 ? pal::coral.withMultipliedBrightness(0.78f) : pal::coral;
            g.setColour(used ? c : c.withAlpha(0.22f));
            g.fillRoundedRectangle(r, 5.f);
            if (state == 2 && used) { g.setColour(pal::text); g.fillRoundedRectangle(r.reduced(8.f, 0.f).withHeight(4.f).translated(0.f, 6.f), 2.f); }
            if (i == playing) { g.setColour(pal::lime); g.drawRoundedRectangle(r.reduced(1.f), 5.f, 2.5f); }
            g.setColour(state == 0 || !used ? pal::dim : pal::bg);
            g.setFont(font(11.f, true));
            g.drawText(juce::String(i + 1), r.withTrimmedTop(r.getHeight() - 16.f), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = juce::jlimit(0, arp::kSteps - 1, e.x * arp::kSteps / juce::jmax(1, getWidth()));
        const int state = value(ids::step(i));
        const bool accent = e.mods.isShiftDown() || e.mods.isPopupMenu();
        const int next = accent ? (state == 2 ? 1 : 2) : (state == 0 ? 1 : 0);
        if (auto* param = proc.apvts.getParameter(ids::step(i))) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->convertTo0to1((float) next));
            param->endChangeGesture();
        }
        repaint();
    }
private:
    void timerCallback() override { repaint(); }
    int value(const juce::String& id) const { return juce::roundToInt(proc.apvts.getRawParameterValue(id)->load()); }
    juce::Rectangle<float> cellAt(int i) const {
        const float w = (float) getWidth() / (float) arp::kSteps;
        return { i * w + 2.f, 2.f, w - 4.f, (float) getHeight() - 4.f };
    }
    ArpProcessor& proc;
};

// The order the arpeggio will run through, drawn as pitch against position.
class Runway : public juce::Component, private juce::Timer {
public:
    explicit Runway(ArpProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override {
        auto area = getLocalBounds().toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(area, 8.f);
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText("RUN ORDER", getLocalBounds().reduced(12, 8), juce::Justification::topLeft);
        const int n = juce::jmin(proc.uiSequenceLength.load(), ArpProcessor::kUiSeq);
        if (n <= 0) {
            g.setFont(font(15.f));
            g.drawText("Hold a chord on your controller, or click the keys below", getLocalBounds(), juce::Justification::centred);
            return;
        }
        const bool random = juce::roundToInt(proc.apvts.getRawParameterValue(ids::mode)->load()) == 3;
        const int index = proc.uiSequenceIndex.load(), sounding = proc.uiNote.load();
        constexpr int window = 32;
        const int start = n > window && index >= 0 ? (index / window) * window : 0;
        const int shown = juce::jmin(window, n - start);
        int lo = 127, hi = 0;
        for (int i = 0; i < n; ++i) { const int v = proc.uiSequence[(size_t) i].load(); lo = juce::jmin(lo, v); hi = juce::jmax(hi, v); }
        if (hi - lo < 12) hi = lo + 12;
        auto plot = area.reduced(22.f, 14.f).withTrimmedTop(16.f).withTrimmedBottom(10.f);
        auto point = [&](int i) {
            const float x = plot.getX() + plot.getWidth() * ((float) i + 0.5f) / (float) juce::jmax(8, shown);
            const float y = plot.getBottom() - plot.getHeight() * (float) (proc.uiSequence[(size_t) (start + i)].load() - lo) / (float) (hi - lo);
            return juce::Point<float>(x, y);
        };
        if (!random) {
            juce::Path path;
            path.startNewSubPath(point(0));
            for (int i = 1; i < shown; ++i) path.lineTo(point(i));
            g.setColour(pal::line);
            g.strokePath(path, juce::PathStrokeType(2.f));
        }
        for (int i = 0; i < shown; ++i) {
            const auto p = point(i);
            const bool now = start + i == index && sounding >= 0;
            const float radius = now ? 8.f : 5.f;
            g.setColour(now ? pal::lime : pal::coral);
            g.fillEllipse(p.x - radius, p.y - radius, radius * 2.f, radius * 2.f);
            if (shown <= 16) {
                g.setColour(now ? pal::lime : pal::dim);
                g.setFont(font(10.5f));
                g.drawText(juce::MidiMessage::getMidiNoteName(proc.uiSequence[(size_t) (start + i)].load(), true, true, 3),
                           juce::Rectangle<float>(p.x - 20.f, p.y + 8.f, 40.f, 12.f), juce::Justification::centred);
            }
        }
        g.setColour(pal::dim);
        g.setFont(font(11.f));
        g.drawText(random ? "picked at random" : juce::String(n) + (n == 1 ? " note" : " notes"),
                   getLocalBounds().reduced(12, 8), juce::Justification::topRight);
    }
private:
    void timerCallback() override { repaint(); }
    ArpProcessor& proc;
};

class DragMidi : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragMidi(ArpProcessor& p) : proc(p) {
        setTooltip("Drag into a clip slot: the last chord you played, run through the arpeggiator, as a MIDI clip.");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::coral);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 5.f, 1.5f);
        g.setFont(font(12.5f, true));
        g.drawText("DRAG MIDI", getLocalBounds(), juce::Justification::centred);
    }
    void mouseDrag(const juce::MouseEvent&) override {
        if (dragging) return;
        dragging = true;
        const auto file = proc.createMidiExportFile();
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
    }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
private:
    ArpProcessor& proc;
    bool dragging = false;
};
} // namespace

class ArpEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::coral);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::coral);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::bg);
        setColour(juce::TextButton::buttonColourId, pal::cell);
        setColour(juce::TextButton::buttonOnColourId, pal::coral);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::TooltipWindow::backgroundColourId, pal::panel);
        setColour(juce::TooltipWindow::textColourId, pal::text);
        setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::coral);
        setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::coral.withAlpha(0.35f));
    }
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos,
                          float a0, float a1, juce::Slider& s) override {
        const auto r = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(4.f);
        const float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        const float angle = a0 + pos * (a1 - a0);
        juce::Path track, value;
        track.addCentredArc(c.x, c.y, radius, radius, 0.f, a0, a1, true);
        value.addCentredArc(c.x, c.y, radius, radius, 0.f, a0, angle, true);
        const juce::PathStrokeType stroke(4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(pal::cell);
        g.strokePath(track, stroke);
        g.setColour(s.isEnabled() ? pal::coral : pal::line);
        g.strokePath(value, stroke);
        g.setColour(pal::text);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class ArpEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(ArpProcessor& p)
        : proc(p),
          runway(p), pattern(p), dragMidi(p),
          mode(p.apvts, ids::mode, { "Up", "Down", "Up+Down", "Random", "Played" }),
          insert(p.apvts, ids::insert, { "Off", "Low", "High", "3-1", "4-2" }),
          octaves(p.apvts, ids::octaves, { "1", "2", "3", "4" }, 1),
          shift(p.apvts, ids::octShift, { "-3", "-2", "-1", "0", "+1", "+2", "+3" }, -3),
          velMode(p.apvts, ids::velMode, { "Played", "Fixed" }),
          rests(p.apvts, ids::rests, { "Wait", "Skip" }),
          wave(p.apvts, ids::synthWave, { "Saw", "Square", "Tri" }),
          arpOn(p.apvts, ids::arpOn, "ARP ON", "Off passes your notes straight through."),
          hold(p.apvts, ids::hold, "HOLD", "Keeps the chord running after you let go. Play a new chord to replace it."),
          repeat(p.apvts, ids::repeatSingle, "REPEAT 1 NOTE", "Off: a single held note sounds once instead of repeating."),
          sync(p.apvts, ids::sync, "SYNC", "Follow Live's tempo and grid. Off: the free rate in Hz."),
          midiOut(p.apvts, ids::midiOut, "MIDI OUT", "Send the arpeggio to other tracks."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the arpeggio plays another instrument."),
          gate(p.apvts, ids::gate, "GATE", "Note length. At the top, notes tie into each other."),
          shuffle(p.apvts, ids::shuffle, "SHUFFLE", "Delays every second step."),
          freeHz(p.apvts, ids::freeHz, "FREE RATE", "Steps per second when Sync is off."),
          velocity(p.apvts, ids::velocity, "VELOCITY", "Used when velocity is Fixed."),
          accent(p.apvts, ids::accent, "ACCENT", "Extra velocity on accented steps."),
          length(p.apvts, ids::patLen, "LENGTH", "Pattern length in steps."),
          channel(p.apvts, ids::outChannel, "CHANNEL", "MIDI output channel."),
          bars(p.apvts, ids::exportBars, "BARS", "Length of the dragged MIDI clip."),
          volume(p.apvts, ids::synthVol, "VOLUME", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        channel.asNumberBox();
        bars.asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        for (int i = 0; i < rates::kNum; ++i) rate.addItem(rates::names[i], i + 1);
        rateAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.apvts.getParameter(ids::rate), rate);
        keys.setKeyWidth(960.f / 36.f - 0.5f);
        keys.setAvailableRange(36, 96);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &dragMidi, &runway, &pattern,
                 &mode, &insert, &octaves, &shift, &velMode, &rests, &wave, &arpOn, &hold, &repeat, &sync, &midiOut, &synthOn,
                 &gate, &shuffle, &rate, &freeHz, &velocity, &accent, &length, &channel, &bars, &volume, &tone, &decay, &keys })
            addAndMakeVisible(c);
        startTimerHz(10);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::text);
        g.setFont(font(24.f, true));
        g.drawText("ARP RUNNER", 16, 8, 220, 34, juce::Justification::centredLeft);
        g.setColour(pal::coral);
        g.fillRect(16, 42, 56, 3);
        auto panel = [&](juce::Rectangle<int> r) { g.setColour(pal::panel); g.fillRoundedRectangle(r.toFloat(), 8.f); };
        panel({ 634, 56, 316, 196 });
        panel({ 10, 260, 940, 104 });
        panel({ 10, 372, 940, 190 });
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        auto label = [&](const juce::String& t, int x, int y) { g.drawText(t, x, y, 200, 14, juce::Justification::centredLeft); };
        label("OCTAVE RANGE", 646, 134);
        label("OCTAVE SHIFT", 646, 190);
        label("PATTERN", 22, 268);
        label("RESTS", 780, 268);
        label("DIRECTION", 22, 380);
        label("INSERT", 22, 436);
        label("RATE", 392, 380);
        label("VELOCITY FROM", 392, 484);
        label("PREVIEW", 660, 468);
    }

    void resized() override {
        prev.setBounds(250, 12, 30, 28);
        presets.setBounds(284, 12, 240, 28);
        next.setBounds(528, 12, 30, 28);
        dragMidi.setBounds(842, 12, 108, 28);
        bars.setBounds(786, 4, 48, 36);
        midiOut.setBounds(634, 12, 86, 28);
        channel.setBounds(728, 4, 52, 36);
        runway.setBounds(10, 56, 616, 196);
        arpOn.setBounds(646, 68, 140, 26);
        hold.setBounds(798, 68, 140, 26);
        repeat.setBounds(646, 100, 140, 24);
        octaves.setBounds(645, 150, 294, 28);
        shift.setBounds(645, 206, 294, 28);
        pattern.setBounds(20, 286, 750, 68);
        length.setBounds(870, 268, 70, 90);
        rests.setBounds(778, 286, 88, 28);

        mode.setBounds(20, 398, 356, 28);
        insert.setBounds(20, 454, 356, 28);
        sync.setBounds(392, 398, 70, 28);
        rate.setBounds(470, 398, 92, 28);
        freeHz.setBounds(568, 378, 78, 90);
        velMode.setBounds(391, 502, 140, 28);
        gate.setBounds(658, 376, 70, 90);
        shuffle.setBounds(732, 376, 70, 90);
        velocity.setBounds(806, 376, 70, 90);
        accent.setBounds(876, 376, 70, 90);
        synthOn.setBounds(658, 486, 132, 26);
        wave.setBounds(657, 520, 134, 26);
        volume.setBounds(800, 468, 50, 90);
        tone.setBounds(850, 468, 50, 90);
        decay.setBounds(898, 468, 50, 90);
        keys.setBounds(10, 570, 940, 82);
    }

private:
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void timerCallback() override {
        const bool synced = proc.apvts.getRawParameterValue(ids::sync)->load() > 0.5f;
        rate.setEnabled(synced);
        freeHz.slider.setEnabled(!synced);
        velocity.slider.setEnabled(proc.apvts.getRawParameterValue(ids::velMode)->load() > 0.5f);
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
    }

    ArpProcessor& proc;
    juce::ComboBox presets, rate;
    juce::TextButton prev { "<" }, next { ">" };
    Runway runway;
    Pattern pattern;
    DragMidi dragMidi;
    Segments mode, insert, octaves, shift, velMode, rests, wave;
    Toggle arpOn, hold, repeat, sync, midiOut, synthOn;
    Knob gate, shuffle, freeHz, velocity, accent, length, channel, bars, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
    std::unique_ptr<juce::ComboBoxParameterAttachment> rateAttachment;
};

ArpEditor::ArpEditor(ArpProcessor& p)
    : AudioProcessorEditor(p), look(std::make_unique<Look>())
{
    setLookAndFeel(look.get());
    content = std::make_unique<Content>(p);
    tooltip = std::make_unique<juce::TooltipWindow>(this, 600);
    addAndMakeVisible(*content);
    setResizable(true, true);
    setResizeLimits(baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio((double) baseWidth / baseHeight);
    setSize(baseWidth, baseHeight);
}

ArpEditor::~ArpEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void ArpEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void ArpEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
