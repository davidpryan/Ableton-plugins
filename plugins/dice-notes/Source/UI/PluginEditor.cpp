#include "PluginEditor.h"
#include "../Presets.h"

namespace {
namespace pal {
const juce::Colour bg     { 0xff0f2a24 };   // table felt
const juce::Colour panel  { 0xff173a32 };
const juce::Colour cell   { 0xff24534a };
const juce::Colour line   { 0xff3a6d62 };
const juce::Colour red    { 0xffff6b5e };
const juce::Colour ivory  { 0xfff6efdc };
const juce::Colour gold   { 0xfff2c14e };
const juce::Colour dim    { 0xff93b5aa };
const juce::Colour text = ivory;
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
            g.setColour(i == selected ? pal::red : pal::cell);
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

// A drop-down bound to a choice parameter.
class Choice : public juce::ComboBox {
public:
    Choice(State& s, const juce::String& id, const juce::String& help) {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(s.getParameter(id))) addItemList(p->choices, 1);
        setTooltip(help);
        attachment = std::make_unique<juce::ComboBoxParameterAttachment>(*s.getParameter(id), *this);
    }
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

// A die face whose pips follow the chance of its column.
void drawDie(juce::Graphics& g, juce::Rectangle<float> r, float chance) {
    g.setColour(chance > 0.f ? pal::ivory : pal::cell);
    g.fillRoundedRectangle(r, 4.f);
    const int pips = chance <= 0.f ? 0 : juce::jlimit(1, 6, (int) std::ceil(chance * 6.f));
    static const int faces[7][6] = { { -1 }, { 4, -1 }, { 0, 8, -1 }, { 0, 4, 8, -1 }, { 0, 2, 6, 8, -1 },
                                     { 0, 2, 4, 6, 8, -1 }, { 0, 2, 3, 5, 6, 8 } };
    g.setColour(pal::bg);
    for (int i = 0; i < pips; ++i) {
        const int cellIndex = faces[pips][i];
        const float x = r.getX() + r.getWidth() * (0.25f + 0.25f * (float) (cellIndex % 3));
        const float y = r.getY() + r.getHeight() * (0.25f + 0.25f * (float) (cellIndex / 3));
        g.fillEllipse(x - 1.8f, y - 1.8f, 3.6f, 3.6f);
    }
}

// The eight conditional steps: lit steps let the note through.
class Steps : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit Steps(DiceProcessor& p) : proc(p) {
        setTooltip("Each note played moves one step on. Lit steps let it through; dark steps reject it.");
    }
    void paint(juce::Graphics& g) override {
        const bool active = value(ids::condOn) != 0;
        const int length = value(ids::condLength), now = proc.conditionStep();
        for (int i = 0; i < dice::kMaxSteps; ++i) {
            auto r = cellAt(i);
            const bool used = i < length, lit = value(ids::cond(i)) != 0;
            auto c = lit ? pal::gold : pal::cell;
            g.setColour(used && active ? c : c.withAlpha(0.3f));
            g.fillRoundedRectangle(r, 4.f);
            if (active && i == now) { g.setColour(pal::red); g.drawRoundedRectangle(r.reduced(1.f), 4.f, 2.5f); }
            g.setColour(lit && used && active ? pal::bg : pal::dim);
            g.setFont(font(11.f, true));
            g.drawText(juce::String(i + 1), r, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = juce::jlimit(0, 3, e.x * 4 / juce::jmax(1, getWidth()))
                    + 4 * juce::jlimit(0, 1, e.y * 2 / juce::jmax(1, getHeight()));
        if (auto* param = proc.apvts.getParameter(ids::cond(i))) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getValue() > 0.5f ? 0.f : 1.f);
            param->endChangeGesture();
        }
        repaint();
    }
private:
    int value(const juce::String& id) const { return juce::roundToInt(proc.apvts.getRawParameterValue(id)->load()); }
    juce::Rectangle<float> cellAt(int i) const {
        const float w = (float) getWidth() / 4.f, h = (float) getHeight() / 2.f;
        return juce::Rectangle<float>((float) (i % 4) * w, (float) (i / 4) * h, w, h).reduced(2.f);
    }
    DiceProcessor& proc;
};

// The last two bars: outlines are what you played, solid bars are what came out.
class Tape : public juce::Component, private juce::Timer {
public:
    explicit Tape(DiceProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override {
        const auto area = getLocalBounds().toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(area, 8.f);
        const double now = proc.beatNow(), span = 8.0, from = now - span;
        const auto records = proc.history();
        struct Bar { double start, end; int kind, note, velocity; };
        std::vector<Bar> bars;
        std::array<std::array<int, 128>, 3> open;
        for (auto& o : open) o.fill(-1);
        for (const auto& r : records) {
            int& slot = open[(size_t) juce::jlimit(0, 2, r.kind)][(size_t) r.note];
            if (slot >= 0) { bars[(size_t) slot].end = r.beat; slot = -1; }
            if (r.on) { slot = (int) bars.size(); bars.push_back({ r.beat, -1.0, r.kind, r.note, r.velocity }); }
        }
        int lo = 127, hi = 0;
        for (auto& b : bars) {
            if (b.end < 0.0) b.end = now;
            if (b.end >= from) { lo = juce::jmin(lo, b.note); hi = juce::jmax(hi, b.note); }
        }
        g.setFont(font(11.f, true));
        g.setColour(pal::dim);
        g.drawText("OUTLINE: PLAYED    SOLID: SENT    RED: REJECTED", getLocalBounds().reduced(12, 7), juce::Justification::topRight);
        g.drawText("TABLE", getLocalBounds().reduced(12, 7), juce::Justification::topLeft);
        if (hi < lo) {
            g.setFont(font(15.f));
            g.setColour(pal::dim);
            g.drawText("Play your controller, run a clip, or click the keys below", getLocalBounds(), juce::Justification::centred);
            return;
        }
        if (hi - lo < 14) { const int mid = (hi + lo) / 2; lo = mid - 7; hi = mid + 7; }
        const auto plot = area.reduced(10.f, 8.f).withTrimmedTop(16.f);
        const float row = plot.getHeight() / (float) (hi - lo + 1);
        g.reduceClipRegion(plot.expanded(0.f, 3.f).toNearestInt());
        for (const auto& b : bars) {
            if (b.end < from) continue;
            const float x = plot.getX() + plot.getWidth() * (float) ((b.start - from) / span);
            const float w = juce::jmax(3.f, plot.getWidth() * (float) ((b.end - b.start) / span));
            const float y = plot.getY() + row * (float) (hi - b.note);
            const juce::Rectangle<float> r(x, y, w, juce::jlimit(3.f, 9.f, row));
            if (b.kind == DiceProcessor::In) { g.setColour(pal::ivory.withAlpha(0.55f)); g.drawRoundedRectangle(r.expanded(1.f), 2.f, 1.f); }
            else {
                const auto c = b.kind == DiceProcessor::Out ? pal::gold : pal::red;
                g.setColour(c.withAlpha(0.35f + 0.65f * (float) b.velocity / 127.f));
                g.fillRoundedRectangle(r, 2.f);
            }
        }
    }
private:
    void timerCallback() override { repaint(); }
    DiceProcessor& proc;
};

class DragMidi : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragMidi(DiceProcessor& p) : proc(p) {
        setTooltip("Drag onto a track: the last few bars Dice Notes sent, as a MIDI clip.");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::gold);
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
    DiceProcessor& proc;
    bool dragging = false;
};

constexpr int columnX(int i) { return 10 + i * 157; }
} // namespace

class DiceEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::gold);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::gold);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::bg);
        setColour(juce::TextButton::buttonColourId, pal::cell);
        setColour(juce::TextButton::buttonOnColourId, pal::red);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::TooltipWindow::backgroundColourId, pal::panel);
        setColour(juce::TooltipWindow::textColourId, pal::text);
        setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::red);
        setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::red.withAlpha(0.35f));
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
        g.setColour(s.isEnabled() ? pal::gold : pal::line);
        g.strokePath(value, stroke);
        g.setColour(s.isEnabled() ? pal::text : pal::line);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class DiceEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(DiceProcessor& p)
        : proc(p),
          tape(p), steps(p), dragMidi(p),
          repeat(p.apvts, ids::repeatMode, { "Free", "Song Position", "Note Order" }),
          octRange(p.apvts, ids::octaveRange, { "1", "2", "3", "4" }, 1),
          wave(p.apvts, ids::synthWave, { "Saw", "Square", "Tri" }),
          key(p.apvts, ids::key, "Key the random pitches stay in."),
          scale(p.apvts, ids::scale, "Scale the random pitches stay in."),
          condReset(p.apvts, ids::condReset, "When the steps start again from 1."),
          pitchMode(p.apvts, ids::pitchMode, "Around the played note, anywhere between two notes, or one fixed note."),
          octDir(p.apvts, ids::octaveDir, "Which way octave jumps go."),
          velMode(p.apvts, ids::velMode, "Offset the played velocity, pick between two values, or fix it."),
          lenMode(p.apvts, ids::lenMode, "Set To and Between replace the length. Stretch adds up to A. Shorten cuts off at A."),
          lenA(p.apvts, ids::lenA, "Length A"),
          lenB(p.apvts, ids::lenB, "Length B (Between only)"),
          diceOn(p.apvts, ids::diceOn, "DICE ON", "Off passes your notes straight through."),
          sync(p.apvts, ids::syncChance, "SYNC CHANCE", "One roll decides pitch, octave, velocity, timing and length together."),
          chord(p.apvts, ids::chordAsOne, "CHORDS AS ONE", "Notes struck together play or drop together."),
          snapAll(p.apvts, ids::snapAll, "SNAP ALL", "Also move unchanged notes into the scale."),
          cond(p.apvts, ids::condOn, "CONDITIONAL", "Let notes through by their place in a repeating pattern."),
          midiOut(p.apvts, ids::midiOut, "MIDI OUT", "Send the notes to other tracks."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the notes play another instrument."),
          seed(p.apvts, ids::seed, "SEED", "With Song Position or Note Order, the same seed gives the same result."),
          playChance(p.apvts, ids::playChance, "PLAY CHANCE", "Chance that a note sounds at all."),
          pitchChance(p.apvts, ids::pitchChance, "CHANCE", "Chance that a note's pitch is changed."),
          octChance(p.apvts, ids::octaveChance, "CHANCE", "Chance that a note jumps octaves."),
          velChance(p.apvts, ids::velChance, "CHANCE", "Chance that a note's velocity is changed."),
          timeChance(p.apvts, ids::timeChance, "CHANCE", "Chance that a note is delayed."),
          lenChance(p.apvts, ids::lenChance, "CHANCE", "Chance that a note's length is changed."),
          pitchRange(p.apvts, ids::pitchRange, "RANGE", "Semitones above and below the played note."),
          pitchLow(p.apvts, ids::pitchLow, "LOW", "Lowest random note."),
          pitchHigh(p.apvts, ids::pitchHigh, "HIGH", "Highest random note."),
          pitchNote(p.apvts, ids::pitchNote, "NOTE", "Every changed note becomes this one."),
          velRange(p.apvts, ids::velRange, "OFFSET", "Most added to or taken from the velocity."),
          velLow(p.apvts, ids::velLow, "LOW", "Lowest velocity."),
          velHigh(p.apvts, ids::velHigh, "HIGH", "Highest velocity."),
          velValue(p.apvts, ids::velValue, "VALUE", "Velocity of every changed note."),
          timeMs(p.apvts, ids::timeMs, "UP TO", "Longest delay. Notes are only ever moved later."),
          condLength(p.apvts, ids::condLength, "STEPS", "Number of conditional steps."),
          reject(p.apvts, ids::rejectChannel, "REJECTS TO", "Send dropped notes to this MIDI channel instead."),
          channel(p.apvts, ids::outChannel, "CHANNEL", "MIDI output channel."),
          bars(p.apvts, ids::exportBars, "BARS", "Length of the dragged MIDI clip."),
          volume(p.apvts, ids::synthVol, "VOL", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        for (auto* k : { &seed, &condLength, &reject, &channel, &bars }) k->asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        roll.setTooltip("Pick a new seed.");
        roll.onClick = [this] {
            if (auto* s = proc.apvts.getParameter(ids::seed)) {
                s->beginChangeGesture();
                s->setValueNotifyingHost(juce::Random::getSystemRandom().nextFloat());
                s->endChangeGesture();
            }
        };
        keys.setKeyWidth(640.f / 29.f - 0.3f);
        keys.setAvailableRange(36, 84);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &dragMidi, &tape, &steps,
                 &repeat, &octRange, &wave, &key, &scale, &condReset, &pitchMode, &octDir, &velMode, &lenMode, &lenA, &lenB,
                 &diceOn, &sync, &chord, &snapAll, &cond, &midiOut, &synthOn, &roll, &seed, &playChance, &pitchChance,
                 &octChance, &velChance, &timeChance, &lenChance, &pitchRange, &pitchLow, &pitchHigh, &pitchNote,
                 &velRange, &velLow, &velHigh, &velValue, &timeMs, &condLength, &reject, &channel, &bars,
                 &volume, &tone, &decay, &keys })
            addAndMakeVisible(c);
        startTimerHz(15);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::ivory);
        g.setFont(font(24.f, true));
        g.drawText("DICE NOTES", 16, 8, 200, 34, juce::Justification::centredLeft);
        g.setColour(pal::red);
        g.fillRect(16, 42, 56, 3);
        auto panel = [&](juce::Rectangle<int> r) { g.setColour(pal::panel); g.fillRoundedRectangle(r.toFloat(), 8.f); };
        panel({ 10, 54, 940, 58 });
        static const char* titles[] = { "PLAY", "PITCH", "OCTAVE", "VELOCITY", "TIMING", "LENGTH" };
        static const char* chances[] = { ids::playChance, ids::pitchChance, ids::octaveChance, ids::velChance, ids::timeChance, ids::lenChance };
        for (int i = 0; i < 6; ++i) {
            panel({ columnX(i), 118, 151, 308 });
            drawDie(g, { (float) columnX(i) + 10.f, 126.f, 20.f, 20.f }, proc.apvts.getRawParameterValue(chances[i])->load());
            g.setColour(pal::ivory);
            g.setFont(font(13.f, true));
            g.drawText(titles[i], columnX(i) + 38, 126, 100, 20, juce::Justification::centredLeft);
        }
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        auto label = [&](const juce::String& t, int x, int y, int w) { g.drawText(t, x, y, w, 14, juce::Justification::centredLeft); };
        label("REPEAT", 22, 60, 100);
        label("KEY", 560, 60, 40);
        label("SCALE", 640, 60, 60);
        label("RESET", columnX(0) + 60, 336, 60);
        label("JUMP UP TO (OCTAVES)", columnX(2) + 8, 304, 140);
        label("A", columnX(5) + 8, 312, 20);
        label("B", columnX(5) + 8, 352, 20);
        g.setFont(font(11.f));
        g.drawFittedText("Notes are only ever delayed, never early.", columnX(4) + 10, 350, 131, 40, juce::Justification::centred, 2);
    }

    void resized() override {
        prev.setBounds(232, 12, 30, 28);
        presets.setBounds(266, 12, 230, 28);
        next.setBounds(500, 12, 30, 28);
        diceOn.setBounds(546, 12, 82, 28);
        midiOut.setBounds(636, 12, 82, 28);
        channel.setBounds(722, 4, 60, 36);
        bars.setBounds(786, 4, 52, 36);
        dragMidi.setBounds(842, 12, 108, 28);

        repeat.setBounds(20, 76, 270, 28);
        seed.setBounds(296, 58, 60, 46);
        roll.setBounds(362, 76, 54, 28);
        sync.setBounds(424, 62, 126, 21);
        chord.setBounds(424, 86, 126, 21);
        key.setBounds(558, 76, 72, 28);
        scale.setBounds(638, 76, 190, 28);
        snapAll.setBounds(838, 76, 102, 28);

        for (int i = 0; i < 6; ++i) {
            Knob* chanceKnobs[] = { &playChance, &pitchChance, &octChance, &velChance, &timeChance, &lenChance };
            chanceKnobs[i]->setBounds(columnX(i) + 33, 148, 84, 100);
        }
        cond.setBounds(columnX(0) + 8, 254, 135, 22);
        steps.setBounds(columnX(0) + 6, 280, 139, 54);
        condLength.setBounds(columnX(0) + 8, 334, 46, 40);
        reject.setBounds(columnX(0) + 8, 380, 135, 42);
        condReset.setBounds(columnX(0) + 56, 350, 89, 24);

        pitchMode.setBounds(columnX(1) + 8, 260, 135, 26);
        pitchRange.setBounds(columnX(1) + 40, 300, 70, 100);
        pitchNote.setBounds(columnX(1) + 40, 300, 70, 100);
        pitchLow.setBounds(columnX(1) + 6, 300, 68, 100);
        pitchHigh.setBounds(columnX(1) + 76, 300, 68, 100);

        octDir.setBounds(columnX(2) + 8, 260, 135, 26);
        octRange.setBounds(columnX(2) + 7, 322, 137, 28);

        velMode.setBounds(columnX(3) + 8, 260, 135, 26);
        velRange.setBounds(columnX(3) + 40, 300, 70, 100);
        velValue.setBounds(columnX(3) + 40, 300, 70, 100);
        velLow.setBounds(columnX(3) + 6, 300, 68, 100);
        velHigh.setBounds(columnX(3) + 76, 300, 68, 100);

        timeMs.setBounds(columnX(4) + 40, 250, 70, 96);

        lenMode.setBounds(columnX(5) + 8, 260, 135, 26);
        lenA.setBounds(columnX(5) + 28, 306, 115, 26);
        lenB.setBounds(columnX(5) + 28, 346, 115, 26);

        tape.setBounds(10, 432, 940, 126);
        synthOn.setBounds(10, 566, 130, 24);
        wave.setBounds(9, 598, 132, 26);
        volume.setBounds(146, 564, 52, 90);
        tone.setBounds(200, 564, 52, 90);
        decay.setBounds(254, 564, 52, 90);
        keys.setBounds(312, 566, 638, 86);
    }

