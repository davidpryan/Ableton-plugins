#include "PluginEditor.h"
#include "../Presets.h"
#include <cmath>

namespace {
namespace pal {
const juce::Colour bg     { 0xff0e1719 };
const juce::Colour panel  { 0xff162428 };
const juce::Colour cell   { 0xff21363b };
const juce::Colour line   { 0xff30494f };
const juce::Colour amber  { 0xffffb547 };
const juce::Colour sky    { 0xff5cc8ff };
const juce::Colour rose   { 0xffff6b81 };
const juce::Colour text   { 0xffecf5f3 };
const juce::Colour dim    { 0xff85a09f };
}
juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
using State = juce::AudioProcessorValueTreeState;
juce::String noteName(int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 3); }

int value(State& s, const juce::String& id) { return juce::roundToInt(s.getRawParameterValue(id)->load()); }
void setValue(State& s, const juce::String& id, int v) {
    if (auto* p = s.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1((float) v));
}
void gesture(State& s, const juce::String& id, bool begin) {
    if (auto* p = s.getParameter(id)) { if (begin) p->beginChangeGesture(); else p->endChangeGesture(); }
}

// A row of mutually exclusive buttons bound to a choice parameter.
class Segments : public juce::Component, public juce::SettableTooltipClient {
public:
    Segments(State& s, const juce::String& id, juce::StringArray labels, int columns = 0)
        : names(std::move(labels)), cols(columns > 0 ? columns : names.size()),
          attachment(*s.getParameter(id), [this](float v) { selected = juce::roundToInt(v); repaint(); }, nullptr) {
        attachment.sendInitialUpdate();
    }
    void paint(juce::Graphics& g) override {
        for (int i = 0; i < names.size(); ++i) {
            auto r = cellAt(i);
            g.setColour(i == selected ? pal::amber : pal::cell);
            g.fillRoundedRectangle(r, 4.f);
            g.setColour(i == selected ? pal::bg : pal::text);
            g.setFont(font(12.f, true));
            g.drawText(names[i], r, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (int i = 0; i < names.size(); ++i)
            if (cellAt(i).expanded(1.5f).contains(e.position)) attachment.setValueAsCompleteGesture((float) i);
    }
private:
    juce::Rectangle<float> cellAt(int i) const {
        const int rows = (names.size() + cols - 1) / cols;
        const float w = (float) getWidth() / (float) cols, h = (float) getHeight() / (float) rows;
        return { (float) (i % cols) * w + 1.5f, (float) (i / cols) * h + 1.f, w - 3.f, h - 2.f };
    }
    juce::StringArray names;
    int cols, selected = 0;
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
    // A draggable number box instead of a knob.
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

// Pitch across, velocity up. The sieve is a window on this map; every key press leaves a dot.
class NoteMap : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit NoteMap(ShaperProcessor& p) : proc(p) {
        setTooltip("Drag across the map to set the sieve's note and velocity window. Double-click to open it up again.");
        startTimerHz(30);
    }
    void paint(juce::Graphics& g) override {
        auto& s = proc.apvts;
        g.setColour(pal::panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.f);
        const auto p = plot();
        g.setColour(pal::line.withAlpha(0.6f));
        for (int n = 0; n <= 120; n += 12) {
            const float x = xFor((float) n);
            g.drawVerticalLine((int) x, p.getY(), p.getBottom());
            g.setColour(pal::dim);
            g.setFont(font(10.f));
            g.drawText(noteName(n), juce::Rectangle<float>(x - 16.f, p.getBottom() + 2.f, 32.f, 12.f), juce::Justification::centred);
            g.setColour(pal::line.withAlpha(0.6f));
        }
        const bool pitch = value(s, ids::pitchSieve) != 0, vel = value(s, ids::velSieve) != 0;
        const int lo = juce::jmin(value(s, ids::lowNote), value(s, ids::highNote)), hi = juce::jmax(value(s, ids::lowNote), value(s, ids::highNote));
        const int vlo = juce::jmin(value(s, ids::lowVel), value(s, ids::highVel)), vhi = juce::jmax(value(s, ids::lowVel), value(s, ids::highVel));
        const juce::Rectangle<float> columns { xFor((float) lo - 0.5f), p.getY(), xFor((float) hi + 0.5f) - xFor((float) lo - 0.5f), p.getHeight() };
        const juce::Rectangle<float> rows { p.getX(), yFor((float) vhi), p.getWidth(), juce::jmax(2.f, yFor((float) vlo) - yFor((float) vhi)) };
        const bool flipPitch = value(s, ids::pitchInvert) != 0, flipVel = value(s, ids::velInvert) != 0;
        if (pitch && vel && !flipPitch && !flipVel) strip(g, columns.getIntersection(rows), false);
        else {
            if (pitch) strip(g, columns, flipPitch);
            if (vel) strip(g, rows, flipVel);
        }

        const uint32_t count = proc.uiCount.load();
        const int shown = (int) juce::jmin<uint32_t>(count, ShaperProcessor::kTrail);
        for (int age = shown - 1; age >= 0; --age) {
            const uint64_t v = proc.uiTrail[(size_t) ((count - 1 - (uint32_t) age) % ShaperProcessor::kTrail)].load();
            const int in = (int) (v & 255), inVel = (int) ((v >> 8) & 255), out = (int) ((v >> 16) & 255) - 1, outVel = (int) ((v >> 24) & 255);
            const bool accepted = ((v >> 32) & 1) != 0;
            const float alpha = 1.f - 0.8f * (float) age / (float) ShaperProcessor::kTrail;
            const juce::Point<float> a(xFor((float) in), yFor((float) inVel));
            if (out >= 0 && accepted) {
                const juce::Point<float> b(xFor((float) out), yFor((float) outVel));
                g.setColour(pal::amber.withAlpha(alpha * 0.45f));
                g.drawLine({ a, b }, 1.2f);
                g.setColour(pal::amber.withAlpha(alpha));
                g.fillEllipse(b.x - 4.f, b.y - 4.f, 8.f, 8.f);
            }
            g.setColour((accepted ? pal::sky : pal::rose).withAlpha(alpha));
            g.drawEllipse(a.x - 4.5f, a.y - 4.5f, 9.f, 9.f, 2.f);
        }

        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText("NOTE MAP", 12, 7, 80, 14, juce::Justification::centredLeft);
        g.setFont(font(11.f));
        const juce::String window = (pitch ? noteName(lo) + " to " + noteName(hi) : juce::String("all notes"))
                                  + "   /   " + (vel ? "vel " + juce::String(vlo) + " to " + juce::String(vhi) : juce::String("all velocities"));
        g.drawText(window, 90, 7, 270, 14, juce::Justification::centredLeft);
        legend(g, pal::sky, "in", getWidth() - 190);
        legend(g, pal::amber, "out", getWidth() - 142);
        legend(g, pal::rose, "sieved", getWidth() - 90);
        if (count == 0) {
            g.setColour(pal::dim);
            g.setFont(font(14.f));
            g.drawText("Play your controller or click the keys below", p.toNearestInt(), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override { startNote = noteAt(e.position.x); startVel = velAt(e.position.y); dragging = false; }
    void mouseDrag(const juce::MouseEvent& e) override {
        auto& s = proc.apvts;
        if (!dragging) {
            if (e.getDistanceFromDragStart() < 4) return;
            dragging = true;
            for (auto* id : bounds()) gesture(s, id, true);
            setValue(s, ids::pitchSieve, 1);
            setValue(s, ids::velSieve, 1);
        }
        const int n = noteAt(e.position.x), v = velAt(e.position.y);
        setValue(s, ids::lowNote, juce::jmin(n, startNote));
        setValue(s, ids::highNote, juce::jmax(n, startNote));
        setValue(s, ids::lowVel, juce::jmin(v, startVel));
        setValue(s, ids::highVel, juce::jmax(v, startVel));
    }
    void mouseUp(const juce::MouseEvent&) override {
        if (dragging) for (auto* id : bounds()) gesture(proc.apvts, id, false);
        dragging = false;
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        setValue(proc.apvts, ids::pitchSieve, 0);
        setValue(proc.apvts, ids::velSieve, 0);
    }
private:
    static std::array<const char*, 4> bounds() { return { ids::lowNote, ids::highNote, ids::lowVel, ids::highVel }; }
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedTop(26.f).withTrimmedBottom(18.f).reduced(14.f, 2.f); }
    float xFor(float note) const { return plot().getX() + plot().getWidth() * (note + 0.5f) / 128.f; }
    float yFor(float vel) const { return plot().getBottom() - plot().getHeight() * vel / 127.f; }
    int noteAt(float x) const { return juce::jlimit(0, 127, (int) ((x - plot().getX()) / plot().getWidth() * 128.f)); }
    int velAt(float y) const { return juce::jlimit(1, 127, juce::roundToInt((plot().getBottom() - y) / plot().getHeight() * 127.f)); }
    void strip(juce::Graphics& g, juce::Rectangle<float> r, bool inverted) const {
        g.setColour((inverted ? pal::rose : pal::sky).withAlpha(0.13f));
        g.fillRect(r);
        g.setColour((inverted ? pal::rose : pal::sky).withAlpha(0.8f));
        g.drawRect(r, 1.f);
    }
    void legend(juce::Graphics& g, juce::Colour c, const char* label, int x) const {
        g.setColour(c);
        g.fillEllipse((float) x, 10.f, 8.f, 8.f);
        g.setColour(pal::dim);
        g.setFont(font(11.f));
        g.drawText(label, x + 12, 7, 50, 14, juce::Justification::centredLeft);
    }
    ShaperProcessor& proc;
    int startNote = 0, startVel = 1;
    bool dragging = false;
};

// Velocity in (across) against velocity out (up): five points to drag, plus the result after add/fixed/scale.
class Curve : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit Curve(ShaperProcessor& p) : proc(p) {
        setTooltip("Drag the points to reshape your touch. Double-click for a straight line. The bright line is what comes out.");
        startTimerHz(20);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(pal::panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.f);
        const auto p = plot();
        g.setColour(pal::line);
        g.drawRect(p, 1.f);
        g.drawLine(p.getX(), p.getBottom(), p.getRight(), p.getY(), 1.f);
        const auto s = proc.buildSettings();
        juce::Path drawn, result;
        for (int v = 1; v <= 127; ++v) {
            const auto a = at((float) v, (float) shaper::curveValue(s.curve, v));
            const auto b = at((float) v, (float) shaper::shapeVelocity(s, v));
            if (v == 1) { drawn.startNewSubPath(a); result.startNewSubPath(b); }
            else { drawn.lineTo(a); result.lineTo(b); }
        }
        g.setColour(pal::dim.withAlpha(0.7f));
        g.strokePath(drawn, juce::PathStrokeType(1.5f));
        g.setColour(s.velOn ? pal::amber : pal::line.brighter(0.3f));
        g.strokePath(result, juce::PathStrokeType(2.5f));
        for (int i = 0; i < shaper::kCurvePoints; ++i) {
            const auto c = at((float) shaper::kCurveX[i], (float) s.curve[(size_t) i]);
            g.setColour(pal::text);
            g.fillEllipse(c.x - 4.f, c.y - 4.f, 8.f, 8.f);
        }
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText("VELOCITY CURVE", getLocalBounds().reduced(12, 7), juce::Justification::topLeft);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        point = 0;
        for (int i = 1; i < shaper::kCurvePoints; ++i)
            if (std::abs(at((float) shaper::kCurveX[i], 0.f).x - e.position.x) < std::abs(at((float) shaper::kCurveX[point], 0.f).x - e.position.x))
                point = i;
        gesture(proc.apvts, ids::curve(point), true);
        mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const auto p = plot();
        setValue(proc.apvts, ids::curve(point), juce::jlimit(1, 127, juce::roundToInt((p.getBottom() - e.position.y) / p.getHeight() * 127.f)));
        setValue(proc.apvts, ids::velOn, 1);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { gesture(proc.apvts, ids::curve(point), false); }
    void mouseDoubleClick(const juce::MouseEvent&) override {
        for (int i = 0; i < shaper::kCurvePoints; ++i) setValue(proc.apvts, ids::curve(i), shaper::kCurveX[i]);
    }
private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().withTrimmedTop(26.f).reduced(14.f, 8.f); }
    juce::Point<float> at(float in, float out) const {
        const auto p = plot();
        return { p.getX() + p.getWidth() * in / 127.f, p.getBottom() - p.getHeight() * out / 127.f };
    }
    ShaperProcessor& proc;
    int point = 0;
};
} // namespace

class ShaperEditor::Look : public juce::LookAndFeel_V4 {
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
        juce::Path track, arc;
        track.addCentredArc(c.x, c.y, radius, radius, 0.f, a0, a1, true);
        arc.addCentredArc(c.x, c.y, radius, radius, 0.f, a0, angle, true);
        const juce::PathStrokeType stroke(4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(pal::cell);
        g.strokePath(track, stroke);
        g.setColour(s.isEnabled() ? pal::amber : pal::line);
        g.strokePath(arc, stroke);
        g.setColour(s.isEnabled() ? pal::text : pal::dim);
        g.drawLine({ c, c.getPointOnCircumference(radius - 6.f, angle) }, 2.5f);
    }
};

class ShaperEditor::Content : public juce::Component, private juce::Timer {
public:
    explicit Content(ShaperProcessor& p)
        : proc(p), map(p), curve(p),
          order(p.apvts, ids::order, { "Sieve, then shape", "Shape, then sieve", "Shape sieved only" }),
          pitchMode(p.apvts, ids::pitchMode, { "Shift", "Fixed" }),
          velMode(p.apvts, ids::velMode, { "Add", "Fixed", "Scale" }),
          lengthMode(p.apvts, ids::lengthMode, { "At least", "At most", "Exactly" }, 1),
          priority(p.apvts, ids::priority, { "First", "Low", "High", "Last" }, 2),
          holdMode(p.apvts, ids::holdMode, { "Everything", "Latch", "Chord" }, 1),
          wave(p.apvts, ids::synthWave, { "Saw", "Sqr", "Tri" }),
          active(p.apvts, ids::active, "SHAPER ON", "Off passes your notes straight through."),
          pitchSieve(p.apvts, ids::pitchSieve, "BY PITCH", "Only notes inside the note window pass."),
          velSieve(p.apvts, ids::velSieve, "BY VELOCITY", "Only velocities inside the window pass."),
          pitchInvert(p.apvts, ids::pitchInvert, "FLIP", "Pass the notes outside the window instead."),
          velInvert(p.apvts, ids::velInvert, "FLIP", "Pass the velocities outside the window instead."),
          pitchOn(p.apvts, ids::pitchOn, "PITCH", "Transpose, or send every note to one pitch."),
          octaveOn(p.apvts, ids::octaveOn, "OCTAVE", "Jump whole octaves."),
          velOn(p.apvts, ids::velOn, "VELOCITY", "Curve, then add, fix or scale, then limit."),
          lengthOn(p.apvts, ids::lengthOn, "LENGTH", "Set how long notes last, following Live's tempo."),
          polyOn(p.apvts, ids::polyOn, "VOICES", "Limit how many notes sound at once."),
          holdOn(p.apvts, ids::holdOn, "HOLD", "Keep notes sounding after you let go."),
          nudgeOn(p.apvts, ids::nudgeOn, "DELAY", "Play the shaped notes a little late."),
          synthOn(p.apvts, ids::synthOn, "PREVIEW SYNTH", "Turn off when the notes play another instrument."),
          lowNote(p.apvts, ids::lowNote, "LOW NOTE", "Bottom of the note window."),
          highNote(p.apvts, ids::highNote, "HIGH NOTE", "Top of the note window."),
          lowVel(p.apvts, ids::lowVel, "SOFTEST", "Bottom of the velocity window."),
          highVel(p.apvts, ids::highVel, "HARDEST", "Top of the velocity window."),
          semitones(p.apvts, ids::semitones, "SEMITONES", "Transpose amount."),
          fixedNote(p.apvts, ids::fixedNote, "NOTE", "Every note becomes this one."),
          octave(p.apvts, ids::octave, "OCTAVES", "Octave shift."),
          velOffset(p.apvts, ids::velOffset, "AMOUNT", "Added to each velocity."),
          velFixed(p.apvts, ids::velFixed, "VALUE", "Every note gets this velocity."),
          velScale(p.apvts, ids::velScale, "PERCENT", "Velocity multiplier."),
          velFloor(p.apvts, ids::velFloor, "FLOOR", "No note leaves softer than this."),
          velCeiling(p.apvts, ids::velCeiling, "CEILING", "No note leaves harder than this."),
          length(p.apvts, ids::length, "NOTE VALUE", "Length, in note values at Live's tempo."),
          voices(p.apvts, ids::voices, "NOTES", "How many may sound together."),
          nudge(p.apvts, ids::nudgeMs, "TIME", "Delay in milliseconds."),
          channel(p.apvts, ids::outChannel, "OUT CH", "MIDI channel of the main output."),
          spill(p.apvts, ids::spillChannel, "SPILL CH", "Send sieved-out and over-limit notes to this channel instead of dropping them."),
          volume(p.apvts, ids::synthVol, "VOL", "Preview synth volume."),
          tone(p.apvts, ids::synthTone, "TONE", "Preview synth brightness."),
          decay(p.apvts, ids::synthDecay, "DECAY", "Preview synth decay."),
          keys(p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        channel.asNumberBox();
        spill.asNumberBox();
        for (int i = 0; i < factory::size(); ++i) presets.addItem(factory::name(i), i + 1);
        presets.setSelectedId(p.getPresetIndex() + 1, juce::dontSendNotification);
        presets.onChange = [this] { proc.setCurrentProgram(presets.getSelectedId() - 1); };
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        clear.onClick = [this] { proc.clearHeld(); };
        clear.setTooltip("Let go of everything Hold is keeping.");
        keys.setKeyWidth(960.f / 36.f - 0.5f);
        keys.setAvailableRange(36, 96);
        keys.setScrollButtonsVisible(false);
        keys.setLowestVisibleKey(36);
        keys.setWantsKeyboardFocus(false);

        for (auto* c : std::initializer_list<juce::Component*> { &presets, &prev, &next, &map, &curve, &order, &pitchMode, &velMode,
                 &lengthMode, &priority, &holdMode, &wave, &active, &pitchSieve, &velSieve, &pitchInvert, &velInvert, &pitchOn,
                 &octaveOn, &velOn, &lengthOn, &polyOn, &holdOn, &nudgeOn, &synthOn, &lowNote, &highNote, &lowVel, &highVel,
                 &semitones, &fixedNote, &octave, &velOffset, &velFixed, &velScale, &velFloor, &velCeiling, &length, &voices,
                 &nudge, &channel, &spill, &volume, &tone, &decay, &clear, &keys })
            addAndMakeVisible(c);
        startTimerHz(15);
        timerCallback();
    }
    ~Content() override { proc.keyboard.allNotesOff(0); }

    void paint(juce::Graphics& g) override {
        g.fillAll(pal::bg);
        g.setColour(pal::text);
        g.setFont(font(24.f, true));
        g.drawText("NOTE SHAPER", 16, 8, 220, 34, juce::Justification::centredLeft);
        g.setColour(pal::amber);
        g.fillRect(16, 42, 56, 3);
        g.setColour(pal::panel);
        g.fillRoundedRectangle(10.f, 260.f, 940.f, 98.f, 8.f);
        for (const auto& r : modules()) g.fillRoundedRectangle(r.toFloat(), 8.f);
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText("SIEVE", 22, 268, 80, 14, juce::Justification::centredLeft);
        g.drawText("ORDER", 584, 268, 80, 14, juce::Justification::centredLeft);
        g.drawText(juce::String(proc.uiSounding.load()) + " sounding", 584, 334, 356, 16, juce::Justification::centredRight);
    }

    void resized() override {
        prev.setBounds(250, 12, 30, 28);
        presets.setBounds(284, 12, 240, 28);
        next.setBounds(528, 12, 30, 28);
        channel.setBounds(690, 4, 56, 36);
        spill.setBounds(756, 4, 56, 36);
        active.setBounds(842, 12, 108, 28);

        map.setBounds(10, 56, 666, 196);
        curve.setBounds(686, 56, 264, 196);

        pitchSieve.setBounds(22, 288, 104, 26);
        pitchInvert.setBounds(22, 322, 104, 24);
        lowNote.setBounds(132, 266, 70, 86);
        highNote.setBounds(204, 266, 70, 86);
        velSieve.setBounds(300, 288, 104, 26);
        velInvert.setBounds(300, 322, 104, 24);
        lowVel.setBounds(410, 266, 70, 86);
        highVel.setBounds(482, 266, 70, 86);
        order.setBounds(582, 288, 358, 30);

        const auto m = modules();
        auto top = [&](int i) { return m[(size_t) i].reduced(8).removeFromTop(26); };
        auto body = [&](int i) { return m[(size_t) i].reduced(8).withTrimmedTop(32); };
        // pitch
        pitchOn.setBounds(top(0));
        { auto b = body(0); pitchMode.setBounds(b.removeFromTop(26)); b.removeFromTop(16); auto k = b.removeFromTop(100);
          semitones.setBounds(k); fixedNote.setBounds(k); }
        octaveOn.setBounds(top(1));
        octave.setBounds(body(1).withTrimmedTop(42).removeFromTop(100));
        // velocity: the wide module
        velOn.setBounds(top(2));
        { auto b = body(2); velMode.setBounds(b.removeFromTop(26)); b.removeFromTop(16); auto k = b.removeFromTop(100);
          const int w = k.getWidth() / 3; auto first = k.removeFromLeft(w);
          velOffset.setBounds(first); velFixed.setBounds(first); velScale.setBounds(first);
          velFloor.setBounds(k.removeFromLeft(w)); velCeiling.setBounds(k); }
        lengthOn.setBounds(top(3));
        { auto b = body(3); lengthMode.setBounds(b.removeFromTop(66)); length.setBounds(b.withTrimmedTop(2).removeFromTop(96)); }
        polyOn.setBounds(top(4));
        { auto b = body(4); priority.setBounds(b.removeFromTop(52)); voices.setBounds(b.withTrimmedTop(16).removeFromTop(96)); }
        holdOn.setBounds(top(5));
        { auto b = body(5); holdMode.setBounds(b.removeFromTop(84)); clear.setBounds(b.withTrimmedTop(36).removeFromTop(30)); }
        nudgeOn.setBounds(top(6));
        nudge.setBounds(body(6).withTrimmedTop(42).removeFromTop(100));

        keys.setBounds(10, 576, 672, 76);
        synthOn.setBounds(694, 576, 114, 30);
        wave.setBounds(693, 618, 116, 28);
        volume.setBounds(812, 576, 46, 76);
        tone.setBounds(858, 576, 46, 76);
        decay.setBounds(904, 576, 46, 76);
    }

private:
    // pitch, octave, velocity, length, voices, hold, delay
    static std::array<juce::Rectangle<int>, 7> modules() {
        constexpr int widths[7] = { 122, 92, 228, 126, 124, 122, 90 };
        std::array<juce::Rectangle<int>, 7> r;
        int x = 10;
        for (int i = 0; i < 7; ++i) { r[(size_t) i] = { x, 366, widths[i], 202 }; x += widths[i] + 6; }
        return r;
    }
    void step(int delta) {
        const int n = factory::size();
        proc.setCurrentProgram((proc.getPresetIndex() + delta + n) % n);
    }
    void timerCallback() override {
        auto on = [this](const char* id) { return value(proc.apvts, id) != 0; };
        const int pm = value(proc.apvts, ids::pitchMode), vm = value(proc.apvts, ids::velMode);
        semitones.setVisible(pm == 0);
        fixedNote.setVisible(pm == 1);
        velOffset.setVisible(vm == 0);
        velFixed.setVisible(vm == 1);
        velScale.setVisible(vm == 2);
        auto enable = [](std::initializer_list<Knob*> knobs, bool e) { for (auto* k : knobs) k->slider.setEnabled(e); };
        enable({ &lowNote, &highNote }, on(ids::pitchSieve));
        enable({ &lowVel, &highVel }, on(ids::velSieve));
        enable({ &semitones, &fixedNote }, on(ids::pitchOn));
        enable({ &octave }, on(ids::octaveOn));
        enable({ &velOffset, &velFixed, &velScale, &velFloor, &velCeiling }, on(ids::velOn));
        enable({ &length }, on(ids::lengthOn));
        enable({ &voices }, on(ids::polyOn));
        enable({ &nudge }, on(ids::nudgeOn));
        presets.setSelectedId(proc.getPresetIndex() + 1, juce::dontSendNotification);
        repaint(584, 334, 356, 16);
    }

    ShaperProcessor& proc;
    juce::ComboBox presets;
    juce::TextButton prev { "<" }, next { ">" }, clear { "CLEAR" };
    NoteMap map;
    Curve curve;
    Segments order, pitchMode, velMode, lengthMode, priority, holdMode, wave;
    Toggle active, pitchSieve, velSieve, pitchInvert, velInvert, pitchOn, octaveOn, velOn, lengthOn, polyOn, holdOn, nudgeOn, synthOn;
    Knob lowNote, highNote, lowVel, highVel, semitones, fixedNote, octave, velOffset, velFixed, velScale, velFloor, velCeiling,
         length, voices, nudge, channel, spill, volume, tone, decay;
    juce::MidiKeyboardComponent keys;
};

ShaperEditor::ShaperEditor(ShaperProcessor& p)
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

ShaperEditor::~ShaperEditor() {
    content.reset();
    tooltip.reset();
    setLookAndFeel(nullptr);
}

void ShaperEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void ShaperEditor::resized() {
    if (content == nullptr) return;
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
