#include "PluginEditor.h"
#include "../Presets.h"

namespace {
namespace pal {
const juce::Colour bg     { 0xff0d1418 };
const juce::Colour panel  { 0xff152127 };
const juce::Colour cell   { 0xff20323a };
const juce::Colour line   { 0xff35505a };
const juce::Colour amber  { 0xffffb43d };
const juce::Colour sky    { 0xff4cc9f0 };
const juce::Colour lit    { 0xfffff6d6 };
const juce::Colour text   { 0xffeaf4f4 };
const juce::Colour dim    { 0xff7f9aa0 };
inline juce::Colour arp(int a) { return a == 0 ? amber : sky; }
}
juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
using State = juce::AudioProcessorValueTreeState;

int value(State& s, const juce::String& id) { return juce::roundToInt(s.getRawParameterValue(id)->load()); }
void setValue(State& s, const juce::String& id, int v) {
    if (auto* p = s.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1((float) v));
        p->endChangeGesture();
    }
}

class Knob : public juce::Component {
public:
    Knob(State& s, const juce::String& id, const juce::String& title, const juce::String& help)
        : caption(title), attachment(*s.getParameter(id), slider) {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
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
        slider.setColour(juce::Slider::trackColourId, juce::Colours::transparentBlack);
        slider.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 0, 0);
    }
    juce::Slider slider;
private:
    juce::String caption;
    juce::SliderParameterAttachment attachment;
};

class Toggle : public juce::TextButton {
public:
    Toggle(State& s, const juce::String& id, const juce::String& label, const juce::String& help, juce::Colour on)
        : juce::TextButton(label), attachment(*s.getParameter(id), *this) {
        setClickingTogglesState(true);
        setColour(juce::TextButton::buttonOnColourId, on);
        setTooltip(help);
        attachment.sendInitialUpdate();
    }
private:
    juce::ButtonParameterAttachment attachment;
};

