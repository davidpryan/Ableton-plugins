// Four Winds editor: vector drawn, no image assets. Laid out at 1180 x 780 and scaled to the window.
#include "PluginEditor.h"
#include "../PluginProcessor.h"
#include "../Presets.h"
#include <array>
#include <vector>

using namespace juce;

namespace {
constexpr int kW = 1180, kH = 780;
constexpr int kRowTop = 376, kRowH = 88, kKnobX = 108, kKnobW = 70;
const Colour bg { 0xff0e1622 }, panel { 0xff162233 }, raised { 0xff22324a }, line { 0xff33486a },
             text { 0xffecf2fb }, dim { 0xff8a9bb8 };
const Colour winds[fw::kLines] = { Colour(0xff6fd3ff), Colour(0xffffc857), Colour(0xffff7b8a), Colour(0xff7ee0a1) };

Font font(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }

struct Look : LookAndFeel_V4 {
    Look() {
        setColour(TextButton::buttonColourId, raised);
        setColour(TextButton::buttonOnColourId, winds[0]);
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, bg);
        setColour(ComboBox::backgroundColourId, raised);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, dim);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, text);
        setColour(PopupMenu::highlightedBackgroundColourId, winds[0]);
        setColour(PopupMenu::highlightedTextColourId, bg);
        setColour(AlertWindow::backgroundColourId, panel);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) override {
        const auto area = Rectangle<int>(x, y, w, h).toFloat();
        const float r = jmin(area.getWidth(), area.getHeight()) * 0.5f - 2.f;
        const auto c = area.getCentre();
        const float angle = a0 + pos * (a1 - a0);
        const auto accent = s.findColour(Slider::rotarySliderFillColourId).withMultipliedAlpha(s.isEnabled() ? 1.f : 0.35f);
        Path back, fill;
        back.addCentredArc(c.x, c.y, r, r, 0.f, a0, a1, true);
        g.setColour(raised);
        g.strokePath(back, PathStrokeType(3.5f, PathStrokeType::curved, PathStrokeType::rounded));
        // bipolar controls fill from the middle
        const float from = s.getMinimum() < 0.0 ? (a0 + a1) * 0.5f : a0;
        fill.addCentredArc(c.x, c.y, r, r, 0.f, jmin(from, angle), jmax(from, angle), true);
        g.setColour(accent);
        g.strokePath(fill, PathStrokeType(3.5f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour(text);
        g.drawLine({ c.getPointOnCircumference(r * 0.25f, angle), c.getPointOnCircumference(r - 4.f, angle) }, 2.f);
    }
};

// Caption, rotary and value, bound to a parameter.
struct Knob : Component {
    Knob(WindsProcessor& p, const String& id, const String& name, Colour accent, const String& tip)
        : param(*p.apvts.getParameter(id)), caption(name) {
        slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(Slider::NoTextBox, true, 0, 0);
        slider.setColour(Slider::rotarySliderFillColourId, accent);
        slider.setTooltip(tip);
        attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.apvts, id, slider);
        slider.onValueChange = [this] { repaint(); };
        slider.setDoubleClickReturnValue(true, param.convertFrom0to1(param.getDefaultValue()));
        addAndMakeVisible(slider);
    }
    void paint(Graphics& g) override {
        g.setColour(dim);
        g.setFont(font(10.5f));
        g.drawFittedText(caption, 0, 0, getWidth(), 13, Justification::centred, 1);
        g.setColour(text);
        g.setFont(font(11.f, true));
        g.drawFittedText(param.getCurrentValueAsText(), 0, getHeight() - 14, getWidth(), 13, Justification::centred, 1);
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(13).withTrimmedBottom(14)); }
    RangedAudioParameter& param;
    String caption;
    Slider slider;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
