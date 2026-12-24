#include "PluginEditor.h"
#include "../Presets.h"

namespace {
namespace pal {
const juce::Colour bg     { 0xff0d1b1e };
const juce::Colour panel  { 0xff14272b };
const juce::Colour cell   { 0xff1f383d };
const juce::Colour line   { 0xff345258 };
const juce::Colour brass  { 0xffe8b95a };
const juce::Colour sea    { 0xff5fe0c0 };
const juce::Colour text   { 0xffeef6f3 };
const juce::Colour dim    { 0xff86a5a5 };
}
const char* const kNoteNames[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
using State = juce::AudioProcessorValueTreeState;
bool bit(const std::array<std::atomic<uint64_t>, 2>& m, int n) { return (m[(size_t) (n / 64)].load() >> (n % 64)) & 1; }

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
            g.setColour((i == selected ? pal::brass : pal::cell).withMultipliedAlpha(isEnabled() ? 1.f : 0.4f));
            g.fillRoundedRectangle(r, 4.f);
            g.setColour((i == selected ? pal::bg : pal::text).withMultipliedAlpha(isEnabled() ? 1.f : 0.4f));
            g.setFont(font(12.5f, true));
            g.drawText(names[i], r, juce::Justification::centred);
        }
    }
    void enablementChanged() override { repaint(); }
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

class Bar : public juce::Component {
public:
    Bar(State& s, const juce::String& id, const juce::String& title, const juce::String& help)
        : caption(title), attachment(*s.getParameter(id), slider) {
        slider.setSliderStyle(juce::Slider::LinearBar);
        slider.setTooltip(help);
        slider.updateText();
        addAndMakeVisible(slider);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::dim);
        g.setFont(font(10.5f, true));
        g.drawText(caption, getLocalBounds().removeFromTop(13), juce::Justification::centredLeft);
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(14)); }
    void parentHierarchyChanged() override { slider.sendLookAndFeelChange(); }
    juce::Slider slider;
private:
    juce::String caption;
    juce::SliderParameterAttachment attachment;
};

