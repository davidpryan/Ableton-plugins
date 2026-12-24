#include "PluginEditor.h"
#include "../Presets.h"
#include <cmath>

namespace {
namespace pal {
const juce::Colour bg     { 0xff0b1518 };
const juce::Colour panel  { 0xff132227 };
const juce::Colour cell   { 0xff1d333a };
const juce::Colour line   { 0xff2c4a53 };
const juce::Colour amber  { 0xffffb347 };
const juce::Colour aqua   { 0xff4fd8d0 };
const juce::Colour text   { 0xffeef7f6 };
const juce::Colour dim    { 0xff86a4a8 };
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
            g.setColour(i == selected ? pal::amber : pal::cell);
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

// The trail itself: one column per step, a dot at its pitch whose size is its velocity,
// a velocity bar underneath, and a lamp that mutes it.
class TrailView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit TrailView(TrailsProcessor& p) : proc(p) {
        setTooltip("Click a column to mute or unmute that step. YOU is the note you play; 1 to 16 are its repeats.");
        for (int i = 0; i < trails::kSteps; ++i) seen[(size_t) i] = p.uiFired[(size_t) i].load();
        startTimerHz(30);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.f);
        auto settings = proc.buildSettings();
        const bool echoing = proc.apvts.getRawParameterValue(ids::echoOn)->load() > 0.5f;
        for (int i = 0; i < trails::kSteps; ++i) settings.play[(size_t) i] = true;   // draw muted steps too
        const int note = proc.uiNote.load(), velocity = proc.uiVelocity.load();

        std::array<trails::Echo, trails::kSteps> echo {};
        int lo = note, hi = note;
        for (int i = 0; i <= settings.repeats; ++i) {
            echo[(size_t) i] = trails::echoOf(note, velocity, i, settings);
            lo = juce::jmin(lo, echo[(size_t) i].note);
            hi = juce::jmax(hi, echo[(size_t) i].note);
        }
        if (hi - lo < 24) { const int pad = (24 - (hi - lo)) / 2; lo -= pad; hi = lo + 24; }

        const float top = 30.f, bottom = (float) getHeight() - 112.f;
        auto at = [&](int i) {
            return juce::Point<float>(column(i).getCentreX(),
                                      bottom - (bottom - top) * (float) (echo[(size_t) i].note - lo) / (float) (hi - lo));
        };
        // the line of the played note
        const float base = at(0).y;
        g.setColour(pal::line.withAlpha(0.7f));
        for (float x = 14.f; x < (float) getWidth() - 14.f; x += 9.f) g.fillRect(x, base, 4.f, 1.f);

