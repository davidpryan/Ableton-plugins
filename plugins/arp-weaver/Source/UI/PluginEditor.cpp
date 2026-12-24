#include "PluginEditor.h"
#include "../Presets.h"

namespace {
namespace pal {
const juce::Colour bg     { 0xff101418 };
const juce::Colour panel  { 0xff1a2128 };
const juce::Colour cell   { 0xff27313b };
const juce::Colour line   { 0xff384551 };
const juce::Colour warp   { 0xffe8b04a };   // ochre thread
const juce::Colour weft   { 0xff48c6b5 };   // teal thread
const juce::Colour rose   { 0xffe4718a };
const juce::Colour text   { 0xfff2efe8 };
const juce::Colour dim    { 0xff8d9aa6 };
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
            g.setColour(i == selected ? pal::weft : pal::cell);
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

// The cloth: one column per step, pitch from bottom to top. Warp threads and weft threads are drawn
// from the same function the engine plays from.
class Cloth : public juce::Component, private juce::Timer {
public:
    explicit Cloth(WeaverProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override {
        const auto area = getLocalBounds().toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(area, 8.f);

        const auto s = proc.buildSettings();
        auto chord = proc.lastChord();
        const bool live = proc.uiKeys.load() > 0;
        if (chord.n == 0) for (int n : { 60, 63, 67, 70 }) chord.add(n, 100);
        const int len = juce::jlimit(4, weave::kMaxSteps, s.steps);
        const int playing = live ? proc.uiStep.load() : -1;
        const int cycle = live ? proc.uiCycle.load() : 0;

        std::array<weave::Hit, weave::kMaxSteps * weave::kMaxHits> hits {};
        std::array<int, weave::kMaxSteps * weave::kMaxHits> stepOf {};
        int n = 0, lo = 127, hi = 0;
        for (int i = 0; i < len; ++i) {
            const int made = weave::planStep(s, chord, i, cycle, hits.data() + n, weave::kMaxHits);
            for (int k = 0; k < made; ++k) {
                stepOf[(size_t) (n + k)] = i;
                lo = juce::jmin(lo, (int) hits[(size_t) (n + k)].note);
                hi = juce::jmax(hi, (int) hits[(size_t) (n + k)].note);
            }
            n += made;
        }
        if (n == 0) { lo = 60; hi = 72; }
        lo -= 1; hi = juce::jmax(hi + 1, lo + 14);

        const auto plot = area.reduced(8.f).withTrimmedTop(18.f).withTrimmedLeft(30.f);
        const float cw = plot.getWidth() / (float) len, rh = plot.getHeight() / (float) (hi - lo + 1);
        for (int i = 0; i < len; ++i) {
            const float x = plot.getX() + cw * (float) i;
            if ((i / 4) % 2 == 0) { g.setColour(pal::cell.withAlpha(0.35f)); g.fillRect(x, plot.getY(), cw, plot.getHeight()); }
            if (i == playing) { g.setColour(pal::text.withAlpha(0.16f)); g.fillRect(x, plot.getY(), cw, plot.getHeight()); }
        }
        g.setFont(font(10.f));
        for (int note = lo; note <= hi; ++note) {
            const float y = plot.getBottom() - rh * (float) (note - lo + 1);
            if (note % 12 == 0) {
                g.setColour(pal::line);
                g.fillRect(plot.getX(), y + rh - 1.f, plot.getWidth(), 1.f);
                g.setColour(pal::dim);
                g.drawText("C" + juce::String(note / 12 - 2), 12, juce::roundToInt(y + rh * 0.5f) - 7, 24, 14, juce::Justification::centredLeft);
            }
        }
        for (int k = 0; k < n; ++k) {
            const auto& h = hits[(size_t) k];
            const float x = plot.getX() + cw * ((float) stepOf[(size_t) k] + h.at);
            const float y = plot.getBottom() - rh * (float) (h.note - lo + 1);
            const float steps = h.length > 4.f ? 4.f : h.length;
            const float w = juce::jmax(3.f, juce::jmin(cw * steps - 1.5f, plot.getRight() - x));
            const auto colour = h.part == weave::Warp ? pal::warp : pal::weft;
            const auto block = juce::Rectangle<float>(x + 0.5f, y, w, juce::jmax(3.f, rh - 1.f));
            g.setColour(colour.withAlpha(0.35f + 0.65f * (float) h.velocity / 127.f));
            g.fillRoundedRectangle(block, 2.f);
            if (stepOf[(size_t) k] == playing) { g.setColour(pal::text); g.drawRoundedRectangle(block, 2.f, 1.5f); }
        }

        g.setFont(font(11.f, true));
        g.setColour(pal::warp);
        g.drawText("WARP", 12, 6, 50, 14, juce::Justification::centredLeft);
        g.setColour(pal::weft);
        g.drawText("WEFT", 62, 6, 50, 14, juce::Justification::centredLeft);
        g.setColour(pal::dim);
        g.drawText(live ? "Playing your chord" : "Preview: hold a chord, or click the keys below",
                   getLocalBounds().reduced(12, 6).withHeight(14), juce::Justification::topRight);
    }
private:
    void timerCallback() override { repaint(); }
    WeaverProcessor& proc;
};

// The sixteen-step shape of the chosen warp pattern: low, second and top voices as three rows.
class PatternStrip : public juce::Component {
public:
    explicit PatternStrip(WeaverProcessor& p) : proc(p) {}
    void paint(juce::Graphics& g) override {
        const int index = juce::roundToInt(proc.apvts.getRawParameterValue(ids::warpPattern)->load());
        const char* p = weave::warpPattern(index);
        const float w = (float) getWidth() / 16.f, h = (float) getHeight() / 3.f;
        for (int i = 0; i < 16; ++i) {
            const char c = p[i];
            const bool rows[3] = { c == '2' || c == 'a' || c == 'c',                  // top
                                   c == '3' || c == 'b' || c == 'c',                  // second
                                   c == '1' || c == 'a' || c == 'b' || c == 'c' };    // low
            for (int r = 0; r < 3; ++r) {
                g.setColour(rows[r] ? pal::warp : pal::cell.withAlpha((i / 4) % 2 == 0 ? 1.f : 0.6f));
                g.fillRoundedRectangle((float) i * w + 1.f, (float) r * h + 1.f, w - 2.f, h - 2.f, 2.f);
            }
        }
    }
private:
    WeaverProcessor& proc;
};

// A drop-down bound to a choice or whole-number parameter.
class Picker : public juce::ComboBox {
public:
    Picker(State& s, const char* id, const juce::StringArray& items, const juce::String& help) {
        for (int i = 0; i < items.size(); ++i) addItem(items[i], i + 1);
        setTooltip(help);
        attachment = std::make_unique<juce::ComboBoxParameterAttachment>(*s.getParameter(id), *this);
    }
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

class DragMidi : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragMidi(WeaverProcessor& p) : proc(p) {
        setTooltip("Drag into a clip slot: the last chord you played, run through the arpeggiator, as a MIDI clip.");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::warp);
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
    WeaverProcessor& proc;
    bool dragging = false;
};
} // namespace

class WeaverEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::warp);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::warp);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::bg);
        setColour(juce::TextButton::buttonColourId, pal::cell);
        setColour(juce::TextButton::buttonOnColourId, pal::warp);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::TooltipWindow::backgroundColourId, pal::panel);
        setColour(juce::TooltipWindow::textColourId, pal::text);
        setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::warp);
        setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::warp.withAlpha(0.35f));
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
        g.setColour(s.isEnabled() ? pal::warp : pal::line);
        g.strokePath(value, stroke);
        g.setColour(pal::text);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class WeaverEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(WeaverProcessor& p)
        : proc(p), cloth(p), strip(p), dragMidi(p),
          warpPattern(p.apvts, ids::warpPattern, patternNames(), "Warp rhythm. 0 is silent; higher numbers use more chord notes."),
          shape(p.apvts, ids::shape, shapeList(), "The order the weft moves through its notes."),
          rate(p.apvts, ids::rate, rateList(), "Length of one step."),
          ratchetType(p.apvts, ids::ratchetType, choices(p, ids::ratchetType), "What a chosen step does."),
          jumpType(p.apvts, ids::jumpType, choices(p, ids::jumpType), "Which way chosen notes jump."),
          hold(p.apvts, ids::hold, { "Off", "Add", "Replace", "While held", "Toggle" }),
          playMode(p.apvts, ids::playMode, { "Restart", "Song" }),
          warpOct(p.apvts, ids::warpOct, { "-2", "-1", "0", "+1", "+2" }, -2),
          weftOct(p.apvts, ids::weftOct, { "-2", "-1", "0", "+1", "+2" }, -2),
          warpVelMode(p.apvts, ids::warpVelMode, { "Offset", "Fixed" }),
          weftVelMode(p.apvts, ids::weftVelMode, { "Offset", "Fixed" }),
          wave(p.apvts, ids::synthWave, { "Saw", "Sqr", "Tri" }),
          arpOn(p.apvts, ids::arpOn, "ARP ON", "Off passes your notes straight through."),
          warpOn(p.apvts, ids::warpOn, "WARP", "The steady pulse layer."),
          weftOn(p.apvts, ids::weftOn, "WEFT", "The moving melody layer."),
          ratchetWeft(p.apvts, ids::ratchetWeftOnly, "WEFT ONLY", "Leave the warp notes alone."),
          jumpWeft(p.apvts, ids::jumpWeftOnly, "WEFT ONLY", "Leave the warp notes alone."),
          midiOut(p.apvts, ids::midiOut, "MIDI OUT", "Send the pattern to other tracks."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the pattern plays another instrument."),
          warpLength(p.apvts, ids::warpLength, "LENGTH", "Warp note length. At the top, notes hold until the next one."),
          warpVelOffset(p.apvts, ids::warpVelOffset, "VELOCITY", "Added to the velocity you play."),
          warpVel(p.apvts, ids::warpVel, "VELOCITY", "Every warp note at this velocity."),
          density(p.apvts, ids::density, "DENSITY", "How many of the free steps the weft fills."),
          shift(p.apvts, ids::shift, "SHIFT", "Slides the weft rhythm along by whole steps."),
          weftLength(p.apvts, ids::weftLength, "LENGTH", "Weft note length. At the top, notes hold until the next one."),
          weftVelOffset(p.apvts, ids::weftVelOffset, "VELOCITY", "Added to the velocity you play."),
          weftVel(p.apvts, ids::weftVel, "VELOCITY", "Every weft note at this velocity."),
          ratchetAmount(p.apvts, ids::ratchetAmount, "AMOUNT", "Share of steps that are changed."),
          jumpAmount(p.apvts, ids::jumpAmount, "AMOUNT", "Share of steps that jump an octave."),
          steps(p.apvts, ids::steps, "STEPS", "Length of the whole pattern."),
          shuffle(p.apvts, ids::shuffle, "SHUFFLE", "Swings the off-beat sixteenths. 50 is straight."),
          humanize(p.apvts, ids::humanize, "HUMANIZE", "Loosens timing and velocity."),
          warpChannel(p.apvts, ids::warpChannel, "WARP CH", "MIDI channel of the warp notes."),
          weftChannel(p.apvts, ids::weftChannel, "WEFT CH", "MIDI channel of the weft notes."),
          bars(p.apvts, ids::exportBars, "BARS", "Length of the dragged MIDI clip."),
          volume(p.apvts, ids::synthVol, "VOL", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        weftOn.setColour(juce::TextButton::buttonOnColourId, pal::weft);
        warpChannel.asNumberBox(); weftChannel.asNumberBox(); bars.asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { stepPreset(-1); };
        next.onClick = [this] { stepPreset(1); };
        dice.onClick = [this] { proc.randomize(); };
        dice.setTooltip("New pattern, shape and variation for the layers that are on.");
        clear.onClick = [this] { proc.clearHeld(); proc.keyboard.allNotesOff(0); };
        clear.setTooltip("Let go of every held note.");
        ratchetSeed.onClick = [this] { newSeed(ids::ratchetSeed); };
        jumpSeed.onClick = [this] { newSeed(ids::jumpSeed); };
        ratchetSeed.setTooltip("Choose different steps.");
        jumpSeed.setTooltip("Choose different steps.");
        keys.setKeyWidth(1060.f / 36.f - 0.5f);
        keys.setAvailableRange(36, 96);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &dice, &clear, &ratchetSeed, &jumpSeed, &dragMidi,
                 &cloth, &strip, &warpPattern, &shape, &rate, &ratchetType, &jumpType, &hold, &playMode, &warpOct, &weftOct,
                 &warpVelMode, &weftVelMode, &wave, &arpOn, &warpOn, &weftOn, &ratchetWeft, &jumpWeft, &midiOut, &synthOn,
                 &warpLength, &warpVelOffset, &warpVel, &density, &shift, &weftLength, &weftVelOffset, &weftVel, &ratchetAmount,
                 &jumpAmount, &steps, &shuffle, &humanize, &warpChannel, &weftChannel, &bars, &volume, &tone, &decay, &keys })
            addAndMakeVisible(c);
        startTimerHz(15);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::text);
        g.setFont(font(24.f, true));
        g.drawText("ARP WEAVER", 16, 8, 220, 34, juce::Justification::centredLeft);
        g.setColour(pal::warp); g.fillRect(16, 42, 36, 3);
        g.setColour(pal::weft); g.fillRect(56, 42, 36, 3);
        auto panel = [&](int x, int y, int w, int h) { g.setColour(pal::panel); g.fillRoundedRectangle((float) x, (float) y, (float) w, (float) h, 8.f); };
        panel(10, 312, 340, 200);
        panel(356, 312, 376, 200);
        panel(738, 312, 332, 200);
        panel(10, 518, 1060, 104);
        g.setFont(font(11.f, true));
        g.setColour(pal::dim);
        auto label = [&](const juce::String& t, int x, int y) { g.drawText(t, x, y, 160, 14, juce::Justification::centredLeft); };
        label("OCTAVE", 180, 450);
        label("OCTAVE", 508, 371);
        label("RATCHET", 750, 320);
        label("OCTAVE JUMP", 750, 416);
        label("RATE", 22, 528);
        label("HOLD", 260, 528);
        label("PATTERN POSITION", 260, 574);
        label("PREVIEW", 780, 528);
    }

    void resized() override {
        prev.setBounds(250, 12, 30, 28);
        presets.setBounds(284, 12, 240, 28);
        next.setBounds(528, 12, 30, 28);
        dice.setBounds(568, 12, 100, 28);
        arpOn.setBounds(678, 12, 80, 28);
        midiOut.setBounds(766, 12, 86, 28);
        bars.setBounds(898, 4, 48, 36);
        dragMidi.setBounds(956, 12, 114, 28);
        cloth.setBounds(10, 54, 1060, 250);

        warpOn.setBounds(20, 320, 70, 26);
        warpPattern.setBounds(98, 320, 240, 26);
        strip.setBounds(20, 354, 320, 42);
        warpLength.setBounds(20, 406, 70, 98);
        warpVelOffset.setBounds(92, 406, 70, 98);
        warpVel.setBounds(92, 406, 70, 98);
        warpVelMode.setBounds(179, 414, 130, 26);
        warpOct.setBounds(179, 468, 160, 28);

        weftOn.setBounds(366, 320, 70, 26);
        shape.setBounds(444, 320, 278, 26);
        weftVelMode.setBounds(366, 364, 130, 26);
        weftOct.setBounds(562, 364, 160, 28);
        density.setBounds(366, 406, 80, 98);
        shift.setBounds(458, 406, 80, 98);
        weftLength.setBounds(550, 406, 80, 98);
        weftVelOffset.setBounds(642, 406, 80, 98);
        weftVel.setBounds(642, 406, 80, 98);

        ratchetType.setBounds(748, 340, 140, 26);
        ratchetWeft.setBounds(748, 372, 90, 26);
        ratchetSeed.setBounds(844, 372, 100, 26);
        ratchetAmount.setBounds(976, 320, 80, 88);
        jumpType.setBounds(748, 436, 140, 26);
        jumpWeft.setBounds(748, 468, 90, 26);
        jumpSeed.setBounds(844, 468, 100, 26);
        jumpAmount.setBounds(976, 416, 80, 88);

        rate.setBounds(20, 548, 80, 26);
        steps.setBounds(104, 526, 70, 90);
        shuffle.setBounds(176, 526, 70, 90);
        hold.setBounds(259, 546, 320, 26);
        clear.setBounds(584, 546, 60, 26);
        playMode.setBounds(259, 590, 160, 24);
        humanize.setBounds(648, 526, 70, 90);
        warpChannel.setBounds(718, 526, 58, 44);
        weftChannel.setBounds(718, 572, 58, 44);
        synthOn.setBounds(780, 548, 118, 26);
        wave.setBounds(779, 586, 120, 26);
        volume.setBounds(906, 526, 52, 90);
        tone.setBounds(958, 526, 52, 90);
        decay.setBounds(1010, 526, 52, 90);
        keys.setBounds(10, 630, 1060, 82);
    }