// Held down by the mouse; also lights when a key switch or automation holds it.
class Momentary : public juce::Component, public juce::SettableTooltipClient {
public:
    Momentary(State& s, const juce::String& id, const juce::String& t, const juce::String& sub,
              const std::atomic<bool>& lit, const juce::String& help)
        : param(*s.getParameter(id)), title(t), subtitle(sub), live(lit) { setTooltip(help); }
    ~Momentary() override { release(); }
    void paint(juce::Graphics& g) override {
        const bool held = down || live.load() || param.getValue() > 0.5f;
        g.setColour(held ? pal::sea : pal::cell);
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 8.f);
        g.setColour(held ? pal::bg : pal::text);
        g.setFont(font(17.f, true));
        g.drawText(title, getLocalBounds().withTrimmedBottom(16), juce::Justification::centred);
        g.setColour(held ? pal::bg : pal::dim);
        g.setFont(font(11.f));
        g.drawText(subtitle, getLocalBounds().withTrimmedTop(24), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent&) override {
        down = true;
        param.beginChangeGesture();
        param.setValueNotifyingHost(1.f);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { release(); }
private:
    void release() {
        if (!down) return;
        down = false;
        param.setValueNotifyingHost(0.f);
        param.endChangeGesture();
        repaint();
    }
    juce::RangedAudioParameter& param;
    juce::String title, subtitle;
    const std::atomic<bool>& live;
    bool down = false;
};

// The twelve notes as a dial, key at the top. The shape inside is the scale.
class Dial : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit Dial(KeyProcessor& p) : proc(p) {
        setTooltip("Click a note to add or remove it (this makes a custom scale). Right-click a note to make it the key.");
    }
    void paint(juce::Graphics& g) override {
        const auto s = proc.buildSettings();
        const uint16_t mask = kk::scaleMask(s);
        std::array<bool, 12> held {}, sounding {};
        for (int n = 0; n < 128; ++n) {
            if (bit(proc.uiIn, n)) held[(size_t) (n % 12)] = true;
            if (bit(proc.uiOut, n)) sounding[(size_t) (n % 12)] = true;
        }
        const auto c = getLocalBounds().toFloat().getCentre();
        g.setColour(pal::line);
        g.drawEllipse(juce::Rectangle<float>(radius() * 2.f, radius() * 2.f).withCentre(c), 1.5f);

        juce::Path shape;
        bool started = false;
        for (int i = 0; i < 12; ++i)
            if ((mask >> i) & 1) {
                if (!started) shape.startNewSubPath(at(i)); else shape.lineTo(at(i));
                started = true;
            }
        shape.closeSubPath();
        g.setColour(pal::brass.withAlpha(0.14f));
        g.fillPath(shape);
        g.setColour(pal::brass.withAlpha(0.6f));
        g.strokePath(shape, juce::PathStrokeType(1.5f));

        for (int i = 0; i < 12; ++i) {
            const int pc = (s.key + i) % 12;
            const bool in = (mask >> i) & 1;
            const auto p = at(i);
            const auto node = juce::Rectangle<float>(38.f, 38.f).withCentre(p);
            if (sounding[(size_t) pc]) { g.setColour(pal::sea.withAlpha(0.35f)); g.fillEllipse(node.expanded(7.f)); }
            g.setColour(sounding[(size_t) pc] ? pal::sea : in ? pal::brass : pal::cell);
            g.fillEllipse(node);
            if (i == 0) { g.setColour(pal::text); g.drawEllipse(node.expanded(3.f), 2.f); }
            if (held[(size_t) pc]) { g.setColour(pal::text); g.drawEllipse(node.reduced(4.f), 2.f); }
            g.setColour(in || sounding[(size_t) pc] ? pal::bg : pal::dim);
            g.setFont(font(13.5f, true));
            g.drawText(kNoteNames[pc], node, juce::Justification::centred);
        }
        const auto mid = juce::Rectangle<float>(150.f, 52.f).withCentre(c);
        g.setColour(pal::text);
        g.setFont(font(28.f, true));
        g.drawText(kNoteNames[s.key], mid.withHeight(32.f), juce::Justification::centred);
        g.setColour(pal::brass);
        g.setFont(font(13.f, true));
        g.drawText(s.scale == kk::kCustom ? "Custom" : kk::kScales[s.scale].name,
                   mid.withTrimmedTop(32.f), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int key = proc.buildSettings().key;
        for (int i = 0; i < 12; ++i)
            if (at(i).getDistanceFrom(e.position) <= 23.f) {
                if (e.mods.isPopupMenu()) proc.setParam(ids::key, (float) ((key + i) % 12));
                else proc.toggleScaleNote(i);
                repaint();
                return;
            }
    }
private:
    float radius() const { return (float) juce::jmin(getWidth(), getHeight()) * 0.5f - 30.f; }
    juce::Point<float> at(int i) const {
        return getLocalBounds().toFloat().getCentre().getPointOnCircumference(
            radius(), (float) i * juce::MathConstants<float>::twoPi / 12.f);
    }
    KeyProcessor& proc;
};

// What you are holding against what goes out, on one wide keyboard.
class Flow : public juce::Component {
public:
    explicit Flow(KeyProcessor& p) : proc(p) {}
    void paint(juce::Graphics& g) override {
        const auto s = proc.buildSettings();
        juce::StringArray in, out;
        for (int n = 0; n < 128; ++n) {
            const auto name = kNoteNames[n % 12] + juce::String(n / 12 - 2);   // middle C = C3, as in Live
            if (bit(proc.uiIn, n)) in.add(name);
            if (bit(proc.uiOut, n)) out.add(name);
        }
        auto area = getLocalBounds();
        auto top = area.removeFromTop(22);
        g.setFont(font(13.f, true));
        if (in.isEmpty()) {
            g.setColour(pal::dim);
            g.drawText("Play your controller or click the keys below", top, juce::Justification::centredLeft);
        } else {
            g.setColour(pal::text);
            g.drawText("IN  " + in.joinIntoString(" "), top.removeFromLeft(260), juce::Justification::centredLeft);
            g.setColour(pal::sea);
            g.drawText("OUT  " + (out.isEmpty() ? juce::String("(filtered)") : out.joinIntoString(" ")),
                       top, juce::Justification::centredLeft);
        }
        // A strip of every output note from C0 to B7, scale notes tinted.
        constexpr int lo = 24, num = 96;
        const float w = (float) area.getWidth() / (float) num;
        for (int i = 0; i < num; ++i) {
            const int n = lo + i;
            const auto r = juce::Rectangle<float>((float) area.getX() + (float) i * w, (float) area.getY() + 2.f,
                                                  w - 1.5f, (float) area.getHeight() - 4.f);
            g.setColour(bit(proc.uiOut, n) ? pal::sea
                        : !s.on || kk::inScale(n, s) ? pal::line : pal::cell.withMultipliedBrightness(0.8f));
            g.fillRoundedRectangle(r, 2.f);
            if (bit(proc.uiIn, n)) { g.setColour(pal::text); g.fillRect(r.withHeight(4.f)); }
        }
    }
private:
    KeyProcessor& proc;
};
} // namespace

class KeyEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, pal::line);
        setColour(juce::Slider::trackColourId, pal::line);
        setColour(juce::Slider::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::backgroundColourId, pal::cell);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::brass);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::brass);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::bg);
        setColour(juce::TextButton::buttonColourId, pal::cell);
        setColour(juce::TextButton::buttonOnColourId, pal::brass);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::TooltipWindow::backgroundColourId, pal::panel);
        setColour(juce::TooltipWindow::textColourId, pal::text);
        setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, pal::brass);
        setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, pal::brass.withAlpha(0.35f));
    }
};

class KeyEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(KeyProcessor& p)
        : proc(p), dial(p), flow(p),
          correct(p.apvts, ids::correct, { "Nearest", "Up", "Down", "Block" }),
          notes(p.apvts, ids::notes, { "1", "2", "3", "4", "5", "6" }, 1),
          inversion(p.apvts, ids::inversion, { "Root", "1st", "2nd", "3rd", "4th", "5th" }),
          voicing(p.apvts, ids::voicing, { "Close", "Open", "Drop 2", "Wide" }),
          on(p.apvts, ids::on, "ON", "Off passes your notes straight through."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the notes play another instrument."),
          chords(p.apvts, ids::chords, "CHORDS", "One key plays a chord from the scale."),
          octUp(p.apvts, ids::octUp, "+ OCTAVE UP", "Doubles your note an octave higher."),
          octDown(p.apvts, ids::octDown, "+ OCTAVE DOWN", "Doubles your note an octave lower."),
          colour(p.apvts, ids::colour, "+ COLOUR", "Adds an extension two chord steps above the top of the chord."),
          keySwitches(p.apvts, ids::keySwitches, "KEY SWITCHES", "Hold C0 for Alter, D0 for Sus, E0 for More."),
          alter(p.apvts, ids::alter, "ALTER", "step outside", p.uiAlter, "Hold: shifts the third by a semitone, out of the scale."),
          sus(p.apvts, ids::sus, "SUS", "suspend", p.uiSus, "Hold: the third moves up to the next scale note."),
          reach(p.apvts, ids::reach, "MORE", "one extra note", p.uiReach, "Hold: stacks one more note on the chord."),
          added(p.apvts, ids::added, "ADDED NOTE LEVEL", "Velocity of chord notes compared with the key you played."),
          channel(p.apvts, ids::channel, "OUTPUT CHANNEL", "MIDI output channel."),
          volume(p.apvts, ids::synthVol, "SYNTH VOLUME", "Preview synth volume."),
          tone(p.apvts, ids::tone, "TONE", "Preview synth brightness."),
          release(p.apvts, ids::release, "RELEASE", "Preview synth release."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        for (int i = 0; i < 12; ++i) keyBox.addItem(kNoteNames[i], i + 1);
        for (int i = 0; i < kk::kNumScales; ++i) scaleBox.addItem(kk::kScales[i].name, i + 1);
        scaleBox.addItem("Custom", kk::kCustom + 1);
        keyAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.apvts.getParameter(ids::key), keyBox);
        scaleAttachment = std::make_unique<juce::ComboBoxParameterAttachment>(*p.apvts.getParameter(ids::scale), scaleBox);
        learn.setTooltip("Hold some notes, then click: they become your custom scale.");
        learn.setWantsKeyboardFocus(false);
        learn.onClick = [this] { proc.learnHeldNotes(); };
        keys.setAvailableRange(36, 96);
        keys.setKeyWidth(896.f / 36.f - 0.2f);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setOctaveForMiddleC(3);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &on, &synthOn, &dial, &flow,
                 &keyBox, &scaleBox, &correct, &learn, &chords, &notes, &inversion, &voicing, &octUp, &octDown, &colour,
                 &alter, &sus, &reach, &keySwitches, &added, &channel, &volume, &tone, &release, &keys })
            addAndMakeVisible(c);
        startTimerHz(30);
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::text);
        g.setFont(font(24.f, true));
        g.drawText("KEY KEEPER", 16, 8, 220, 34, juce::Justification::centredLeft);
        g.setColour(pal::brass);
        g.fillRect(16, 42, 56, 3);
        g.setColour(pal::panel);
        g.fillRoundedRectangle(12.f, 56.f, 380.f, 434.f, 10.f);
        g.fillRoundedRectangle(402.f, 56.f, 506.f, 434.f, 10.f);
        g.setColour(pal::dim);
        g.setFont(font(10.5f, true));
        auto label = [&](const juce::String& t, int x, int y) { g.drawText(t, x, y, 240, 13, juce::Justification::centredLeft); };
        label("KEY", 24, 390);
        label("SCALE", 120, 390);
        label("WRONG NOTES", 24, 438);
        label("NOTES IN CHORD", 416, 108);
        label("INVERSION (lowest note)", 416, 158);
        label("VOICING", 416, 208);
        label("ADD", 416, 258);
        label("HOLD TO CHANGE THE CHORD", 416, 308);
    }

    void resized() override {
        prev.setBounds(250, 12, 30, 28);
        presets.setBounds(284, 12, 240, 28);
        next.setBounds(528, 12, 30, 28);
        synthOn.setBounds(690, 12, 140, 28);
        on.setBounds(838, 12, 70, 28);

        dial.setBounds(34, 58, 336, 328);
        keyBox.setBounds(24, 405, 86, 28);
        scaleBox.setBounds(120, 405, 260, 28);
        correct.setBounds(22, 453, 270, 28);
        learn.setBounds(298, 453, 82, 28);

        chords.setBounds(416, 68, 478, 32);
        notes.setBounds(414, 123, 482, 28);
        inversion.setBounds(414, 173, 482, 28);
        voicing.setBounds(414, 223, 482, 28);
        octUp.setBounds(416, 273, 152, 28);
        octDown.setBounds(579, 273, 152, 28);
        colour.setBounds(742, 273, 152, 28);
        alter.setBounds(414, 323, 161, 58);
        sus.setBounds(575, 323, 160, 58);
        reach.setBounds(735, 323, 161, 58);
        keySwitches.setBounds(416, 396, 152, 30);
        added.setBounds(579, 393, 152, 36);
        channel.setBounds(742, 393, 152, 36);
        volume.setBounds(416, 440, 152, 36);
        tone.setBounds(579, 440, 152, 36);
        release.setBounds(742, 440, 152, 36);

        flow.setBounds(16, 498, 888, 58);
        keys.setBounds(12, 562, 896, 68);
    }