// One cycle of all four lines as a piano roll; drag across it to freeze a zone.
class Roll : public Component, public SettableTooltipClient {
public:
    explicit Roll(WindsProcessor& p) : proc(p), notes(std::make_unique<fw::NoteList>()) {
        setTooltip("Drag across to freeze that part of the cycle. Right-click to release it.");
    }
    void paint(Graphics& g) override {
        const auto s = proc.buildSettings();
        const double total = fw::cycleBeats(s.globalSteps);
        const double beat = proc.playBeat.load();
        const auto cycle = beat >= 0.0 ? (int64_t) std::floor(beat / total) : 0;
        fw::cycleNotes(s, proc.currentTake(), cycle, *notes);

        const auto r = getLocalBounds().toFloat();
        g.setColour(panel);
        g.fillRoundedRectangle(r, 8.f);
        int lo = 127, hi = 0;
        for (int i = 0; i < notes->n; ++i) {
            const int p = fw::finalPitch(s, notes->v[(size_t) i].semis);
            lo = jmin(lo, p); hi = jmax(hi, p);
        }
        if (lo > hi) { lo = s.base; hi = s.base + 12; }
        const int centre = (lo + hi) / 2, span = jmax(18, hi - lo + 3);
        lo = centre - span / 2;
        const float rowH = (r.getHeight() - 8.f) / (float) span;
        const float left = 40.f, width = r.getWidth() - left - 8.f;
        const int key = s.key < 0 ? s.base % 12 : s.key;
        for (int k = 0; k < span; ++k) {
            const int p = lo + k;
            const float y = r.getBottom() - 4.f - rowH * (float) (k + 1);
            const bool root = ((p - key) % 12 + 12) % 12 == 0;
            if (!s.toScale || fw::inScale(s.scale, p - key)) {
                g.setColour(raised.withAlpha(root ? 0.8f : 0.35f));
                g.fillRect(left, y, width, rowH - 1.f);
            }
            if (root && p >= 0 && p < 128) {
                g.setColour(dim);
                g.setFont(font(10.f));
                g.drawText(MidiMessage::getMidiNoteName(p, true, true, 3), 0, (int) y - 2, 34, (int) rowH + 4, Justification::centredRight);
            }
        }
        for (int i = 0; i <= s.globalSteps; ++i) {
            g.setColour(line.withAlpha(i % 4 == 0 ? 1.f : 0.4f));
            g.fillRect(left + width * (float) i / (float) s.globalSteps, 4.f, 1.f, r.getHeight() - 8.f);
        }
        if (s.freezeLen > 0) {
            const float x0 = left + width * (float) s.freezeStart / (float) s.globalSteps;
            const float x1 = left + width * (float) jmin(s.globalSteps, s.freezeStart + s.freezeLen) / (float) s.globalSteps;
            if (x1 > x0) {
                g.setColour(text.withAlpha(0.10f));
                g.fillRect(x0, 4.f, x1 - x0, r.getHeight() - 8.f);
                g.setColour(text.withAlpha(0.7f));
                g.drawRect(x0, 4.f, x1 - x0, r.getHeight() - 8.f, 1.f);
                g.setFont(font(10.f, true));
                g.drawText("FROZEN", Rectangle<float>(x0 + 4.f, 6.f, 60.f, 12.f), Justification::centredLeft);
            }
        }
        for (int i = 0; i < notes->n; ++i) {
            const auto& n = notes->v[(size_t) i];
            const int p = fw::finalPitch(s, n.semis);
            const float x = left + width * (float) (n.pos / total);
            const float w = jmax(3.f, width * (float) (jmin(n.len, total - n.pos) / total) - 1.f);
            const float y = r.getBottom() - 4.f - rowH * (float) (p - lo + 1);
            const bool now = beat >= 0.0 && std::fmod(beat, total) >= n.pos && std::fmod(beat, total) < n.pos + n.len;
            const auto c = winds[n.line];
            g.setColour((now ? c.brighter(0.6f) : c).withAlpha(s.mute ? 0.25f : 0.4f + 0.6f * (float) n.vel / 127.f));
            g.fillRoundedRectangle(x + 0.5f, y + 0.5f, w, jmax(3.f, rowH - 1.5f), 2.5f);
        }
        if (beat >= 0.0) {
            g.setColour(text);
            g.fillRect(left + width * (float) (std::fmod(beat, total) / total), 4.f, 1.5f, r.getHeight() - 8.f);
        }
    }
    void mouseDown(const MouseEvent& e) override {
        if (e.mods.isPopupMenu() || e.mods.isCommandDown()) { proc.setParam(ids::freezeLen, 0.f); proc.setParam(ids::freezeStart, 0.f); anchor = -1; return; }
        anchor = stepAt(e.x);
    }
    void mouseDrag(const MouseEvent& e) override {
        if (anchor < 0 || e.getDistanceFromDragStart() < 4) return;
        const int b = stepAt(e.x);
        proc.setParam(ids::freezeStart, (float) jmin(anchor, b));
        proc.setParam(ids::freezeLen, (float) (std::abs(b - anchor) + 1));
    }
private:
    int stepAt(int x) const {
        const int steps = roundToInt(proc.apvts.getRawParameterValue(ids::globalSteps)->load());
        return jlimit(0, steps - 1, (int) ((float) (x - 40) / (float) (getWidth() - 48) * (float) steps));
    }
    WindsProcessor& proc;
    std::unique_ptr<fw::NoteList> notes;
    int anchor = -1;
};