private:
    static juce::StringArray patternNames() {
        juce::StringArray a;
        a.add("Pattern 0 (silent)");
        for (int i = 1; i < weave::kWarpPatterns; ++i) a.add("Pattern " + juce::String(i));
        return a;
    }
    static juce::StringArray shapeList() {
        juce::StringArray a;
        for (int i = 0; i < weave::kShapes; ++i) a.add(weave::shapeName(i));
        return a;
    }
    static juce::StringArray rateList() {
        juce::StringArray a;
        for (auto* n : rates::names) a.add(n);
        return a;
    }
    static juce::StringArray choices(WeaverProcessor& p, const char* id) {
        return p.apvts.getParameter(id)->getAllValueStrings();
    }
    void newSeed(const char* id) {
        if (auto* p = proc.apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1((float) (1 + juce::Random::getSystemRandom().nextInt(999))));
            p->endChangeGesture();
        }
    }
    void stepPreset(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void timerCallback() override {
        const bool warpFixed = proc.apvts.getRawParameterValue(ids::warpVelMode)->load() > 0.5f;
        const bool weftFixed = proc.apvts.getRawParameterValue(ids::weftVelMode)->load() > 0.5f;
        warpVel.setVisible(warpFixed); warpVelOffset.setVisible(!warpFixed);
        weftVel.setVisible(weftFixed); weftVelOffset.setVisible(!weftFixed);
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
        strip.repaint();
    }

    WeaverProcessor& proc;
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, dice { "RANDOMIZE" }, clear { "CLEAR" },
                     ratchetSeed { "NEW SEED" }, jumpSeed { "NEW SEED" };
    Cloth cloth;
    PatternStrip strip;
    DragMidi dragMidi;
    Picker warpPattern, shape, rate, ratchetType, jumpType;
    Segments hold, playMode, warpOct, weftOct, warpVelMode, weftVelMode, wave;
    Toggle arpOn, warpOn, weftOn, ratchetWeft, jumpWeft, midiOut, synthOn;
    Knob warpLength, warpVelOffset, warpVel, density, shift, weftLength, weftVelOffset, weftVel, ratchetAmount,
         jumpAmount, steps, shuffle, humanize, warpChannel, weftChannel, bars, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
};

WeaverEditor::WeaverEditor(WeaverProcessor& p)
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

WeaverEditor::~WeaverEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void WeaverEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void WeaverEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
