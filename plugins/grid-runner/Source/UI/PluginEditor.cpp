// Grid Runner editor: vector drawn, no image assets. Laid out at 1180 x 760 and scaled to the window.
#include "PluginEditor.h"
#include "../PluginProcessor.h"
#include "../Presets.h"
#include <array>
#include <vector>

using namespace juce;

namespace {
constexpr int kW = 1180, kH = 760;
const Colour bg { 0xff17141f }, panel { 0xff211d2d }, raised { 0xff2e2940 }, line { 0xff3d3654 },
             text { 0xffefeaf8 }, dim { 0xff948cab }, lime { 0xffc6f24e }, coral { 0xffff7a59 }, sky { 0xff62d0ff };

Font font(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }

struct Look : LookAndFeel_V4 {
    Look() {
        setColour(TextButton::buttonColourId, raised);
        setColour(TextButton::buttonOnColourId, lime);
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, bg);
        setColour(ComboBox::backgroundColourId, raised);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, dim);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, text);
        setColour(PopupMenu::highlightedBackgroundColourId, lime);
        setColour(PopupMenu::highlightedTextColourId, bg);
        setColour(Slider::trackColourId, lime.withAlpha(0.75f));
        setColour(Slider::backgroundColourId, raised);
        setColour(Slider::thumbColourId, text);
        setColour(Slider::textBoxTextColourId, text);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(ToggleButton::textColourId, text);
        setColour(ToggleButton::tickColourId, lime);
        setColour(ToggleButton::tickDisabledColourId, dim);
        setColour(AlertWindow::backgroundColourId, panel);
    }
};

//==============================================================================
// Pitch roll, velocity bars, gate and tie rows and the curve lane, all on one step grid.
class StepGrid : public Component, public SettableTooltipClient {
public:
    static constexpr int kLabel = 52, kRows = 25, kRowH = 13;
    static constexpr int rollH = kRows * kRowH, velY = rollH + 8, velH = 64, gateY = velY + velH + 6, rowH = 20,
                         tieY = gateY + rowH + 4, curveY = tieY + rowH + 8, curveH = 104, total = curveY + curveH;

    explicit StepGrid(GridProcessor& p) : proc(p) {
        setTooltip("Click or drag to write notes. Shift-click or right-click a note to tie it. Scroll to move up or down.");
    }
    int low = 6;                                             // lowest visible pitch