struct DragMidi : Component, SettableTooltipClient {
    explicit DragMidi(WindsProcessor& p) : proc(p) { setTooltip("Drag into a clip slot or the arrangement to keep these lines as a MIDI clip."); }
    void paint(Graphics& g) override {
        g.setColour(winds[0]);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 6.f, 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("DRAG MIDI", getLocalBounds(), Justification::centred);
    }
    void mouseDrag(const MouseEvent&) override {
        if (dragging) return;
        dragging = true;
        DragAndDropContainer::performExternalDragDropOfFiles({ proc.createMidiExportFile().getFullPathName() }, false, this,
                                                             [safe = Component::SafePointer<DragMidi>(this)] { if (safe) safe->dragging = false; });
    }
    void mouseUp(const MouseEvent&) override { dragging = false; }
    WindsProcessor& proc;
    bool dragging = false;
};
} // namespace

//==============================================================================
struct WindsEditor::Content : Component, private Timer {
    using BA = AudioProcessorValueTreeState::ButtonAttachment;
    using CA = AudioProcessorValueTreeState::ComboBoxAttachment;

    WindsProcessor& proc;
    Roll roll { proc };
    DragMidi drag { proc };
    ComboBox presetBox;
    TextButton prev { "<" }, next { ">" }, save { "Save" }, load { "Load" }, dice { "New variation" }, retake { "Re-take freeze" };
    std::vector<std::unique_ptr<Knob>> knobs;
    struct Choice { std::unique_ptr<ComboBox> box; std::unique_ptr<CA> link; String caption; };
    std::vector<Choice> choices;
    std::vector<std::unique_ptr<TextButton>> toggles;
    std::vector<std::unique_ptr<BA>> toggleLinks;
    std::unique_ptr<FileChooser> chooser;
    std::array<uint32_t, fw::kLines> seen {};
    std::array<float, fw::kLines> glow {};
    String shownName;

    explicit Content(WindsProcessor& p) : proc(p) {
        setSize(kW, kH);
        addAndMakeVisible(roll);
        addAndMakeVisible(drag);
        for (auto* c : std::initializer_list<Component*> { &presetBox, &prev, &next, &save, &load, &dice, &retake })
            addAndMakeVisible(c);

        int id = 1;
        String category;
        for (const auto& f : fw::factoryPresets()) {
            if (category != f.category) { category = f.category; presetBox.addSectionHeading(category); }
            presetBox.addItem(f.name, id++);
        }
        presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.loadFactory(presetBox.getSelectedId() - 1); };
        auto step = [this](int d) {
            const int n = (int) fw::factoryPresets().size();
            proc.loadFactory((proc.getCurrentProgram() + d + n) % n);
        };
        prev.onClick = [step] { step(-1); };
        next.onClick = [step] { step(1); };
        save.onClick = [this] { browse(true); };
        load.onClick = [this] { browse(false); };
        dice.onClick = [this] { proc.newVariation(); };
        retake.onClick = [this] { proc.requestRecapture(); };
        retake.setTooltip("Freeze what the knobs make now instead of the earlier take.");

        // global strip
        choice(ids::playMode, "PLAY", { 16, 70, 108, 26 });
        knob(ids::base, "Base note", winds[0], { 132, 56, 64, 64 }, "The note the lines are built around. Key modes use the note you play.");
        knob(ids::globalSteps, "Cycle", winds[0], { 198, 56, 64, 64 }, "All four lines restart after this many 1/16 steps.");
        knob(ids::variation, "Variation", winds[1], { 264, 56, 64, 64 }, "Each number is its own repeatable set of random choices.");
        dice.setBounds(332, 62, 100, 24);
        toggle(ids::evolve, "Evolve", { 332, 92, 100, 24 }, "On: every cycle brings new variations. Off: the cycle loops unchanged.");
        knob(ids::masterVary, "Master vary", winds[1], { 436, 56, 72, 64 }, "Scales every Vary amount on all lines, 0 to 200%.");
        choice(ids::output, "OUTPUT", { 516, 70, 108, 26 });
        toggle(ids::toScale, "To scale", { 632, 70, 76, 26 }, "Snap every note to the key and scale.");
        choice(ids::key, "KEY", { 714, 70, 70, 26 });
        choice(ids::scale, "SCALE", { 790, 70, 140, 26 });
        knob(ids::octave, "Octave", winds[0], { 932, 56, 56, 64 }, "Move everything up or down.");
        knob(ids::freezeStart, "Freeze start", text, { 990, 56, 66, 64 }, "Where the frozen zone begins, in 1/16 steps.");
        knob(ids::freezeLen, "Freeze length", text, { 1058, 56, 70, 64 }, "How many 1/16 steps repeat unchanged. 0 is off.");
        retake.setBounds(1010, 122, 112, 20);
        roll.setBounds(16, 146, kW - 32, 206);