// Sixteen columns: a four-row chord pattern on top, a velocity lane underneath.
class Grid : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kRowH = 36, kRowsH = kRowH * twin::kRows, kGap = 8, kVelH = 70, kFoot = 16;
    Grid(TwinProcessor& p, int arpIndex) : proc(p), a(arpIndex) {
        setTooltip("Pattern: click the left, middle or right of a box for a short, medium or full note; click a note to clear it; "
                   "drag to paint. Full notes side by side tie when Gate is 100% or more. Rows 1-4 are your lowest held notes. "
                   "Velocity: drag the bars; right-click to silence a step.");
    }
    void paint(juce::Graphics& g) override {
        auto& s = proc.apvts;
        const bool pattern = value(s, ids::arp(a, ids::patternOn)) != 0;
        const bool velocity = value(s, ids::arp(a, ids::velocityOn)) != 0;
        const bool active = value(s, ids::arp(a, ids::on)) != 0;
        const int length = pattern || value(s, ids::arp(a, ids::stepsOn)) != 0 ? value(s, ids::arp(a, ids::steps)) : twin::kSteps;
        const int playing = proc.uiStep[(size_t) a].load();
        const float w = (float) getWidth() / (float) twin::kSteps;
        const auto colour = pal::arp(a).withMultipliedSaturation(active ? 1.f : 0.2f);
        for (int i = 0; i < twin::kSteps; ++i) {
            const bool used = i < length;
            const float x = (float) i * w + 2.f;
            const int cells = value(s, ids::cells(a, i));
            for (int row = 0; row < twin::kRows; ++row) {
                const juce::Rectangle<float> r(x, (float) ((twin::kRows - 1 - row) * kRowH) + 1.5f, w - 4.f, (float) kRowH - 3.f);
                g.setColour(pal::cell.withAlpha(!used ? 0.3f : (i / 4) % 2 == 0 ? 1.f : 0.72f));
                g.fillRoundedRectangle(r, 4.f);
                const int len = twin::cellLength(cells, row);
                if (len > 0) {
                    g.setColour(colour.withAlpha(!used ? 0.15f : pattern ? 1.f : 0.16f));
                    g.fillRoundedRectangle(r.withWidth(r.getWidth() * (float) len / 3.f), 4.f);
                }
            }
            const int v = value(s, ids::velocity(a, i));
            const juce::Rectangle<float> lane(x, (float) (kRowsH + kGap), w - 4.f, (float) kVelH);
            g.setColour(pal::cell.withAlpha(used ? 0.6f : 0.2f));
            g.fillRoundedRectangle(lane, 3.f);
            if (v > 0) {
                g.setColour(colour.withAlpha(!used ? 0.15f : velocity ? 0.85f : 0.18f));
                g.fillRoundedRectangle(lane.withTrimmedTop(lane.getHeight() * (1.f - (float) v / 127.f)), 3.f);
            }
            if (i == playing && active) {
                g.setColour(pal::lit);
                g.drawRoundedRectangle(x - 1.f, 0.5f, w - 2.f, (float) (kRowsH + kGap + kVelH), 5.f, 1.6f);
            }
            g.setColour(i == playing && active ? pal::lit : pal::dim.withAlpha(used ? 1.f : 0.4f));
            g.setFont(font(10.5f, true));
            g.drawText(juce::String(i + 1), juce::Rectangle<float>(x, (float) (kRowsH + kGap + kVelH + 1), w - 4.f, (float) kFoot - 1.f),
                       juce::Justification::centred);
        }
        g.setFont(font(12.f, true));
        auto note = [&](const juce::String& t, int y) {
            const auto r = juce::Rectangle<int>(getWidth() / 2 - 150, y - 11, 300, 22);
            g.setColour(pal::bg.withAlpha(0.78f));
            g.fillRoundedRectangle(r.toFloat(), 11.f);
            g.setColour(pal::dim);
            g.drawText(t, r, juce::Justification::centred);
        };
        if (!pattern) note("Arpeggio mode. Click a box to play a pattern.", kRowsH / 2);
        if (!velocity) note("Velocity follows your playing. Drag to draw.", kRowsH + kGap + kVelH / 2);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = stepAt(e.x);
        inVelocity = e.y >= kRowsH + kGap / 2;
        if (inVelocity) {
            if (value(proc.apvts, ids::arp(a, ids::velocityOn)) == 0) setValue(proc.apvts, ids::arp(a, ids::velocityOn), 1);
            drawVelocity(e);
            return;
        }
        if (value(proc.apvts, ids::arp(a, ids::patternOn)) == 0) setValue(proc.apvts, ids::arp(a, ids::patternOn), 1);
        const float w = (float) getWidth() / (float) twin::kSteps;
        const int third = juce::jlimit(1, 3, 1 + (int) (((float) e.x - (float) i * w) / w * 3.f));
        paintLength = twin::cellLength(value(proc.apvts, ids::cells(a, i)), rowAt(e.y)) > 0 ? 0 : third;
        paintCell(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override { if (inVelocity) drawVelocity(e); else paintCell(e); }
    void refresh() { repaint(); }
private:
    int stepAt(int x) const { return juce::jlimit(0, twin::kSteps - 1, x * twin::kSteps / juce::jmax(1, getWidth())); }
    static int rowAt(int y) { return juce::jlimit(0, twin::kRows - 1, twin::kRows - 1 - y / kRowH); }
    void paintCell(const juce::MouseEvent& e) {
        const auto id = ids::cells(a, stepAt(e.x));
        const int before = value(proc.apvts, id);
        const int after = twin::withCell(before, rowAt(e.y), paintLength);
        if (after != before) { setValue(proc.apvts, id, after); repaint(); }
    }
    void drawVelocity(const juce::MouseEvent& e) {
        const float y = (float) (e.y - kRowsH - kGap) / (float) kVelH;
        const int v = e.mods.isPopupMenu() ? 0 : juce::jlimit(1, 127, juce::roundToInt((1.f - y) * 127.f));
        const auto id = ids::velocity(a, stepAt(e.x));
        if (value(proc.apvts, id) != v) { setValue(proc.apvts, id, v); repaint(); }
    }
    TwinProcessor& proc;
    const int a;
    int paintLength = 0;
    bool inVelocity = false;
};

// One arpeggiator: its controls on the left, its grid on the right.
class Lane : public juce::Component {
public:
    Lane(TwinProcessor& p, int arpIndex)
        : proc(p), a(arpIndex), grid(p, arpIndex),
          on(p.apvts, id(ids::on), arpIndex == 0 ? "ARP A" : "ARP B", "Turn this arpeggiator on or off.", pal::arp(arpIndex)),
          repeat(p.apvts, id(ids::repeat), "REPEAT", "Play every note twice.", pal::arp(arpIndex)),
          hold(p.apvts, id(ids::hold), "HOLD", "Keep running after you let go. A new chord replaces it.", pal::arp(arpIndex)),
          stepsOn(p.apvts, id(ids::stepsOn), "STEPS", "Restart the run every so many steps, however many keys you hold.", pal::arp(arpIndex)),
          pattern(p.apvts, id(ids::patternOn), "PATTERN", "Play the chord pattern grid instead of a one-note arpeggio.", pal::arp(arpIndex)),
          velocity(p.apvts, id(ids::velocityOn), "VEL", "Take velocities from the lane instead of your playing.", pal::arp(arpIndex)),
          low(p.apvts, id(ids::low), "FROM", "Lowest key this arpeggiator listens to."),
          high(p.apvts, id(ids::high), "TO", "Highest key this arpeggiator listens to."),
          channel(p.apvts, id(ids::channel), "CH", "MIDI output channel."),
          octaves(p.apvts, id(ids::octaves), "OCTAVES", "Octave range."),
          steps(p.apvts, id(ids::steps), "LENGTH", "Steps in the cycle or pattern."),
          shift(p.apvts, id(ids::shift), "SHIFT", "Start earlier or later in the run or pattern."),
          transpose(p.apvts, id(ids::transpose), "PITCH", "Transpose: semitones added to every note."),
          gate(p.apvts, id(ids::gate), "GATE", "Note length in steps. Over 100% notes overlap."),
          shuffle(p.apvts, id(ids::shuffle), "SHUFFLE", "Delays every second step.") {
        for (int i = 0; i < rates::kNum; ++i) rate.addItem(rates::names[i], i + 1);
        rateAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.apvts.getParameter(id(ids::rate)), rate);
        direction.addItemList({ "Up", "Down", "Up + Down", "Random", "As Played" }, 1);
        directionAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.apvts.getParameter(id(ids::direction)), direction);
        rate.setTooltip("Step length, locked to Live's tempo.");
        direction.setTooltip("Order of the notes. In Pattern mode: the direction the steps play.");
        learn.setClickingTogglesState(true);
        learn.setColour(juce::TextButton::buttonOnColourId, pal::lit);
        learn.setTooltip("Click, then play the two ends of this arpeggiator's key range.");
        learn.onClick = [this] { firstKey = -1; seen = proc.keyCount.load(); };
        for (auto* n : { &low, &high, &channel }) n->asNumberBox();
        for (auto* k : { &octaves, &steps, &shift, &transpose, &gate, &shuffle })
            k->slider.setColour(juce::Slider::rotarySliderFillColourId, pal::arp(arpIndex));
        for (auto* c : std::initializer_list<juce::Component*> { &grid, &on, &repeat, &hold, &stepsOn, &pattern, &velocity, &low, &high,
                 &channel, &learn, &rate, &direction, &octaves, &steps, &shift, &transpose, &gate, &shuffle })
            addAndMakeVisible(c);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 9.f);
        g.setColour(pal::arp(a));
        g.fillRoundedRectangle(0.f, 10.f, 4.f, (float) getHeight() - 20.f, 2.f);
        g.setColour(pal::dim);
        g.setFont(font(10.5f, true));
        g.drawText("RATE", 14, 52, 80, 12, juce::Justification::centredLeft);
        g.drawText("DIRECTION", 124, 52, 100, 12, juce::Justification::centredLeft);
        for (int row = 0; row < twin::kRows; ++row)
            g.drawText(juce::String(row + 1), 350, grid.getY() + (twin::kRows - 1 - row) * Grid::kRowH, 14, Grid::kRowH,
                       juce::Justification::centred);
        g.drawText("VEL", 340, grid.getY() + Grid::kRowsH + Grid::kGap, 28, Grid::kVelH, juce::Justification::centredRight);
    }
    void resized() override {
        on.setBounds(14, 12, 76, 30);
        low.setBounds(100, 4, 56, 40);
        high.setBounds(160, 4, 56, 40);
        learn.setBounds(222, 18, 64, 26);
        channel.setBounds(294, 4, 42, 40);
        rate.setBounds(14, 66, 100, 28);
        direction.setBounds(124, 66, 212, 28);
        juce::Button* row[] = { &repeat, &hold, &stepsOn, &pattern, &velocity };
        const int widths[] = { 68, 54, 60, 82, 46 };
        for (int i = 0, x = 14; i < 5; x += widths[i] + 3, ++i) row[i]->setBounds(x, 106, widths[i], 26);
        Knob* knobs[] = { &octaves, &steps, &shift, &transpose, &gate, &shuffle };
        for (int i = 0; i < 6; ++i) knobs[i]->setBounds(10 + i * 55, 154, 55, 90);
        grid.setBounds(368, 10, getWidth() - 378, Grid::kRowsH + Grid::kGap + Grid::kVelH + Grid::kFoot);
    }
    void refresh() {
        const bool fixed = value(proc.apvts, id(ids::stepsOn)) != 0 || value(proc.apvts, id(ids::patternOn)) != 0;
        steps.slider.setEnabled(fixed);
        if (learn.getToggleState() && proc.keyCount.load() != seen) {
            seen = proc.keyCount.load();
            const int key = proc.lastKey.load();
            if (firstKey < 0) {
                firstKey = key;
                setValue(proc.apvts, id(ids::low), key);
                setValue(proc.apvts, id(ids::high), key);
            } else {
                setValue(proc.apvts, id(ids::low), juce::jmin(firstKey, key));
                setValue(proc.apvts, id(ids::high), juce::jmax(firstKey, key));
                learn.setToggleState(false, juce::dontSendNotification);
            }
        }
        grid.refresh();
    }