    void paint(Graphics& g) override {
        const auto& p = pattern();
        const int root = roundToInt(proc.apvts.getRawParameterValue(ids::root)->load());
        const int scale = roundToInt(proc.apvts.getRawParameterValue(ids::scale)->load());
        const int playing = proc.playPattern.load() == proc.currentPattern() ? proc.playStep.load() : -1;
        const float cw = cellW();

        for (int r = 0; r < kRows; ++r) {
            const int pitch = low + kRows - 1 - r;
            const Rectangle<float> row((float) kLabel, (float) (r * kRowH), (float) getWidth() - kLabel, (float) kRowH - 1.f);
            g.setColour(pitch % 12 == 0 ? raised.brighter(0.12f) : gr::inScale(scale, pitch) ? raised : panel);
            g.fillRect(row);
            g.setColour(pitch % 12 == 0 ? text : dim);
            g.setFont(font(10.5f, pitch % 12 == 0));
            g.drawText(MidiMessage::getMidiNoteName(root + pitch, true, true, 3), 0, r * kRowH, kLabel - 8, kRowH, Justification::centredRight);
        }
        g.setColour(panel);
        g.fillRect(kLabel, velY, getWidth() - kLabel, velH);
        g.fillRect(kLabel, curveY, getWidth() - kLabel, curveH);
        g.setColour(dim);
        g.setFont(font(11.f, true));
        g.drawText("VEL", 0, velY, kLabel - 8, velH, Justification::centredRight);
        g.drawText("GATE", 0, gateY, kLabel - 8, rowH, Justification::centredRight);
        g.drawText("TIE", 0, tieY, kLabel - 8, rowH, Justification::centredRight);
        g.drawText("CURVE", 0, curveY, kLabel - 8, curveH, Justification::centredRight);
        if (p.bipolar) { g.setColour(line); g.fillRect(kLabel, curveY + curveH / 2, getWidth() - kLabel, 1); }

        Path curve;
        for (int i = 0; i < gr::kMaxSteps; ++i) {
            const float x = kLabel + cw * (float) i;
            const auto& s = p.steps[(size_t) i];
            const bool used = i < p.length;
            const float a = used ? 1.f : 0.22f;
            if (i % 4 == 0) { g.setColour(line.brighter(0.25f)); g.fillRect(x, 0.f, 1.f, (float) total); }
            if (i == playing) { g.setColour(text.withAlpha(0.13f)); g.fillRect(x, 0.f, cw, (float) total); }

            const int row = low + kRows - 1 - s.pitch;
            const Colour note = s.vel >= 112 ? coral : lime;
            if (s.gate && row >= 0 && row < kRows) {
                const float w = s.tie ? cw + 1.f : cw - 3.f;
                g.setColour(note.withAlpha(a * (0.45f + 0.55f * (float) s.vel / 127.f)));
                g.fillRoundedRectangle(x + 1.5f, (float) (row * kRowH), w, (float) kRowH - 1.f, 3.f);
            } else if (s.gate) {                                       // off screen: mark the edge
                g.setColour(note.withAlpha(a));
                g.fillRect(x + 3.f, row < 0 ? 0.f : (float) rollH - 3.f, cw - 6.f, 3.f);
            }
            const float vh = (float) (velH - 6) * (float) s.vel / 127.f;
            g.setColour(s.gate ? note.withAlpha(a) : dim.withAlpha(0.25f * a));
            g.fillRoundedRectangle(x + 4.f, (float) (velY + velH - 3) - vh, jmax(2.f, cw - 8.f), vh, 2.f);

            g.setColour(s.gate ? note.withAlpha(a) : raised.withAlpha(a));
            g.fillRoundedRectangle(x + 2.f, (float) gateY, cw - 4.f, (float) rowH, 4.f);
            g.setColour(s.tie ? sky.withAlpha(a) : raised.withAlpha(a));
            g.fillRoundedRectangle(x + 2.f, (float) tieY, cw - 4.f, (float) rowH, 4.f);

            const float c = p.curve[(size_t) i];
            const float cy = (float) (curveY + curveH - 3) - c * (float) (curveH - 6);
            if (!p.smooth) {
                const float base = p.bipolar ? (float) curveY + curveH * 0.5f : (float) (curveY + curveH);
                g.setColour(sky.withAlpha(0.22f * a));
                g.fillRect(Rectangle<float>::leftTopRightBottom(x + 1.f, jmin(cy, base), x + cw - 1.f, jmax(cy, base)));
                g.setColour(sky.withAlpha(a));
                g.fillRect(x + 1.f, cy - 1.f, cw - 2.f, 2.f);
            } else if (used) {
                if (i == 0) curve.startNewSubPath(x, cy); else curve.lineTo(x, cy);
                if (i == p.length - 1) curve.lineTo(x + cw, (float) (curveY + curveH - 3) - p.curve[0] * (float) (curveH - 6));
                g.setColour(sky);
                g.fillEllipse(x - 2.5f, cy - 2.5f, 5.f, 5.f);
            }
        }
        g.setColour(sky);
        g.strokePath(curve, PathStrokeType(2.f));
        if (playing >= 0) { g.setColour(text); g.fillRect(kLabel + cw * (float) playing, (float) rollH + 2.f, cw, 3.f); }
    }

