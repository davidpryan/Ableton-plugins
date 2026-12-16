#include "PluginEditor.h"

namespace {

namespace pal {
const juce::Colour bg      { 0xff0e0d14 };
const juce::Colour panel   { 0xff17151f };
const juce::Colour panelHi { 0xff221f2d };
const juce::Colour line    { 0xff332f42 };
const juce::Colour accent  { 0xffffa94d };   // output notes
const juce::Colour voice   { 0xff58e6c1 };   // sung pitch
const juce::Colour violet  { 0xff9f86ff };
const juce::Colour red     { 0xffff5c7a };
const juce::Colour text    { 0xffece9f4 };
const juce::Colour dim     { 0xff8d88a0 };
}

juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }

const juce::Colour padColours[hm::kNumClasses] = { juce::Colour(0xffff7a59), juce::Colour(0xff6fb6ff), juce::Colour(0xfff2e05c), juce::Colour(0xffc58bff) };

// ------------------------------------------------------------------ look and feel
struct Look : juce::LookAndFeel_V4 {
    Look()
    {
        setColour(juce::ComboBox::backgroundColourId, pal::panelHi);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::dim);
        setColour(juce::PopupMenu::backgroundColourId, pal::panelHi);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::accent.withAlpha(0.3f));
        setColour(juce::PopupMenu::highlightedTextColourId, pal::text);
        setColour(juce::TextButton::buttonColourId, pal::panelHi);
        setColour(juce::TextButton::buttonOnColourId, pal::accent);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, pal::text);
        setColour(juce::TextEditor::backgroundColourId, pal::panelHi);
        setColour(juce::TextEditor::textColourId, pal::text);
        setColour(juce::AlertWindow::backgroundColourId, pal::panel);
        setColour(juce::AlertWindow::textColourId, pal::text);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(4.f);
        const float r = std::min(b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float ang = a0 + pos * (a1 - a0);
        juce::Path track, val;
        track.addCentredArc(c.x, c.y, r - 2.f, r - 2.f, 0.f, a0, a1, true);
        g.setColour(pal::line);
        g.strokePath(track, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float from = bipolar ? a0 + (float) ((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (a1 - a0) : a0;
        val.addCentredArc(c.x, c.y, r - 2.f, r - 2.f, 0.f, std::min(from, ang), std::max(from, ang), true);
        auto col = s.findColour(juce::Slider::rotarySliderFillColourId);
        g.setColour(col);
        g.strokePath(val, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(pal::panelHi);
        g.fillEllipse(c.x - r + 7.f, c.y - r + 7.f, (r - 7.f) * 2.f, (r - 7.f) * 2.f);
        g.setColour(pal::text);
        const juce::Point<float> tip(c.x + (r - 9.f) * std::sin(ang), c.y - (r - 9.f) * std::cos(ang));
        g.drawLine(juce::Line<float>(c.getPointOnCircumference(3.f, ang), tip), 2.f);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        const bool on = b.getToggleState();
        auto col = on ? b.findColour(juce::TextButton::buttonOnColourId) : b.findColour(juce::TextButton::buttonColourId);
        if (over) col = col.brighter(0.08f);
        if (down) col = col.darker(0.1f);
        g.setColour(col);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(on ? col.brighter(0.2f) : pal::line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return font(std::min(13.f, h * 0.55f), true); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13.f); }
    juce::Font getPopupMenuFont() override { return font(14.f); }
    juce::Font getLabelFont(juce::Label&) override { return font(12.f); }
};

// ------------------------------------------------------------------ controls
struct Knob : juce::Component {
    juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    Knob(juce::AudioProcessorValueTreeState& st, const char* id, const juce::String& name, juce::Colour c, const juce::String& help)
    {
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
        s.setColour(juce::Slider::rotarySliderFillColourId, c);
        s.setHelpText(help);
        s.setPopupDisplayEnabled(false, false, nullptr);
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId, pal::dim);
        label.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(s);
        addAndMakeVisible(label);
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(st, id, s);
        setHelpText(help);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(14));
        s.setBounds(r);
    }
};

struct Toggle : juce::TextButton {
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    Toggle(juce::AudioProcessorValueTreeState& st, const char* id, const juce::String& name, const juce::String& help)
        : juce::TextButton(name)
    {
        setClickingTogglesState(true);
        setHelpText(help);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(st, id, *this);
    }
};

struct Choice : juce::Component {
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    Choice(juce::AudioProcessorValueTreeState& st, const char* id, const juce::String& name, const juce::String& help)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*>(st.getParameter(id)))
            box.addItemList(p->choices, 1);
        box.setHelpText(help);
        label.setText(name, juce::dontSendNotification);
        label.setColour(juce::Label::textColourId, pal::dim);
        label.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(box);
        addAndMakeVisible(label);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(st, id, box);
        setHelpText(help);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(14));
        box.setBounds(r.removeFromTop(24));
    }
};