        for (int i = 1; i <= settings.repeats; ++i) {
            g.setColour(colourFor(i).withAlpha(0.35f));
            g.drawLine({ at(i - 1), at(i) }, 2.f);
        }
        const float barTop = bottom + 14.f, barBottom = (float) getHeight() - 52.f;
        for (int i = 0; i < trails::kSteps; ++i) {
            const auto col = column(i);
            const bool used = i <= settings.repeats;
            const bool on = proc.apvts.getRawParameterValue(ids::step(i))->load() > 0.5f || (i == 0 && !echoing);
            const float lit = glow[(size_t) i];
            const auto& e = echo[(size_t) i];
            const bool sounds = used && on && e.velocity >= 1 && e.note >= 0 && e.note <= 127;

            g.setColour(pal::cell.withAlpha(0.55f));
            g.fillRoundedRectangle(col.getCentreX() - 9.f, barTop, 18.f, barBottom - barTop, 3.f);
            if (used) {
                const float h = (barBottom - barTop) * (float) e.velocity / 127.f;
                g.setColour(colourFor(i).withAlpha(sounds ? 0.9f : 0.2f));
                g.fillRoundedRectangle(col.getCentreX() - 9.f, barBottom - h, 18.f, h, 3.f);

                const auto p = at(i);
                const float r = 3.f + 8.f * (float) e.velocity / 127.f;
                if (lit > 0.02f && sounds) {
                    g.setColour(colourFor(i).withAlpha(0.4f * lit));
                    g.fillEllipse(p.x - r - 8.f, p.y - r - 8.f, 2.f * r + 16.f, 2.f * r + 16.f);
                }
                g.setColour(colourFor(i));
                if (sounds) g.fillEllipse(p.x - r, p.y - r, 2.f * r, 2.f * r);
                else g.drawEllipse(p.x - r, p.y - r, 2.f * r, 2.f * r, 1.2f);
                if (e.note >= 0 && e.note <= 127) {
                    g.setColour(pal::dim.withAlpha(sounds ? 1.f : 0.45f));
                    g.setFont(font(10.5f));
                    g.drawText(juce::MidiMessage::getMidiNoteName(e.note, true, true, 3),
                               juce::Rectangle<float>(col.getX(), p.y - r - 15.f, col.getWidth(), 12.f), juce::Justification::centred);
                }
            }
            auto lamp = juce::Rectangle<float>(col.getCentreX() - 9.f, (float) getHeight() - 44.f, 18.f, 18.f);
            g.setColour(on ? colourFor(i).withAlpha(used ? 1.f : 0.3f) : pal::cell);
            g.fillEllipse(lamp);
            if (!on) { g.setColour(pal::dim.withAlpha(used ? 0.9f : 0.35f)); g.drawEllipse(lamp, 1.2f); }
            g.setColour(used ? pal::text : pal::dim.withAlpha(0.45f));
            g.setFont(font(10.5f, true));
            g.drawText(i == 0 ? juce::String("YOU") : juce::String(i),
                       juce::Rectangle<float>(col.getX(), (float) getHeight() - 22.f, col.getWidth(), 14.f), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = (int) std::floor(((float) e.x - 8.f) / columnWidth());
        if (i < 0 || i >= trails::kSteps) return;
        if (auto* param = proc.apvts.getParameter(ids::step(i))) {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getValue() > 0.5f ? 0.f : 1.f);
            param->endChangeGesture();
        }
        repaint();
    }
private:
    void timerCallback() override {
        for (int i = 0; i < trails::kSteps; ++i) {
            const auto n = proc.uiFired[(size_t) i].load();
            glow[(size_t) i] = n != seen[(size_t) i] ? 1.f : glow[(size_t) i] * 0.82f;
            seen[(size_t) i] = n;
        }
        repaint();
    }
    float columnWidth() const { return (float) (getWidth() - 16) / (float) trails::kSteps; }
    juce::Rectangle<float> column(int i) const { return { 8.f + (float) i * columnWidth(), 0.f, columnWidth(), (float) getHeight() }; }
    static juce::Colour colourFor(int i) { return i == 0 ? pal::text : pal::amber.interpolatedWith(pal::aqua, (float) (i - 1) / 15.f); }
    TrailsProcessor& proc;
    std::array<uint32_t, trails::kSteps> seen {};
    std::array<float, trails::kSteps> glow {};
};

class DragMidi : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit DragMidi(TrailsProcessor& p) : proc(p) {
        setTooltip("Drag into a clip slot: the last chord you played, with its trail, as a MIDI clip.");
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
    TrailsProcessor& proc;
    bool dragging = false;
};
} // namespace