    void mouseDown(const MouseEvent& e) override {
        zone = zoneAt(e.y);
        if (zone == none || e.x < kLabel) { zone = none; return; }
        const int i = stepAt(e.x);
        const auto s = pattern().steps[(size_t) i];
        const bool alt = e.mods.isShiftDown() || e.mods.isPopupMenu();
        proc.beginEdit();
        if (zone == roll) {
            if (alt) { zone = tie; turnOn = !s.tie; }
            else turnOn = !(s.gate && s.pitch == pitchAt(e.y));
        }
        else if (zone == gateRow) turnOn = !s.gate;
        else if (zone == tie) turnOn = !s.tie;
        lastStep = i; lastY = (float) e.y;
        apply(i, (float) e.y);
    }
    void mouseDrag(const MouseEvent& e) override {
        if (zone == none) return;
        const int i = stepAt(e.x);
        // fill every step crossed, so quick strokes leave no gaps
        const int dir = i >= lastStep ? 1 : -1, n = std::abs(i - lastStep);
        for (int k = n == 0 ? 0 : 1; k <= n; ++k)
            apply(lastStep + dir * k, n == 0 ? (float) e.y : lastY + ((float) e.y - lastY) * (float) k / (float) n);
        lastStep = i; lastY = (float) e.y;
    }
    void mouseWheelMove(const MouseEvent&, const MouseWheelDetails& w) override {
        low = jlimit(0, gr::kMaxPitch - kRows + 1, low + (w.deltaY > 0 ? 2 : -2));
        repaint();
    }

private:
    enum Zone { none, roll, vel, gateRow, tie, curveZone };
    const gr::Pattern& pattern() const { return proc.data().p[(size_t) proc.currentPattern()]; }
    float cellW() const { return (float) (getWidth() - kLabel) / gr::kMaxSteps; }
    int stepAt(int x) const { return jlimit(0, gr::kMaxSteps - 1, (int) ((float) (x - kLabel) / cellW())); }
    int pitchAt(int y) const { return jlimit(0, gr::kMaxPitch, low + kRows - 1 - jlimit(0, kRows - 1, y / kRowH)); }
    static Zone zoneAt(int y) {
        if (y < rollH) return roll;
        if (y >= velY && y < velY + velH) return vel;
        if (y >= gateY && y < gateY + rowH) return gateRow;
        if (y >= tieY && y < tieY + rowH) return tie;
        if (y >= curveY) return curveZone;
        return none;
    }
    void apply(int i, float y) {
        proc.edit([&](gr::Pattern& p) {
            auto& s = p.steps[(size_t) i];
            switch (zone) {
                case roll:
                    if (turnOn) { s.gate = true; s.pitch = (uint8_t) pitchAt((int) y); }
                    else if (s.pitch == pitchAt((int) y)) { s.gate = false; s.tie = false; }
                    break;
                case vel: s.vel = (uint8_t) jlimit(1, 127, roundToInt(127.f * ((float) (velY + velH - 3) - y) / (float) (velH - 6))); break;
                case gateRow: s.gate = turnOn; if (!turnOn) s.tie = false; break;
                case tie: s.tie = turnOn && s.gate; break;
                case curveZone: p.curve[(size_t) i] = jlimit(0.f, 1.f, ((float) (curveY + curveH - 3) - y) / (float) (curveH - 6)); break;
                case none: break;
            }
        });
        repaint();
    }

    GridProcessor& proc;
    Zone zone = none;
    bool turnOn = true;
    int lastStep = 0;
    float lastY = 0.f;
};

struct DragMidi : Component, SettableTooltipClient {
    explicit DragMidi(GridProcessor& p) : proc(p) { setTooltip("Drag into a clip slot or the arrangement to keep this pattern as a MIDI clip."); }
    void paint(Graphics& g) override {
        g.setColour(lime);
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
    GridProcessor& proc;
    bool dragging = false;
};
} // namespace

//==============================================================================
struct GridEditor::Content : Component, private Timer {
    using SA = AudioProcessorValueTreeState::SliderAttachment;
    using BA = AudioProcessorValueTreeState::ButtonAttachment;
    using CA = AudioProcessorValueTreeState::ComboBoxAttachment;

    GridProcessor& proc;
    StepGrid grid { proc };
    DragMidi drag { proc };
    ComboBox presetBox, rateBox, dirBox;
    TextButton prev { "<" }, next { ">" }, save { "Save" }, load { "Load" }, undoB { "Undo" }, redoB { "Redo" };
    std::array<TextButton, gr::kBanks> banks;
    std::array<TextButton, gr::kPerBank> pats;
    TextButton copyB { "Copy" }, pasteB { "Paste" }, clearB { "Clear" };
    Slider length;
    ToggleButton smooth { "Smooth" }, bipolar { "Bipolar" };
    std::vector<std::unique_ptr<TextButton>> tools;
    struct Row { std::unique_ptr<Label> label; std::unique_ptr<Component> control; };
    std::vector<Row> side;
    std::vector<std::unique_ptr<SA>> sliderLinks;
    std::vector<std::unique_ptr<BA>> buttonLinks;
    std::vector<std::unique_ptr<CA>> comboLinks;
    std::unique_ptr<FileChooser> chooser;
    int shownVersion = -1, shownPattern = -1, shownStep = -2;
    uint32_t seed = (uint32_t) Time::currentTimeMillis();