private:
    juce::String id(const char* name) const { return ids::arp(a, name); }
    TwinProcessor& proc;
    const int a;
    Grid grid;
    Toggle on, repeat, hold, stepsOn, pattern, velocity;
    Knob low, high, channel, octaves, steps, shift, transpose, gate, shuffle;
    juce::TextButton learn { "LEARN" };
    juce::ComboBox rate, direction;
    std::unique_ptr<juce::ComboBoxParameterAttachment> rateAttachment, directionAttachment;
    int firstKey = -1, seen = 0;
};

// Which keys each arpeggiator listens to, drawn above the keyboard.
class Ranges : public juce::Component {
public:
    Ranges(TwinProcessor& p, juce::MidiKeyboardComponent& k) : proc(p), keys(k) {}
    void paint(juce::Graphics& g) override {
        for (int a = 0; a < twin::kArps; ++a) {
            if (value(proc.apvts, ids::arp(a, ids::on)) == 0) continue;
            const int lo = value(proc.apvts, ids::arp(a, ids::low)), hi = value(proc.apvts, ids::arp(a, ids::high));
            if (hi < lo || hi < 36 || lo > 96) continue;
            const float x0 = keys.getKeyStartPosition(juce::jlimit(36, 96, lo));
            const float x1 = hi >= 96 ? (float) getWidth() : keys.getKeyStartPosition(juce::jlimit(36, 96, hi + 1));
            g.setColour(pal::arp(a));
            g.fillRoundedRectangle(x0 + 1.f, (float) a * 6.f, juce::jmax(3.f, x1 - x0 - 2.f), 4.f, 2.f);
        }
    }
private:
    TwinProcessor& proc;
    juce::MidiKeyboardComponent& keys;
};