// ------------------------------------------------------------------ pitch display
struct PitchView : juce::Component {
    HumToMidiProcessor& proc;
    std::vector<hm::VisFrame> hist;
    size_t head = 0;
    static constexpr size_t kLen = 900;   // ~5 s of frames
    float centre = 60.f;
    int shownNote = -1;
    float shownMidi = -1.f;

    explicit PitchView(HumToMidiProcessor& p) : proc(p), hist(kLen)
    {
        setHelpText("Pitch view: the green line is the pitch you sing (after Octave and Transpose); orange bars are the MIDI notes sent. Shaded rows are notes in the selected scale.");
    }

    void push(const hm::VisFrame& f)
    {
        hist[head] = f;
        head = (head + 1) % kLen;
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(r, 8.f);
        auto area = r.reduced(8.f);
        auto keys = area.removeFromLeft(34.f);
        const float span = 26.f;
        // follow the voice smoothly
        float target = centre, sum = 0; int cnt = 0;
        for (size_t i = 0; i < kLen; i += 4) {
            const auto& f = hist[(head + i) % kLen];
            if (f.midi > 0) { sum += f.midi; ++cnt; }
        }
        if (cnt > 8) target = sum / cnt;
        centre += (target - centre) * 0.08f;
        const float lo = centre - span * 0.5f;
        auto yOf = [&](float m) { return area.getBottom() - (m - lo) / span * area.getHeight(); };
        const float rowH = area.getHeight() / span;

        const int key = juce::roundToInt(proc.apvts.getRawParameterValue(ids::key)->load());
        const auto scale = (hm::Scale) juce::roundToInt(proc.apvts.getRawParameterValue(ids::scale)->load());
        for (int n = (int) std::floor(lo) - 1; n <= (int) std::ceil(lo + span) + 1; ++n) {
            const float y = yOf((float) n + 0.5f);
            const bool black = juce::String("010100101010").substring(n % 12, n % 12 + 1) == "1";
            g.setColour(black ? juce::Colour(0xff2a2633) : juce::Colour(0xffd8d4e2));
            g.fillRect(keys.getX(), y, keys.getWidth() - 3.f, rowH - 1.f);
            if (n % 12 == 0) {
                g.setColour(pal::bg);
                g.setFont(font(9.f, true));
                g.drawText("C" + juce::String(n / 12 - 1), juce::Rectangle<float>(keys.getX(), y, keys.getWidth() - 5.f, rowH), juce::Justification::centredRight);
            }
            if (scale != hm::Scale::Chromatic && hm::inScale(n, key, scale)) {
                g.setColour(pal::panelHi.withAlpha(0.9f));
                g.fillRect(area.getX(), y, area.getWidth(), rowH - 1.f);
            }
            if (n % 12 == key) {
                g.setColour(pal::violet.withAlpha(0.25f));
                g.fillRect(area.getX(), y + rowH - 1.5f, area.getWidth(), 1.f);
            }
        }

        const float dx = area.getWidth() / (float) kLen;
        // output notes
        int runNote = -1; float runStart = 0;
        auto flush = [&](float xEnd) {
            if (runNote < 0) return;
            const float y = yOf((float) runNote + 0.5f);
            g.setColour(pal::accent.withAlpha(0.85f));
            g.fillRoundedRectangle(runStart, y + 1.f, std::max(2.f, xEnd - runStart), rowH - 3.f, 3.f);
        };
        for (size_t i = 0; i < kLen; ++i) {
            const auto& f = hist[(head + i) % kLen];
            const float x = area.getX() + i * dx;
            if (f.note != runNote) { flush(x); runNote = f.note; runStart = x; }
        }
        flush(area.getRight());
        // sung pitch line
        juce::Path p; bool drawing = false;
        for (size_t i = 0; i < kLen; ++i) {
            const auto& f = hist[(head + i) % kLen];
            const float x = area.getX() + i * dx;
            if (f.midi > 0) {
                const float y = juce::jlimit(area.getY(), area.getBottom(), yOf(f.midi));
                if (!drawing) { p.startNewSubPath(x, y); drawing = true; }
                else p.lineTo(x, y);
            } else drawing = false;
        }
        g.setColour(pal::voice);
        g.strokePath(p, juce::PathStrokeType(2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // beatbox hits as ticks along the bottom
        for (size_t i = 0; i < kLen; ++i) {
            const auto& f = hist[(head + i) % kLen];
            if (f.hit < 0) continue;
            const float x = area.getX() + i * dx;
            g.setColour(padColours[f.hit]);
            g.fillRoundedRectangle(x - 2.f, area.getBottom() - 14.f, 5.f, 12.f, 2.f);
        }

        // readout
        auto info = area.removeFromTop(48.f).removeFromLeft(220.f).translated(10.f, 4.f);
        g.setColour(pal::text);
        g.setFont(font(30.f, true));
        const juce::String nn = shownNote >= 0 ? juce::String(hm::noteName(shownNote)) + juce::String(shownNote / 12 - 1) : juce::String("--");
        g.drawText(nn, info.removeFromLeft(80.f), juce::Justification::centredLeft);
        g.setFont(font(13.f));
        g.setColour(pal::dim);
        if (shownMidi > 0) {
            const float cents = (shownMidi - std::round(shownMidi)) * 100.f;
            g.drawText("sung " + juce::String(hm::noteName((int) std::round(shownMidi))) + juce::String((int) std::round(shownMidi) / 12 - 1)
                       + (cents >= 0 ? "  +" : "  ") + juce::String(juce::roundToInt(cents)) + " c", info, juce::Justification::centredLeft);
        } else {
            g.drawText("sing or hum...", info, juce::Justification::centredLeft);
        }
    }
};

// ------------------------------------------------------------------ beatbox pad
struct Pad : juce::Component {
    HumToMidiProcessor& proc;
    int cls;
    juce::TextButton train { "Train" }, clear { "Clear" };
    juce::Slider note { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    float flash = 0.f;
    int lastHits = 0;

    Pad(HumToMidiProcessor& p, int c) : proc(p), cls(c)
    {
        train.setClickingTogglesState(false);
        train.setColour(juce::TextButton::buttonOnColourId, pal::red);
        train.setHelpText("Train: click, then make this sound 5 to 10 times. Each hit is stored as an example, so the pad learns your voice. Click again to stop.");
        train.onClick = [this] { proc.armTraining(proc.armedClass() == cls ? -1 : cls); };
        clear.setHelpText("Clear: forget the training for this pad and go back to the built-in sound (the Perc pad turns off).");
        clear.onClick = [this] { if (proc.armedClass() == cls) proc.armTraining(-1); proc.clearTraining(cls); };
        note.setColour(juce::Slider::textBoxTextColourId, pal::text);
        note.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 70, 20);
        note.setHelpText("MIDI note this pad sends. 36/38/42 are kick/snare/closed hat in General MIDI and Ableton Drum Racks.");
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::beatNote(cls), note);
        addAndMakeVisible(train);
        addAndMakeVisible(clear);
        addAndMakeVisible(note);
        setHelpText(juce::String(hm::className(cls)) + " pad: lights up when your " + juce::String(hm::className(cls)).toLowerCase() + " sound is detected.");
    }

    void tick()
    {
        const int h = proc.hitCounter(cls);
        if (h != lastHits) { flash = 1.f; lastHits = h; }
        else flash *= 0.85f;
        train.setToggleState(proc.armedClass() == cls, juce::dontSendNotification);
        train.setButtonText(proc.armedClass() == cls ? "Training..." : "Train");
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(2.f);
        const auto col = padColours[cls];
        g.setColour(pal::panelHi.interpolatedWith(col, 0.15f + 0.6f * flash));
        g.fillRoundedRectangle(r, 8.f);
        g.setColour(col.withAlpha(0.7f));
        g.drawRoundedRectangle(r, 8.f, 1.5f);
        g.setColour(pal::text);
        g.setFont(font(17.f, true));
        g.drawText(hm::className(cls), r.reduced(10.f, 6.f).removeFromTop(22.f), juce::Justification::topLeft);
        const int n = proc.trainingCount(cls);
        g.setFont(font(11.f));
        g.setColour(pal::dim);
        juce::String status = n > 0 ? juce::String(n) + " trained" : (cls == 3 ? juce::String("off until trained") : juce::String("built-in"));
        g.drawText(status, r.reduced(10.f, 6.f).removeFromTop(22.f), juce::Justification::topRight);
        g.setColour(proc.armedClass() == cls ? pal::text : pal::dim.withAlpha(0.8f));
        g.drawFittedText(proc.armedClass() == cls ? juce::String("Make this sound 5 to 10 times, then click Training... to stop.")
                                                  : juce::String("Sends ") + juce::String(hm::noteName(juce::roundToInt(note.getValue()))) + juce::String(juce::roundToInt(note.getValue()) / 12 - 1)
                                                        + " when it hears your " + juce::String(hm::className(cls)).toLowerCase() + ".",
                         r.reduced(10.f, 0.f).withTrimmedTop(32.f).withHeight(30.f).toNearestInt(), juce::Justification::topLeft, 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(10, 10);
        auto row = r.removeFromBottom(24);
        r.removeFromBottom(6);
        note.setBounds(r.removeFromBottom(24));
        train.setBounds(row.removeFromLeft(row.getWidth() * 3 / 5).reduced(0, 0).withTrimmedRight(4));
        clear.setBounds(row);
    }
};

// ------------------------------------------------------------------ drag MIDI
struct DragMidi : juce::Component {
    HumToMidiProcessor& proc;
    bool dragging = false;
    explicit DragMidi(HumToMidiProcessor& p) : proc(p)
    {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        setHelpText("Drag MIDI: drag the recorded take out of the plug-in and drop it on a MIDI track or clip slot in Live. Takes recorded while Live plays start on the bar where you began.");
    }
    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced(0.5f);
        const bool has = proc.takeNoteCount() > 0;
        g.setColour(has ? pal::violet.withAlpha(0.25f) : pal::panelHi);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(has ? pal::violet : pal::line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
        auto icon = r.removeFromLeft(30.f).reduced(8.f, 9.f);
        for (int i = 0; i < 3; ++i)
            g.fillRoundedRectangle(icon.getX() + i * 5.f, icon.getY() + (i % 2) * 4.f, 4.f, icon.getHeight() - 4.f, 1.f);
        g.setColour(has ? pal::text : pal::dim);
        g.setFont(font(13.f, true));
        g.drawText("Drag MIDI", r, juce::Justification::centredLeft);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 5) return;
        auto f = proc.writeTakeToMidiFile();
        if (!f.existsAsFile()) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
};

struct Meter : juce::Component {
    float db = -120.f, gate = -48.f;
    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(pal::panelHi);
        g.fillRoundedRectangle(r, 3.f);
        auto toX = [&r](float d) { return r.getX() + r.getWidth() * juce::jlimit(0.f, 1.f, (d + 72.f) / 72.f); };
        const float x = toX(db);
        g.setColour(db > -3.f ? pal::red : (db > gate ? pal::voice : pal::dim));
        g.fillRoundedRectangle(r.withRight(x), 3.f);
        g.setColour(pal::text.withAlpha(0.7f));
        g.fillRect(toX(gate) - 1.f, r.getY(), 2.f, r.getHeight());
    }
};

juce::String help(const char* s) { return juce::String(juce::CharPointer_UTF8(s)); }

} // namespace