class TrailsEditor::Look : public juce::LookAndFeel_V4 {
public:
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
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
        g.setColour(s.isEnabled() ? pal::amber : pal::line);
        g.strokePath(value, stroke);
        g.setColour(pal::text);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class TrailsEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(TrailsProcessor& p)
        : proc(p),
          view(p), dragMidi(p),
          curve(p.apvts, ids::curve, { "Even steps", "Compound" }),
          lengthMode(p.apvts, ids::lengthMode, { "As played", "Fixed" }),
          wave(p.apvts, ids::synthWave, { "Saw", "Square", "Tri" }),
          echoOn(p.apvts, ids::echoOn, "ECHO ON", "Off lets new notes pass straight through. Trails already started ring out."),
          sync(p.apvts, ids::sync, "SYNC", "Time the repeats in note values at Live's tempo. Off: milliseconds."),
          midiOut(p.apvts, ids::midiOut, "MIDI OUT", "Send the notes and their trails to other tracks."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the trail plays another instrument."),
          freeMs(p.apvts, ids::freeMs, "TIME", "Time between repeats when Sync is off. 0 stacks them into a chord."),
          repeats(p.apvts, ids::repeats, "REPEATS", "How many echoes follow each note."),
          velocity(p.apvts, ids::velocity, "VELOCITY", "Each repeat's velocity relative to the one before. Above 100% the trail swells."),
          pitch(p.apvts, ids::pitch, "PITCH", "Semitones added on every repeat."),
          gate(p.apvts, ids::gate, "LENGTH", "Fixed repeat length, as a share of the delay time."),
          channel(p.apvts, ids::outChannel, "CHANNEL", "MIDI output channel."),
          volume(p.apvts, ids::synthVol, "VOLUME", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        channel.asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        fill(rate, rateAttachment, ids::rate, rates::names, rates::kNum);
        fill(scale, scaleAttachment, ids::scale, scales::names, trails::kNumScales);
        fill(root, rootAttachment, ids::root, scales::roots, 12);
        keys.setKeyWidth(940.f / 36.f - 0.3f);
        keys.setAvailableRange(36, 96);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &dragMidi, &view, &curve, &lengthMode, &wave,
                 &echoOn, &sync, &midiOut, &synthOn, &rate, &scale, &root, &freeMs, &repeats, &velocity, &pitch, &gate, &channel,
                 &volume, &tone, &decay, &keys })
            addAndMakeVisible(c);
        startTimerHz(10);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::text);
        g.setFont(font(24.f, true));
        g.drawText("NOTE TRAILS", 16, 8, 220, 34, juce::Justification::centredLeft);
        for (int i = 0; i < 6; ++i) {           // a little fading trail under the name
            g.setColour(pal::amber.interpolatedWith(pal::aqua, (float) i / 5.f).withAlpha(1.f - 0.13f * (float) i));
            g.fillEllipse(17.f + 17.f * (float) i, 41.f, 7.f - (float) i * 0.8f, 7.f - (float) i * 0.8f);
        }
        g.setFont(font(11.f, true));
        auto panel = [&](juce::Rectangle<int> r, const juce::String& title) {
            g.setColour(pal::panel);
            g.fillRoundedRectangle(r.toFloat(), 8.f);
            g.setColour(pal::dim);
            g.drawText(title, r.getX() + 10, r.getY() + 8, r.getWidth() - 20, 14, juce::Justification::centredLeft);
        };
        panel({ 10, 364, 190, 130 }, "DELAY");
        panel({ 208, 364, 302, 130 }, "EACH REPEAT");
        panel({ 518, 364, 174, 130 }, "SCALE LOCK");
        panel({ 700, 364, 250, 130 }, "NOTE LENGTH");
        panel({ 10, 502, 940, 60 }, "PREVIEW");
    }

    void resized() override {
        prev.setBounds(250, 12, 30, 28);
        presets.setBounds(284, 12, 240, 28);
        next.setBounds(528, 12, 30, 28);
        echoOn.setBounds(578, 12, 90, 28);
        midiOut.setBounds(688, 12, 86, 28);
        channel.setBounds(780, 4, 52, 36);
        dragMidi.setBounds(842, 12, 108, 28);
        view.setBounds(10, 56, 940, 300);

        sync.setBounds(20, 392, 74, 28);
        rate.setBounds(20, 430, 94, 28);
        freeMs.setBounds(116, 386, 80, 100);

        repeats.setBounds(214, 386, 80, 80);
        velocity.setBounds(316, 386, 80, 80);
        pitch.setBounds(418, 386, 80, 80);
        curve.setBounds(268, 464, 176, 24);

        scale.setBounds(528, 396, 154, 28);
        root.setBounds(528, 436, 154, 28);

        lengthMode.setBounds(710, 404, 150, 28);
        gate.setBounds(866, 386, 76, 100);

        synthOn.setBounds(96, 518, 132, 28);
        wave.setBounds(244, 519, 170, 26);
        volume.setBounds(720, 500, 70, 62);
        tone.setBounds(796, 500, 70, 62);
        decay.setBounds(872, 500, 70, 62);
        keys.setBounds(10, 570, 940, 62);
    }

private:
    template <typename Names>
    void fill(juce::ComboBox& box, std::unique_ptr<juce::ComboBoxParameterAttachment>& attachment,
              const char* id, const Names& names, int count) {
        for (int i = 0; i < count; ++i) box.addItem(names[i], i + 1);
        attachment = std::make_unique<juce::ComboBoxParameterAttachment>(*proc.apvts.getParameter(id), box);
    }
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    float value(const char* id) const { return proc.apvts.getRawParameterValue(id)->load(); }
    void timerCallback() override {
        const bool synced = value(ids::sync) > 0.5f;
        rate.setEnabled(synced);
        freeMs.slider.setEnabled(!synced);
        gate.slider.setEnabled(value(ids::lengthMode) > 0.5f);
        root.setEnabled(value(ids::scale) > 0.5f);
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
    }

    TrailsProcessor& proc;
    juce::ComboBox presets, rate, scale, root;
    juce::TextButton prev { "<" }, next { ">" };
    TrailView view;
    DragMidi dragMidi;
    Segments curve, lengthMode, wave;
    Toggle echoOn, sync, midiOut, synthOn;
    Knob freeMs, repeats, velocity, pitch, gate, channel, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
    std::unique_ptr<juce::ComboBoxParameterAttachment> rateAttachment, scaleAttachment, rootAttachment;
};

TrailsEditor::TrailsEditor(TrailsProcessor& p)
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

TrailsEditor::~TrailsEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void TrailsEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void TrailsEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