        // the four lines
        struct Def { int p; const char* name; const char* tip; };
        const Def defs[] = {
            { ids::Steps, "Steps", "Length of this line's pattern, in steps of its rate." },
            { ids::Density, "Pattern", "How many notes are spread evenly over the steps." },
            { ids::Shift, "Shift", "Moves the line up to four 1/16 steps earlier or later." },
            { ids::PatVary, "Pat vary", "Adds or removes notes at random." },
            { ids::Bias, "Bias", "Above zero the variation adds notes, below zero it removes them." },
            { ids::Length, "Length", "Note length as a share of one step. Overlaps on one pitch join up." },
            { ids::LenVary, "Len vary", "Random note lengths." },
            { ids::Velocity, "Velocity", "Base velocity." },
            { ids::VelVary, "Vel vary", "Random velocities." },
            { ids::PitchVary, "Pitch vary", "How often a note leaves the base note. At zero every note is the base note." },
            { ids::Spread, "Spread", "Low keeps pitches close to the base note, high pushes them to the ends of the range." },
            { ids::High, "Range up", "Highest random step above the base note, in semitones." },
            { ids::Low, "Range down", "Lowest random step below the base note, in semitones." },
            { ids::Offset, "Offset", "Transposes this line, in semitones." } };
        for (int i = 0; i < fw::kLines; ++i) {
            const int y = kRowTop + i * kRowH;
            auto lid = [i](int par) { return String(ids::line(i, par)); };
            auto& on = toggle(lid(ids::On), String(fw::lineName(i)).toUpperCase(), { 24, y + 8, 72, 26 }, "Switch this line on or off.");
            on.setColour(TextButton::buttonOnColourId, winds[i]);
            choice(lid(ids::Rate), {}, { 24, y + 38, 72, 22 });
            auto& fz = toggle(lid(ids::Freeze), "Freezes", { 24, y + 63, 72, 17 }, "Off keeps this line live inside the frozen zone.");
            fz.setColour(TextButton::buttonOnColourId, winds[i].withMultipliedBrightness(0.6f));
            int x = kKnobX;
            for (const auto& d : defs) {
                knob(lid(d.p), d.name, winds[i], { x, y + 8, kKnobW, 70 }, d.tip);
                x += kKnobW + 5;
            }
        }

        // bottom strip
        toggle(ids::mute, "Mute", { 16, 742, 70, 24 }, "Silence the lines, for example after dragging them into a clip.");
        toggle(ids::split, "Channel per line", { 92, 742, 124, 24 }, "Each line goes out on its own MIDI channel, counting up from Channel.");
        knob(ids::channel, "Channel", dim, { 222, 728, 60, 50 }, "MIDI output channel.");
        toggle(ids::synthOn, "Preview synth", { 874, 742, 118, 24 }, "Turn off when the notes drive another instrument.");
        knob(ids::synthVol, "Volume", dim, { 1004, 728, 60, 50 }, "Preview synth level.");
        knob(ids::tone, "Tone", dim, { 1076, 728, 60, 50 }, "Preview synth brightness.");