// ==================================================================
struct HumToMidiEditor::Impl {
    HumToMidiProcessor& proc;
    Look look;
    juce::TextButton modeBtn[3];
    std::unique_ptr<juce::ParameterAttachment> modeAtt;
    juce::ComboBox presets;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" }, savePreset { "Save" };
    PitchView pitch;
    std::array<std::unique_ptr<Pad>, hm::kNumClasses> pads;
    Meter meter;
    juce::TextButton record { "Record" }, clearTake { "Clear" };
    DragMidi drag;
    juce::Label takeInfo, helpLine, routing;
    juce::OwnedArray<juce::Component> controls;
    std::map<juce::String, juce::Component*> byId;
    std::vector<hm::VisFrame> visTmp = std::vector<hm::VisFrame>(4096);
    juce::Array<juce::File> userPresets;
    std::unique_ptr<juce::FileChooser> chooser;

    explicit Impl(HumToMidiProcessor& p) : proc(p), pitch(p), drag(p) {}

    template <typename T, typename... Args>
    T* add(juce::Component& parent, const char* id, Args&&... args)
    {
        auto* c = new T(std::forward<Args>(args)...);
        controls.add(c);
        parent.addAndMakeVisible(c);
        byId[id] = c;
        return c;
    }
};

HumToMidiEditor::HumToMidiEditor(HumToMidiProcessor& p)
    : AudioProcessorEditor(&p), impl(std::make_unique<Impl>(p)), proc(p)
{
    auto& I = *impl;
    setLookAndFeel(&I.look);
    auto& st = proc.apvts;

    const char* modeNames[] = { "Pitch", "Beatbox", "Pitch + Beatbox" };
    const char* modeHelp[] = { "Pitch mode: hum, sing or whistle a melody and get MIDI notes.",
                               "Beatbox mode: kick, snare, hat and a trainable Perc sound become drum notes.",
                               "Pitch + Beatbox: pitched sounds become notes and noisy sounds become drums, in one take. Drum hits wait about 35 ms to be sure." };
    I.modeAtt = std::make_unique<juce::ParameterAttachment>(*st.getParameter(ids::mode), [this](float v) {
        const int m = juce::roundToInt(v);
        for (int i = 0; i < 3; ++i) impl->modeBtn[i].setToggleState(i == m, juce::dontSendNotification);
    });
    for (int i = 0; i < 3; ++i) {
        I.modeBtn[i].setButtonText(modeNames[i]);
        I.modeBtn[i].setHelpText(modeHelp[i]);
        I.modeBtn[i].onClick = [this, i] { impl->modeAtt->setValueAsCompleteGesture((float) i); };
        I.modeBtn[i].setColour(juce::TextButton::buttonOnColourId, pal::voice);
        addAndMakeVisible(I.modeBtn[i]);
    }
    I.modeAtt->sendInitialUpdate();

    // presets
    auto refreshPresets = [this] {
        auto& Im = *impl;
        Im.presets.clear(juce::dontSendNotification);
        const auto& f = hm::factoryPresets();
        for (int i = 0; i < (int) f.size(); ++i) Im.presets.addItem(f[(size_t) i].name, i + 1);
        Im.userPresets = proc.userPresetFolder().findChildFiles(juce::File::findFiles, false, "*.humpreset");
        Im.userPresets.sort();
        if (!Im.userPresets.isEmpty()) {
            Im.presets.addSeparator();
            for (int i = 0; i < Im.userPresets.size(); ++i) Im.presets.addItem(Im.userPresets[i].getFileNameWithoutExtension(), 1000 + i);
        }
        Im.presets.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    };
    refreshPresets();
    I.presets.setHelpText("Presets: starting points for melodies, bass, whistling, chords and beatbox. Your input gain, gate, channel and monitor levels are kept when you switch.");
    I.presets.onChange = [this] {
        const int id = impl->presets.getSelectedId();
        if (id >= 1000) proc.loadUserPreset(impl->userPresets[id - 1000]);
        else if (id > 0) proc.applyPreset(id - 1);
    };
    I.prevPreset.onClick = [this] { auto& b = impl->presets; b.setSelectedItemIndex(juce::jmax(0, b.getSelectedItemIndex() - 1)); };
    I.nextPreset.onClick = [this] { auto& b = impl->presets; b.setSelectedItemIndex(juce::jmin(b.getNumItems() - 1, b.getSelectedItemIndex() + 1)); };
    I.savePreset.setHelpText("Save: store the current settings as your own preset (Documents/Hum to MIDI/Presets).");
    I.savePreset.onClick = [this, refreshPresets] {
        auto* w = new juce::AlertWindow("Save preset", "Name for this preset:", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", "My preset");
        w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, refreshPresets](int r) {
            if (r == 1) {
                const auto name = w->getTextEditorContents("name").trim();
                if (name.isNotEmpty() && proc.saveUserPreset(name)) refreshPresets();
            }
        }), true);
    };
    for (auto* c : { (juce::Component*) &I.presets, (juce::Component*) &I.prevPreset, (juce::Component*) &I.nextPreset, (juce::Component*) &I.savePreset })
        addAndMakeVisible(c);

    addAndMakeVisible(I.pitch);
    for (int c = 0; c < hm::kNumClasses; ++c) { I.pads[(size_t) c] = std::make_unique<Pad>(proc, c); addAndMakeVisible(*I.pads[(size_t) c]); }

    // ---- control groups
    const auto cIn = pal::voice, cPitch = pal::violet, cFeel = pal::accent, cExp = juce::Colour(0xff6fb6ff), cMon = juce::Colour(0xffc58bff);
    I.add<Knob>(*this, ids::inGain, st, ids::inGain, "Gain", cIn, help("Input gain: boost a quiet mic until the meter's coloured bar passes the gate line when you sing."));
    I.add<Knob>(*this, ids::gate, st, ids::gate, "Gate", cIn, help("Gate: sounds quieter than this are ignored (the white line on the meter). Raise it in a noisy room."));
    I.add<Choice>(*this, ids::range, st, ids::range, "Voice range", help("Voice range: Low for bass voices and humming low, Mid for most singing, High for high voices and whistling."));
    I.add<Choice>(*this, ids::key, st, ids::key, "Key", help("Key: root of the scale lock."));
    I.add<Choice>(*this, ids::scale, st, ids::scale, "Scale", help("Scale: notes snap to this scale. Chromatic outputs every note exactly as sung."));
    I.add<Knob>(*this, ids::octave, st, ids::octave, "Octave", cPitch, help("Octave: move the output up or down by octaves (e.g. -1 for a bassline, -2 for whistling)."));
    I.add<Knob>(*this, ids::transpose, st, ids::transpose, "Transpose", cPitch, help("Transpose: shift by semitones before the scale lock."));
    I.add<Knob>(*this, ids::stability, st, ids::stability, "Stability", cFeel, help("Stability: how far you must move toward a new note before it changes. Higher ignores vibrato and scoops; lower follows fast runs."));
    I.add<Knob>(*this, ids::minNote, st, ids::minNote, "Min note", cFeel, help("Min note: the pitch must hold this long before a note starts or changes. Lower is faster but can add blips."));
    I.add<Knob>(*this, ids::release, st, ids::release, "Release", cFeel, help("Release: how long a gap in your voice must last before the note ends."));
    I.add<Knob>(*this, ids::velSens, st, ids::velSens, "Velocity", cFeel, help("Velocity: 0% sends every note at 100; 100% follows how loud you sing."));
    I.add<Toggle>(*this, ids::retrigger, st, ids::retrigger, "Syllables", help("Syllables: a new syllable on the same pitch (\"da-da-da\") starts a new note instead of holding one long note."));
    I.add<Toggle>(*this, ids::bend, st, ids::bend, "Pitch bend", help("Pitch bend: sends your slides and vibrato as pitch bend on top of the notes. Set the synth's bend range to match."));
    I.add<Knob>(*this, ids::bendRange, st, ids::bendRange, "Bend range", cExp, help("Bend range in semitones. Must match the receiving synth (2 is the usual default)."));
    I.add<Toggle>(*this, ids::cc, st, ids::cc, "Level to CC", help("Level to CC: your loudness is sent as a MIDI CC, for swells. Map it in Live or the synth."));
    I.add<Knob>(*this, ids::ccNum, st, ids::ccNum, "CC #", cExp, help("CC number: 11 = expression, 1 = mod wheel, 74 = filter cutoff on many synths."));
    I.add<Choice>(*this, ids::chord, st, ids::chord, "Chord", help("Chord: each note you sing plays an octave, power chord, or a triad / seventh built from the scale."));
    I.add<Knob>(*this, ids::channel, st, ids::channel, "Channel", cExp, help("MIDI channel for all output."));
    I.add<Knob>(*this, ids::beatSens, st, ids::beatSens, "Sensitivity", padColours[0], help("Beatbox sensitivity: higher catches softer hits; lower ignores breaths and room noise."));
    I.add<Knob>(*this, ids::beatLen, st, ids::beatLen, "Drum length", padColours[1], help("Drum note length: how long each drum note is held."));
    I.add<Toggle>(*this, ids::preview, st, ids::preview, "Preview", help("Preview: a built-in synth and drum kit play the MIDI so you can hear it. Turn it off once the MIDI drives your own instrument."));
    I.add<Choice>(*this, ids::previewWave, st, ids::previewWave, "Wave", help("Preview wave."));
    I.add<Knob>(*this, ids::previewTone, st, ids::previewTone, "Tone", cMon, help("Preview tone: low-pass brightness."));
    I.add<Knob>(*this, ids::previewGlide, st, ids::previewGlide, "Glide", cMon, help("Preview glide between notes."));
    I.add<Knob>(*this, ids::previewLevel, st, ids::previewLevel, "Level", cMon, help("Preview level."));
    I.add<Knob>(*this, ids::dry, st, ids::dry, "Voice", cMon, help("Voice: how much of your own voice passes through. Keep at 0% if you monitor the mic elsewhere."));
    I.add<Toggle>(*this, ids::midiThru, st, ids::midiThru, "MIDI thru", help("MIDI thru: pass MIDI arriving at the plug-in through to its output as well."));

    addAndMakeVisible(I.meter);
    I.meter.setHelpText("Input level. The coloured bar must pass the white gate line for anything to be detected.");

    // ---- take
    I.record.setClickingTogglesState(false);
    I.record.setColour(juce::TextButton::buttonOnColourId, pal::red);
    I.record.setHelpText("Record: captures the MIDI you make into a take (it starts at your first note). Click again to stop, then use Drag MIDI.");
    I.record.onClick = [this] { proc.setRecording(!proc.isRecording()); };
    I.clearTake.setHelpText("Clear: throw the current take away.");
    I.clearTake.onClick = [this] { proc.clearTake(); };
    addAndMakeVisible(I.record);
    addAndMakeVisible(I.clearTake);
    addAndMakeVisible(I.drag);
    for (auto* l : { &I.takeInfo, &I.helpLine, &I.routing }) {
        l->setColour(juce::Label::textColourId, pal::dim);
        l->setFont(font(12.f));
        l->setInterceptsMouseClicks(false, false);
        addAndMakeVisible(l);
    }
    I.helpLine.setColour(juce::Label::textColourId, pal::text.withAlpha(0.85f));
    I.routing.setText(proc.routingHint(), juce::dontSendNotification);
    I.routing.setJustificationType(juce::Justification::centredRight);

    setSize(1000, 660);
    startTimerHz(30);
}