private:
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void timerCallback() override {
        const bool chordsOn = proc.apvts.getRawParameterValue(ids::chords)->load() > 0.5f;
        for (auto* c : std::initializer_list<juce::Component*> { &notes, &inversion, &voicing, &octUp, &octDown, &colour,
                                                                &alter, &sus, &reach, &added })
            c->setEnabled(chordsOn);
        for (auto* c : std::initializer_list<juce::Component*> { &octUp, &octDown, &colour, &alter, &sus, &reach, &added })
            c->setAlpha(chordsOn ? 1.f : 0.4f);
        learn.setEnabled(proc.uiIn[0].load() != 0 || proc.uiIn[1].load() != 0);
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
        dial.repaint();
        flow.repaint();
        alter.repaint(); sus.repaint(); reach.repaint();
    }

    KeyProcessor& proc;
    juce::ComboBox presets, keyBox, scaleBox;
    juce::TextButton prev { "<" }, next { ">" }, learn { "LEARN" };
    Dial dial;
    Flow flow;
    Segments correct, notes, inversion, voicing;
    Toggle on, synthOn, chords, octUp, octDown, colour, keySwitches;
    Momentary alter, sus, reach;
    Bar added, channel, volume, tone, release;
    juce::MidiKeyboardComponent keys;
    std::unique_ptr<juce::ComboBoxParameterAttachment> keyAttachment, scaleAttachment;
};

KeyEditor::KeyEditor(KeyProcessor& p)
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

KeyEditor::~KeyEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void KeyEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void KeyEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