class DragMidi : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragMidi(TwinProcessor& p) : proc(p) {
        setTooltip("Drag into a clip slot: the last chord you played, run through both arpeggiators, as a MIDI clip.");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::amber);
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
    TwinProcessor& proc;
    bool dragging = false;
};
} // namespace

class TwinEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::rotarySliderFillColourId, pal::amber);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::amber);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::amber);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::bg);
        setColour(juce::TextButton::buttonColourId, pal::cell);
        setColour(juce::TextButton::buttonOnColourId, pal::amber);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::TooltipWindow::backgroundColourId, pal::panel);
        setColour(juce::TooltipWindow::textColourId, pal::text);
        setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::amber);
        setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::amber.withAlpha(0.35f));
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
        g.setColour(s.isEnabled() ? s.findColour(juce::Slider::rotarySliderFillColourId) : pal::line);
        g.strokePath(value, stroke);
        g.setColour(pal::text);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class TwinEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(TwinProcessor& p)
        : proc(p), dragMidi(p), laneA(p, 0), laneB(p, 1),
          midiOut(p.apvts, ids::midiOut, "MIDI OUT", "Send the notes to other tracks.", pal::amber),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the notes play another instrument.", pal::amber),
          bars(p.apvts, ids::exportBars, "BARS", "Length of the dragged MIDI clip."),
          volume(p.apvts, ids::synthVol, "VOLUME", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard),
          ranges(p, keys)
    {
        bars.asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        layer.setTooltip("Both arpeggiators listen to the whole keyboard.");
        split.setTooltip("A takes the keys below C3, B takes C3 and up. Fine-tune with From and To.");
        layer.onClick = [this] { ranged(0, 127, 0, 127); };
        split.onClick = [this] { ranged(0, 59, 60, 127); };
        keys.setKeyWidth(780.f / 36.f - 0.4f);
        keys.setAvailableRange(36, 96);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setOctaveForMiddleC(3);
        keys.setWantsKeyboardFocus(false);
        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &layer, &split, &midiOut, &bars, &dragMidi,
                 &laneA, &laneB, &synthOn, &volume, &tone, &decay, &keys, &ranges })
            addAndMakeVisible(c);
        startTimerHz(30);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setFont(font(24.f, true));
        g.setColour(pal::amber);
        g.drawText("TWIN", 16, 8, 66, 34, juce::Justification::centredLeft);
        g.setColour(pal::sky);
        g.drawText("ARP", 84, 8, 60, 34, juce::Justification::centredLeft);
    }
    void resized() override {
        prev.setBounds(160, 12, 30, 28);
        presets.setBounds(194, 12, 250, 28);
        next.setBounds(448, 12, 30, 28);
        layer.setBounds(500, 12, 72, 28);
        split.setBounds(576, 12, 72, 28);
        midiOut.setBounds(766, 12, 90, 28);
        bars.setBounds(864, 4, 80, 40);
        dragMidi.setBounds(956, 12, 112, 28);
        laneA.setBounds(10, 52, 1060, 260);
        laneB.setBounds(10, 320, 1060, 260);
        ranges.setBounds(10, 588, 780, 12);
        keys.setBounds(10, 602, 780, 112);
        synthOn.setBounds(820, 592, 230, 26);
        volume.setBounds(820, 626, 70, 90);
        tone.setBounds(900, 626, 70, 90);
        decay.setBounds(980, 626, 70, 90);
    }

private:
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void ranged(int aLow, int aHigh, int bLow, int bHigh) {
        setValue(proc.apvts, ids::arp(0, ids::low), aLow);
        setValue(proc.apvts, ids::arp(0, ids::high), aHigh);
        setValue(proc.apvts, ids::arp(1, ids::low), bLow);
        setValue(proc.apvts, ids::arp(1, ids::high), bHigh);
    }
    void timerCallback() override {
        laneA.refresh();
        laneB.refresh();
        ranges.repaint();
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
    }

    TwinProcessor& proc;
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, layer { "LAYER" }, split { "SPLIT" };
    DragMidi dragMidi;
    Lane laneA, laneB;
    Toggle midiOut, synthOn;
    Knob bars, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
    Ranges ranges;
};

TwinEditor::TwinEditor(TwinProcessor& p)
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

TwinEditor::~TwinEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void TwinEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void TwinEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