HumToMidiEditor::~HumToMidiEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void HumToMidiEditor::timerCallback()
{
    auto& I = *impl;
    const int n = proc.readVis(I.visTmp.data(), (int) I.visTmp.size());
    for (int i = 0; i < n; ++i) {
        const auto& f = I.visTmp[(size_t) i];
        if (f.hit >= 0) {
            // attach the hit to the newest frame so it shows on the time line
            hm::VisFrame v; v.hit = f.hit;
            I.pitch.push(v);
            continue;
        }
        I.pitch.push(f);
        I.pitch.shownNote = f.note;
        I.pitch.shownMidi = f.midi;
    }
    I.pitch.repaint();
    for (auto& p : I.pads) p->tick();
    I.meter.db = proc.inputLevelDb();
    I.meter.gate = proc.apvts.getRawParameterValue(ids::gate)->load();
    I.meter.repaint();

    const bool rec = proc.isRecording();
    I.record.setToggleState(rec, juce::dontSendNotification);
    I.record.setButtonText(rec ? "Stop" : "Record");
    const int notes = proc.takeNoteCount();
    I.takeInfo.setText(notes > 0 ? juce::String(notes) + (notes == 1 ? " note, " : " notes, ") + juce::String(proc.takeBeats(), 1) + " beats"
                                 : (rec ? juce::String("Recording: start singing...") : juce::String("No take yet")), juce::dontSendNotification);
    I.drag.repaint();

    // help text for whatever is under the mouse
    juce::String h;
    if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
        if (isParentOf(c))
            for (auto* p = c; p != nullptr && p != this; p = p->getParentComponent())
                if (p->getHelpText().isNotEmpty()) { h = p->getHelpText(); break; }
    if (h.isEmpty()) h = "Hover over any control to see what it does.";
    if (I.helpLine.getText() != h) I.helpLine.setText(h, juce::dontSendNotification);
}