    explicit Content(GridProcessor& p) : proc(p) {
        setSize(kW, kH);
        addAndMakeVisible(grid);
        addAndMakeVisible(drag);
        for (auto* c : std::initializer_list<Component*> { &presetBox, &prev, &next, &save, &load, &undoB, &redoB, &copyB, &pasteB, &clearB,
                                                          &rateBox, &dirBox, &length, &smooth, &bipolar })
            addAndMakeVisible(c);

        int id = 1;
        String category;
        for (const auto& f : gr::factoryPresets()) {
            if (category != f.category) { category = f.category; presetBox.addSectionHeading(category); }
            presetBox.addItem(f.name, id++);
        }
        presetBox.setTextWhenNothingSelected(proc.presetName);
        presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) { proc.loadFactory(presetBox.getSelectedId() - 1); refresh(); } };
        auto step = [this](int d) {
            const int n = (int) gr::factoryPresets().size();
            proc.loadFactory((proc.getCurrentProgram() + d + n) % n);
            refresh();
        };
        prev.onClick = [step] { step(-1); };
        next.onClick = [step] { step(1); };
        save.onClick = [this] { browse(true); };
        load.onClick = [this] { browse(false); };
        undoB.onClick = [this] { proc.undo(); refresh(); };
        redoB.onClick = [this] { proc.redo(); refresh(); };
        copyB.onClick = [this] { proc.copyPattern(); };
        pasteB.onClick = [this] { proc.pastePattern(); refresh(); };
        clearB.onClick = [this] { tool([](gr::Pattern& q) { gr::clearPattern(q); }); };

        for (int i = 0; i < gr::kBanks; ++i) {
            banks[(size_t) i].setButtonText(String::charToString((juce_wchar) ('A' + i)));
            banks[(size_t) i].onClick = [this, i] { proc.setParam(ids::pattern, (float) (i * 8 + proc.currentPattern() % 8)); refresh(); };
            addAndMakeVisible(banks[(size_t) i]);
        }
        for (int i = 0; i < gr::kPerBank; ++i) {
            pats[(size_t) i].onClick = [this, i] { proc.setParam(ids::pattern, (float) (proc.currentPattern() / 8 * 8 + i)); refresh(); };
            addAndMakeVisible(pats[(size_t) i]);
        }

        length.setSliderStyle(Slider::IncDecButtons);
        length.setTextBoxStyle(Slider::TextBoxLeft, false, 36, 26);
        length.setRange(1, gr::kMaxSteps, 1);
        length.onDragStart = [this] { proc.beginEdit(); };
        length.onValueChange = [this] { proc.edit([this](gr::Pattern& q) { q.length = roundToInt(length.getValue()); }); refresh(); };
        for (int i = 0; i < gr::kNumRates; ++i) rateBox.addItem(gr::rateName(i), i + 1);
        for (int i = 0; i < gr::kNumDirections; ++i) dirBox.addItem(gr::directionName(i), i + 1);
        rateBox.onChange = [this] { tool([this](gr::Pattern& q) { q.rate = rateBox.getSelectedId() - 1; }); };
        dirBox.onChange = [this] { tool([this](gr::Pattern& q) { q.direction = dirBox.getSelectedId() - 1; }); };
        smooth.onClick = [this] { tool([this](gr::Pattern& q) { q.smooth = smooth.getToggleState(); }); };
        bipolar.onClick = [this] { tool([this](gr::Pattern& q) { q.bipolar = bipolar.getToggleState(); }); };

        addTool("< Shift", "Rotate the pattern one step left", [](gr::Pattern& q) { gr::shiftSteps(q, -1); });
        addTool("Shift >", "Rotate the pattern one step right", [](gr::Pattern& q) { gr::shiftSteps(q, 1); });
        addTool("Note -", "All notes down a semitone", [](gr::Pattern& q) { gr::transposePattern(q, -1); });
        addTool("Note +", "All notes up a semitone", [](gr::Pattern& q) { gr::transposePattern(q, 1); });
        addTool("Oct -", "All notes down an octave", [](gr::Pattern& q) { gr::transposePattern(q, -12); });
        addTool("Oct +", "All notes up an octave", [](gr::Pattern& q) { gr::transposePattern(q, 12); });
        addTool("Reverse", "Play the written steps back to front", [](gr::Pattern& q) { gr::reversePattern(q); });
        addTool("Random", "New notes, accents and ties in the chosen scale", [this](gr::Pattern& q) {
            const int scale = roundToInt(proc.apvts.getRawParameterValue(ids::scale)->load());
            gr::randomizeNotes(q, scale, 12, 36, 0.72f, 0.14f, ++seed);
        });
        addTool("Alter", "Swap some notes around, keeping the rhythm", [this](gr::Pattern& q) { gr::alterPattern(q, ++seed); });
        addTool("Rnd curve", "Draw a new random curve", [this](gr::Pattern& q) { gr::randomizeCurve(q, ++seed); });

        addChoice("Run mode", ids::trigger);
        addChoice("Pattern change", ids::switchMode);
        addChoice("Scale", ids::scale);
        addSlider("Root", ids::root);
        addSlider("Transpose", ids::transpose);
        addSlider("Gate length", ids::gate);
        addSlider("Swing", ids::swing);
        addSlider("Velocity +/-", ids::accent);
        addToggle("Mute notes", ids::mute);
        addToggle("Keys transpose", ids::followKeys);
        addToggle("Low keys pick pattern", ids::keySelect);
        addToggle("Send curve as CC", ids::curveOn);
        addSlider("CC number", ids::cc);
        addSlider("MIDI channel", ids::channel);
        addToggle("Preview synth", ids::synthOn);
        addSlider("Volume", ids::synthVol);
        addSlider("Tone", ids::tone);
        addSlider("Release", ids::release);

        layout();
        refresh();
        startTimerHz(30);
    }

    void addTool(const String& name, const String& tip, std::function<void(gr::Pattern&)> fn) {
        auto b = std::make_unique<TextButton>(name);
        b->setTooltip(tip);
        b->onClick = [this, fn] { tool(fn); };
        addAndMakeVisible(*b);
        tools.push_back(std::move(b));
    }
    void tool(const std::function<void(gr::Pattern&)>& fn) {
        proc.beginEdit();
        proc.edit(fn);
        refresh();
    }
    Component& addRow(const String& name, std::unique_ptr<Component> c) {
        auto l = std::make_unique<Label>(String(), name);
        l->setFont(font(12.f));
        l->setColour(Label::textColourId, dim);
        addAndMakeVisible(*l);
        addAndMakeVisible(*c);
        side.push_back({ std::move(l), std::move(c) });
        return *side.back().control;
    }
    void addChoice(const String& name, const char* id) {
        auto c = std::make_unique<ComboBox>();
        c->addItemList(static_cast<AudioParameterChoice*>(proc.apvts.getParameter(id))->choices, 1);
        auto& r = static_cast<ComboBox&>(addRow(name, std::move(c)));
        comboLinks.push_back(std::make_unique<CA>(proc.apvts, id, r));
    }
    void addSlider(const String& name, const char* id) {
        auto s = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
        s->setTextBoxStyle(Slider::TextBoxRight, false, 44, 20);
        auto& r = static_cast<Slider&>(addRow(name, std::move(s)));
        sliderLinks.push_back(std::make_unique<SA>(proc.apvts, id, r));
    }
    void addToggle(const String& name, const char* id) {
        auto& r = static_cast<ToggleButton&>(addRow({}, std::make_unique<ToggleButton>(name)));
        buttonLinks.push_back(std::make_unique<BA>(proc.apvts, id, r));
    }

    void browse(bool saving) {
        GridProcessor::userFolder().createDirectory();
        chooser = std::make_unique<FileChooser>(saving ? "Save preset" : "Load preset",
                                                GridProcessor::userFolder().getChildFile(saving ? "My pattern.gridrunner" : ""), "*.gridrunner");
        const int chooserFlags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                                 : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(chooserFlags, [this, saving](const FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == File()) return;
            if (saving) proc.saveUser(f.withFileExtension("gridrunner")); else proc.loadUser(f);
            refresh();
        });
    }

    void layout() {
        presetBox.setBounds(250, 16, 240, 28);
        prev.setBounds(496, 16, 30, 28);
        next.setBounds(530, 16, 30, 28);
        save.setBounds(570, 16, 58, 28);
        load.setBounds(632, 16, 58, 28);
        undoB.setBounds(720, 16, 58, 28);
        redoB.setBounds(782, 16, 58, 28);
        drag.setBounds(1024, 16, 140, 28);
        for (int i = 0; i < gr::kBanks; ++i) banks[(size_t) i].setBounds(58 + i * 34, 62, 31, 28);
        for (int i = 0; i < gr::kPerBank; ++i) pats[(size_t) i].setBounds(246 + i * 52, 62, 48, 28);
        copyB.setBounds(688, 62, 54, 28);
        pasteB.setBounds(746, 62, 54, 28);
        clearB.setBounds(804, 62, 54, 28);
        length.setBounds(68, 104, 100, 26);
        rateBox.setBounds(226, 104, 86, 26);
        dirBox.setBounds(392, 104, 124, 26);
        smooth.setBounds(540, 104, 90, 26);
        bipolar.setBounds(634, 104, 90, 26);
        grid.setBounds(16, 142, 892, StepGrid::total);
        int x = 68;
        for (auto& b : tools) {
            b->setBounds(x, 142 + StepGrid::total + 12, 80, 28);
            x += 84;
        }
        int y = 66;
        for (auto& r : side) {
            const bool toggle = dynamic_cast<ToggleButton*>(r.control.get()) != nullptr;
            r.label->setBounds(928, y, 92, 24);
            r.control->setBounds(toggle ? 930 : 1022, y, toggle ? 234 : 142, 24);
            y += toggle ? 30 : 36;
        }
    }

    void refresh() {
        shownVersion = proc.dataVersion.load();
        shownPattern = proc.currentPattern();
        const auto& q = proc.data().p[(size_t) shownPattern];
        length.setValue(q.length, dontSendNotification);
        rateBox.setSelectedId(q.rate + 1, dontSendNotification);
        dirBox.setSelectedId(q.direction + 1, dontSendNotification);
        smooth.setToggleState(q.smooth, dontSendNotification);
        bipolar.setToggleState(q.bipolar, dontSendNotification);
        presetBox.setSelectedId(0, dontSendNotification);
        presetBox.setTextWhenNothingSelected(proc.presetName);
        for (int i = 0; i < gr::kBanks; ++i) banks[(size_t) i].setToggleState(i == shownPattern / 8, dontSendNotification);
        for (int i = 0; i < gr::kPerBank; ++i) {
            const int n = shownPattern / 8 * 8 + i;
            const bool used = !proc.data().p[(size_t) n].isEmpty();
            pats[(size_t) i].setButtonText(String(i + 1) + (used ? String(CharPointer_UTF8(" \xe2\x80\xa2")) : String()));
            pats[(size_t) i].setToggleState(i == shownPattern % 8, dontSendNotification);
        }
        repaint();
        grid.repaint();
    }

    void timerCallback() override {
        if (proc.dataVersion.load() != shownVersion || proc.currentPattern() != shownPattern) refresh();
        const int s = proc.playStep.load() + proc.playPattern.load() * 64;
        if (s != shownStep) { shownStep = s; grid.repaint(); repaint(16, 90, 892, 8); }
        else grid.repaint();             // parameter changes such as root and scale
    }

    void paint(Graphics& g) override {
        g.fillAll(bg);
        g.setColour(lime);
        g.setFont(font(24.f, true));
        g.drawText("GRID RUNNER", 18, 14, 200, 32, Justification::centredLeft);
        g.setColour(panel);
        g.fillRoundedRectangle(918.f, 56.f, 254.f, 694.f, 8.f);
        g.setColour(dim);
        g.setFont(font(11.f, true));
        g.drawText("BANK", 18, 62, 46, 28, Justification::centredLeft);
        g.drawText("PATTERN", 190, 62, 52, 28, Justification::centredRight);
        g.drawText("STEPS", 18, 104, 48, 26, Justification::centredLeft);
        g.drawText("RATE", 180, 104, 42, 26, Justification::centredRight);
        g.drawText("ORDER", 326, 104, 60, 26, Justification::centredRight);
        g.drawText("TOOLS", 18, 142 + StepGrid::total + 12, 48, 28, Justification::centredLeft);
        const int playing = proc.playPattern.load();
        if (playing >= 0 && playing / 8 == proc.currentPattern() / 8) {
            g.setColour(coral);
            g.fillRect(246 + (playing % 8) * 52 + 4, 92, 40, 3);
        }
    }
};

GridEditor::GridEditor(GridProcessor& p) : AudioProcessorEditor(p) {
    look = std::make_unique<Look>();
    setLookAndFeel(look.get());
    content = std::make_unique<Content>(p);
    addAndMakeVisible(*content);
    setResizable(true, true);
    setResizeLimits(kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio((double) kW / kH);
    setSize(kW, kH);
}
GridEditor::~GridEditor() { content.reset(); setLookAndFeel(nullptr); }
void GridEditor::paint(Graphics& g) { g.fillAll(bg); }
void GridEditor::resized() { if (content) content->setTransform(AffineTransform::scale((float) getWidth() / kW)); }