        presetBox.setBounds(330, 14, 250, 28);
        prev.setBounds(586, 14, 30, 28);
        next.setBounds(620, 14, 30, 28);
        save.setBounds(662, 14, 58, 28);
        load.setBounds(724, 14, 58, 28);
        drag.setBounds(1024, 14, 140, 28);
        timerCallback();
        startTimerHz(30);
    }

    void knob(const String& id, const String& name, Colour accent, Rectangle<int> r, const String& tip) {
        knobs.push_back(std::make_unique<Knob>(proc, id, name, accent, tip));
        knobs.back()->setBounds(r);
        addAndMakeVisible(*knobs.back());
    }
    void choice(const String& id, const String& caption, Rectangle<int> r) {
        Choice c;
        c.box = std::make_unique<ComboBox>();
        c.box->addItemList(static_cast<AudioParameterChoice*>(proc.apvts.getParameter(id))->choices, 1);
        c.link = std::make_unique<CA>(proc.apvts, id, *c.box);
        c.box->setBounds(r);
        c.caption = caption;
        addAndMakeVisible(*c.box);
        choices.push_back(std::move(c));
    }
    TextButton& toggle(const String& id, const String& name, Rectangle<int> r, const String& tip) {
        auto b = std::make_unique<TextButton>(name);
        b->setClickingTogglesState(true);
        b->setTooltip(tip);
        b->setBounds(r);
        addAndMakeVisible(*b);
        toggleLinks.push_back(std::make_unique<BA>(proc.apvts, id, *b));
        toggles.push_back(std::move(b));
        return *toggles.back();
    }

    void browse(bool saving) {
        WindsProcessor::userFolder().createDirectory();
        chooser = std::make_unique<FileChooser>(saving ? "Save preset" : "Load preset",
                                                WindsProcessor::userFolder().getChildFile(saving ? "My winds.fourwinds" : ""), "*.fourwinds");
        const int chooserFlags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                                 : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(chooserFlags, [this, saving](const FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == File()) return;
            if (saving) proc.saveUser(f.withFileExtension("fourwinds")); else proc.loadUser(f);
        });
    }

    void timerCallback() override {
        if (shownName != proc.presetName) {
            shownName = proc.presetName;
            presetBox.setSelectedId(0, dontSendNotification);
            presetBox.setTextWhenNothingSelected(shownName);
            presetBox.repaint();
        }
        for (int i = 0; i < fw::kLines; ++i) {
            const auto n = proc.hits[(size_t) i].load();
            const float was = glow[(size_t) i];
            glow[(size_t) i] = n != seen[(size_t) i] ? 1.f : was * 0.8f;
            seen[(size_t) i] = n;
            if (was > 0.01f || glow[(size_t) i] > 0.01f) repaint(8, kRowTop + i * kRowH, 12, kRowH);
        }
        retake.setEnabled(proc.apvts.getRawParameterValue(ids::freezeLen)->load() > 0.5f);
        roll.repaint();
    }

    void paint(Graphics& g) override {
        g.fillAll(bg);
        // a compass rose in the four line colours
        const Point<float> c(30.f, 28.f);
        for (int i = 0; i < fw::kLines; ++i) {
            const float a = MathConstants<float>::halfPi * (float) i;
            Path petal;
            petal.addTriangle(c.getPointOnCircumference(18.f, a), c.getPointOnCircumference(5.f, a - 1.1f), c.getPointOnCircumference(5.f, a + 1.1f));
            g.setColour(winds[i]);
            g.fillPath(petal);
        }
        g.setColour(text);
        g.setFont(font(24.f, true));
        g.drawText("FOUR WINDS", 56, 12, 220, 32, Justification::centredLeft);
        g.setColour(dim);
        g.setFont(font(11.f, true));
        for (const auto& ch : choices)
            if (ch.caption.isNotEmpty())
                g.drawText(ch.caption, ch.box->getX(), ch.box->getY() - 15, ch.box->getWidth(), 13, Justification::centredLeft);
        for (int i = 0; i < fw::kLines; ++i) {
            const Rectangle<float> row(8.f, (float) (kRowTop + i * kRowH), (float) kW - 16.f, (float) kRowH - 4.f);
            g.setColour(panel);
            g.fillRoundedRectangle(row, 8.f);
            g.setColour(winds[i].withAlpha(0.35f + 0.65f * glow[(size_t) i]));
            g.fillRoundedRectangle(row.withWidth(6.f + 5.f * glow[(size_t) i]), 3.f);
        }
    }
};

WindsEditor::WindsEditor(WindsProcessor& p) : AudioProcessorEditor(p) {
    look = std::make_unique<Look>();
    setLookAndFeel(look.get());
    content = std::make_unique<Content>(p);
    addAndMakeVisible(*content);
    setResizable(true, true);
    setResizeLimits(kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio((double) kW / kH);
    setSize(kW, kH);
}
WindsEditor::~WindsEditor() { content.reset(); setLookAndFeel(nullptr); }
void WindsEditor::paint(Graphics& g) { g.fillAll(bg); }
void WindsEditor::resized() { if (content) content->setTransform(AffineTransform::scale((float) getWidth() / kW)); }