void HumToMidiEditor::paint(juce::Graphics& g)
{
    g.fillAll(pal::bg);
    g.setColour(pal::text);
    g.setFont(font(22.f, true));
    g.drawText("HUM TO MIDI", 18, 12, 200, 30, juce::Justification::centredLeft);
    g.setColour(pal::dim);
    g.setFont(font(11.f));
    g.drawText("voice and beatbox to MIDI", 18, 36, 200, 14, juce::Justification::centredLeft);

    // group panels behind the bottom controls
    auto& I = *impl;
    auto group = [&](std::initializer_list<const char*> idsIn, const char* title) {
        juce::Rectangle<int> u;
        for (auto* id : idsIn) if (auto it = I.byId.find(id); it != I.byId.end()) u = u.isEmpty() ? it->second->getBounds() : u.getUnion(it->second->getBounds());
        if (u.isEmpty()) return;
        auto r = u.expanded(8, 8).withTrimmedTop(-14).toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(r, 8.f);
        g.setColour(pal::dim);
        g.setFont(font(11.f, true));
        g.drawText(title, r.reduced(10.f, 4.f).removeFromTop(14.f), juce::Justification::topLeft);
    };
    group({ ids::inGain, ids::gate, ids::range }, "INPUT");
    group({ ids::key, ids::scale, ids::octave, ids::transpose }, "PITCH");
    group({ ids::stability, ids::minNote, ids::release, ids::velSens, ids::retrigger }, "FEEL");
    group({ ids::bend, ids::bendRange, ids::cc, ids::ccNum, ids::chord, ids::channel }, "EXPRESSION");
    group({ ids::preview, ids::previewWave, ids::previewTone, ids::previewGlide, ids::previewLevel, ids::dry, ids::midiThru }, "MONITOR");
    group({ ids::beatSens, ids::beatLen }, "BEATBOX");

    // footer strip
    g.setColour(pal::panel);
    g.fillRoundedRectangle(juce::Rectangle<float>(12.f, (float) getHeight() - 70.f, (float) getWidth() - 24.f, 58.f), 8.f);
}