private:
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void timerCallback() override {
        auto value = [this](const char* id) { return juce::roundToInt(proc.apvts.getRawParameterValue(id)->load()); };
        const int pm = value(ids::pitchMode), vm = value(ids::velMode), lm = value(ids::lenMode);
        pitchRange.setVisible(pm == 0);
        pitchLow.setVisible(pm == 1);
        pitchHigh.setVisible(pm == 1);
        pitchNote.setVisible(pm == 2);
        velRange.setVisible(vm == 0);
        velLow.setVisible(vm == 1);
        velHigh.setVisible(vm == 1);
        velValue.setVisible(vm == 2);
        lenB.setEnabled(lm == 1);
        const bool seeded = value(ids::repeatMode) != 0;
        seed.setEnabled(seeded);
        roll.setEnabled(seeded);
        seed.setAlpha(seeded ? 1.f : 0.4f);
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
        steps.repaint();
        repaint(0, 118, 960, 34);   // the dice follow the chance knobs
    }

    DiceProcessor& proc;
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, roll { "ROLL" };
    Tape tape;
    Steps steps;
    DragMidi dragMidi;
    Segments repeat, octRange, wave;
    Choice key, scale, condReset, pitchMode, octDir, velMode, lenMode, lenA, lenB;
    Toggle diceOn, sync, chord, snapAll, cond, midiOut, synthOn;
    Knob seed, playChance, pitchChance, octChance, velChance, timeChance, lenChance, pitchRange, pitchLow, pitchHigh,
         pitchNote, velRange, velLow, velHigh, velValue, timeMs, condLength, reject, channel, bars, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
};

DiceEditor::DiceEditor(DiceProcessor& p)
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

DiceEditor::~DiceEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void DiceEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void DiceEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