void HumToMidiEditor::resized()
{
    auto& I = *impl;
    auto r = getLocalBounds().reduced(12);
    auto top = r.removeFromTop(44);
    top.removeFromLeft(220);
    for (int i = 0; i < 3; ++i) I.modeBtn[i].setBounds(top.removeFromLeft(i == 2 ? 130 : 90).reduced(3, 6));
    top.removeFromLeft(20);
    I.savePreset.setBounds(top.removeFromRight(60).reduced(3, 6));
    I.nextPreset.setBounds(top.removeFromRight(30).reduced(2, 6));
    I.presets.setBounds(top.removeFromRight(240).reduced(2, 6));
    I.prevPreset.setBounds(top.removeFromRight(30).reduced(2, 6));

    r.removeFromTop(6);
    auto footer = r.removeFromBottom(58);
    r.removeFromBottom(10);

    // main area: pitch view + pads
    auto main = r.removeFromTop(270);
    auto padArea = main.removeFromRight(300);
    main.removeFromRight(10);
    I.pitch.setBounds(main);
    auto beatCtl = padArea.removeFromBottom(0);
    (void) beatCtl;
    const int pw = padArea.getWidth() / 2, ph = padArea.getHeight() / 2;
    for (int c = 0; c < hm::kNumClasses; ++c)
        I.pads[(size_t) c]->setBounds(padArea.getX() + (c % 2) * pw, padArea.getY() + (c / 2) * ph, pw, ph);

    r.removeFromTop(26);   // room for group titles
    auto put = [&I](const char* id, juce::Rectangle<int> b) { if (auto it = I.byId.find(id); it != I.byId.end()) it->second->setBounds(b); };
    const int kw = 64, kh = 82, rowGap = 36;
    auto row1 = r.removeFromTop(kh);
    r.removeFromTop(rowGap);
    auto row2 = r.removeFromTop(kh);

    // Row 1: INPUT | PITCH | FEEL
    auto x = row1;
    put(ids::inGain, x.removeFromLeft(kw)); put(ids::gate, x.removeFromLeft(kw));
    { auto c = x.removeFromLeft(130).reduced(6, 0); put(ids::range, c.withHeight(40).withY(c.getY() + 8)); I.meter.setBounds(c.getX(), c.getY() + 58, c.getWidth(), 10); }
    x.removeFromLeft(16);
    { auto c = x.removeFromLeft(70).reduced(4, 0); put(ids::key, c.withHeight(40).withY(c.getY() + 8)); }
    { auto c = x.removeFromLeft(130).reduced(4, 0); put(ids::scale, c.withHeight(40).withY(c.getY() + 8)); }
    put(ids::octave, x.removeFromLeft(kw)); put(ids::transpose, x.removeFromLeft(kw));
    x.removeFromLeft(16);
    put(ids::stability, x.removeFromLeft(kw)); put(ids::minNote, x.removeFromLeft(kw)); put(ids::release, x.removeFromLeft(kw));
    put(ids::velSens, x.removeFromLeft(kw));
    { auto c = x.removeFromLeft(96).reduced(4, 0); put(ids::retrigger, c.withHeight(28).withY(c.getY() + 26)); }

    // Row 2: EXPRESSION | BEATBOX | MONITOR
    const int sw = 58;
    x = row2;
    { auto c = x.removeFromLeft(96).reduced(4, 0); put(ids::bend, c.withHeight(28).withY(c.getY() + 10)); put(ids::cc, c.withHeight(28).withY(c.getY() + 46)); }
    put(ids::bendRange, x.removeFromLeft(sw)); put(ids::ccNum, x.removeFromLeft(sw));
    { auto c = x.removeFromLeft(120).reduced(4, 0); put(ids::chord, c.withHeight(40).withY(c.getY() + 8)); }
    put(ids::channel, x.removeFromLeft(sw));
    x.removeFromLeft(16);
    put(ids::beatSens, x.removeFromLeft(kw + 4)); put(ids::beatLen, x.removeFromLeft(kw + 4));
    x.removeFromLeft(16);
    { auto c = x.removeFromLeft(92).reduced(4, 0); put(ids::preview, c.withHeight(28).withY(c.getY() + 10)); put(ids::midiThru, c.withHeight(28).withY(c.getY() + 46)); }
    { auto c = x.removeFromLeft(90).reduced(4, 0); put(ids::previewWave, c.withHeight(40).withY(c.getY() + 8)); }
    put(ids::previewTone, x.removeFromLeft(sw)); put(ids::previewGlide, x.removeFromLeft(sw));
    put(ids::previewLevel, x.removeFromLeft(sw)); put(ids::dry, x.removeFromLeft(sw));

    // footer
    auto f = footer.reduced(10, 8);
    auto line1 = f.removeFromTop(24);
    I.record.setBounds(line1.removeFromLeft(90));
    line1.removeFromLeft(6);
    I.clearTake.setBounds(line1.removeFromLeft(64));
    line1.removeFromLeft(6);
    I.drag.setBounds(line1.removeFromLeft(130));
    line1.removeFromLeft(10);
    I.takeInfo.setBounds(line1.removeFromLeft(190));
    I.routing.setBounds(line1);
    f.removeFromTop(4);
    I.helpLine.setBounds(f);
}
