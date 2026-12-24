// Drum Lanes editor. All drawing is vector code; the layout is designed at 1180 x 640 and scaled.
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

namespace {
constexpr int W = 1180, H = 640;
constexpr int kRowTop = 104, kRowH = 54;
constexpr int kGridX = 214, kCellW = 38, kGridW = kCellW * dl::kSteps;

const Colour bg { 0xff17151c }, panel { 0xff221f2a }, cell { 0xff2c2836 }, cellBeat { 0xff35303f },
             ink { 0xffece7f2 }, dim { 0xff8d86a0 }, amber { 0xffffb547 };
const Colour laneColour[dl::kLanes] = { Colour(0xffff6b5e), Colour(0xffff9f45), Colour(0xffffd23f), Colour(0xff9bd65a),
                                        Colour(0xff45cfa4), Colour(0xff4fb3ff), Colour(0xff8f8cff), Colour(0xffe27cd8) };

Font font(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }

enum Mode { Steps = 0, Velocity, Repeat, Chance };

//==============================================================================
class StepGrid : public Component, public SettableTooltipClient {
public:
    explicit StepGrid(DrumLanesProcessor& p) : proc(p) {
        setTooltip("Click to add or remove steps. In Velocity, Repeat and Chance views drag up or down. Right-click removes.");
    }
    Mode mode = Steps;

    void paint(Graphics& g) override {
        const auto bank = proc.bank();
        const auto& pat = bank.patterns[(size_t) proc.editPattern()];
        const double pos = proc.playPosition.load();
        const bool showHead = pos >= 0.0 && proc.playingPattern.load() == proc.editPattern();
        for (int l = 0; l < dl::kLanes; ++l) {
            const auto& lane = pat.lanes[(size_t) l];
            const int head = showHead ? dl::stepForTick(lane, bank.seed, l, (long long) std::floor(pos / dl::rateBeats(lane.rate))) : -1;
            for (int i = 0; i < dl::kSteps; ++i) {
                const auto r = Rectangle<float>((float) (i * kCellW) + 2.f, (float) (l * kRowH) + 4.f,
                                                (float) kCellW - 4.f, (float) kRowH - 8.f);
                const bool inside = i < lane.length;
                g.setColour((i / 4 % 2 == 0 ? cellBeat : cell).withAlpha(inside ? 1.f : 0.3f));
                g.fillRoundedRectangle(r, 5.f);
                const auto& s = lane.steps[(size_t) i];
                if (s.on) drawStep(g, r, s, laneColour[l].withMultipliedAlpha(inside ? 1.f : 0.25f));
                if (i == head) {
                    g.setColour(ink.withAlpha(0.9f));
                    g.drawRoundedRectangle(r.reduced(0.5f), 5.f, 1.6f);
                }
            }
        }
    }

    void mouseDown(const MouseEvent& e) override {
        int l, i;
        if (!locate(e.position, l, i)) return;
        proc.pushUndo();
        const bool on = stepAt(l, i).on != 0;
        erasing = e.mods.isPopupMenu() || (mode == Steps && on);
        dragLane = l;
        apply(e.position);
    }
    void mouseDrag(const MouseEvent& e) override { apply(e.position); }
    void mouseUp(const MouseEvent&) override { dragLane = -1; }

private:
    bool locate(Point<float> p, int& lane, int& step) const {
        lane = (int) std::floor(p.y / kRowH);
        step = (int) std::floor(p.x / kCellW);
        return lane >= 0 && lane < dl::kLanes && step >= 0 && step < dl::kSteps;
    }
    dl::Step stepAt(int l, int i) const {
        return proc.bank().patterns[(size_t) proc.editPattern()].lanes[(size_t) l].steps[(size_t) i];
    }
    void apply(Point<float> p) {
        if (dragLane < 0) return;
        const int i = jlimit(0, dl::kSteps - 1, (int) std::floor(p.x / kCellW));
        const float v = jlimit(0.f, 1.f, 1.f - (p.y - (float) (dragLane * kRowH) - 4.f) / (float) (kRowH - 8));
        const int pattern = proc.editPattern(), lane = dragLane;
        const Mode m = mode;
        const bool erase = erasing;
        proc.edit([=](dl::Bank& b) {
            auto& s = b.patterns[(size_t) pattern].lanes[(size_t) lane].steps[(size_t) i];
            if (erase) { s.on = 0; return; }
            s.on = 1;
            if (m == Velocity) s.velocity = (uint8_t) jlimit(1, 127, roundToInt(v * 127.f));
            if (m == Repeat) s.repeat = (uint8_t) jlimit(1, dl::kMaxRepeat, 1 + (int) (v * 3.999f));
            if (m == Chance) s.chance = (uint8_t) jlimit(0, 100, roundToInt(v * 20.f) * 5);
        }, false);
        repaint();
    }
    void drawStep(Graphics& g, Rectangle<float> r, const dl::Step& s, Colour c) const {
        if (mode == Steps) {
            g.setColour(c.withMultipliedAlpha(0.35f + 0.65f * s.velocity / 127.f));
            g.fillRoundedRectangle(r.reduced(3.f), 4.f);
            g.setColour(bg);
            for (int k = 1; k < s.repeat; ++k)
                g.fillRect(r.getX() + r.getWidth() * (float) k / s.repeat - 1.f, r.getY() + 3.f, 2.f, r.getHeight() - 6.f);
            if (s.chance < 100) {
                g.setFont(font(11.f, true));
                g.drawText("?", r, Justification::centred);
            }
            return;
        }
        const float amount = mode == Velocity ? s.velocity / 127.f : mode == Repeat ? s.repeat / 4.f : s.chance / 100.f;
        const auto area = r.reduced(3.f);
        g.setColour(c.withMultipliedAlpha(0.18f));
        g.fillRoundedRectangle(area, 3.f);
        g.setColour(c);
        g.fillRoundedRectangle(area.withTop(area.getBottom() - area.getHeight() * amount), 3.f);
        g.setColour(ink);
        g.setFont(font(10.f, true));
        g.drawText(mode == Repeat ? "x" + String((int) s.repeat) : String((int) (mode == Velocity ? s.velocity : s.chance)),
                   area, Justification::centred);
    }

    DrumLanesProcessor& proc;
    int dragLane = -1;
    bool erasing = false;
};

//==============================================================================
class DragMidi : public Component, public SettableTooltipClient {
public:
    explicit DragMidi(DrumLanesProcessor& p) : proc(p) {
        setTooltip("Drag into a Live clip slot or track to drop this pattern as a MIDI clip.");
        setMouseCursor(MouseCursor::DraggingHandCursor);
    }
    void paint(Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.f);
        g.setColour(amber.withAlpha(isMouseOver() ? 0.3f : 0.16f));
        g.fillRoundedRectangle(r, 6.f);
        g.setColour(amber);
        g.drawRoundedRectangle(r, 6.f, 1.2f);
        g.setFont(font(13.f, true));
        g.drawText("DRAG MIDI", getLocalBounds(), Justification::centred);
    }
    void mouseEnter(const MouseEvent&) override { repaint(); }
    void mouseExit(const MouseEvent&) override { repaint(); }
    void mouseDown(const MouseEvent&) override { dragging = false; }
    void mouseDrag(const MouseEvent&) override {
        if (dragging) return;
        dragging = true;
        DragAndDropContainer::performExternalDragDropOfFiles({ proc.createMidiExportFile().getFullPathName() }, false, this);
    }
private:
    DrumLanesProcessor& proc;
    bool dragging = false;
};

struct LaneControls {
    ComboBox note, rate, direction;
    TextButton mute { "M" }, solo { "S" }, left { "<" }, right { ">" }, dice { "RND" }, alter { "ALT" }, clear { "CLR" };
    Slider length { Slider::IncDecButtons, Slider::TextBoxLeft };
    Slider slide { Slider::LinearBar, Slider::TextBoxLeft };
    std::unique_ptr<ButtonParameterAttachment> muteAttach, soloAttach;
};
} // namespace

//==============================================================================
class DrumLanesEditor::Content : public Component, private Timer {
public:
    explicit Content(DrumLanesProcessor& p) : proc(p), grid(p), drag(p) {
        auto& apvts = proc.apvts;
        auto add = [this](Component& c) { addAndMakeVisible(c); };

        add(preset); add(prev); add(next); add(save); add(undo); add(redo);
        preset.setTextWhenNothingSelected("Preset");
        preset.onChange = [this] {
            const int id = preset.getSelectedId();
            if (id >= 1000) proc.loadUserPreset(userFiles[id - 1000]);
            else if (id >= 1) proc.loadFactoryPreset(id - 1);
        };
        prev.onClick = [this] { stepPreset(-1); };
        next.onClick = [this] { stepPreset(1); };
        save.onClick = [this] { askName(); };
        undo.onClick = [this] { proc.undo(); };
        redo.onClick = [this] { proc.redo(); };

        for (int i = 0; i < dl::kPatterns; ++i) {
            auto& b = patterns[i];
            b.setButtonText(String::charToString((juce_wchar) ('A' + i)));
            b.setTooltip("Pattern " + b.getButtonText() + ". Also played by MIDI note " + String(24 + i) + ".");
            b.onClick = [this, i] { proc.selectPattern(i); };
            add(b);
        }
        add(copy); add(paste);
        copy.onClick = [this] { clipboard = proc.bank().patterns[(size_t) proc.editPattern()]; haveClipboard = true; };
        paste.onClick = [this] {
            if (!haveClipboard) return;
            const int at = proc.editPattern();
            proc.edit([this, at](dl::Bank& b) { b.patterns[(size_t) at] = clipboard; });
        };

        static const char* const modeNames[] = { "Steps", "Velocity", "Repeat", "Chance" };
        for (int i = 0; i < 4; ++i) {
            auto& b = modes[i];
            b.setButtonText(modeNames[i]);
            b.onClick = [this, i] { grid.mode = (Mode) i; grid.repaint(); refresh(); };
            add(b);
        }
        add(grid);

        for (int l = 0; l < dl::kLanes; ++l) buildLane(l);

        knob(0, "shuffle"); knob(1, "gate"); knob(2, "chance"); knob(3, "velocity"); knob(4, "volume");
        combo(patSwitch, patSwitchAttach, "patSwitch", "When a new pattern takes over.");
        combo(sync, syncAttach, "sync", "Follow Live's transport, or run on its own.");
        for (int i = 1; i <= 16; ++i) { channel.addItem("Ch " + String(i), i); }
        channelAttach = std::make_unique<ComboBoxParameterAttachment>(*apvts.getParameter("channel"), channel);
        for (int i = 1; i <= 16; ++i) bars.addItem(String(i) + (i == 1 ? " bar" : " bars"), i);
        barsAttach = std::make_unique<ComboBoxParameterAttachment>(*apvts.getParameter("bars"), bars);
        add(channel); add(bars); add(drag);
        toggle(midiOut, midiAttach, "midiOut");
        toggle(synth, synthAttach, "synth");
        toggle(keys, keysAttach, "keys");

        fillPresets();
        refresh();
        startTimerHz(30);
    }

    void paint(Graphics& g) override {
        g.fillAll(bg);
        g.setColour(panel);
        g.fillRoundedRectangle(8.f, (float) kRowTop - 6.f, (float) W - 16.f, (float) (kRowH * dl::kLanes) + 12.f, 8.f);
        g.fillRoundedRectangle(8.f, 556.f, (float) W - 16.f, 76.f, 8.f);

        g.setFont(font(22.f, true));
        g.setColour(ink);
        g.drawText("DRUM", 16, 10, 70, 30, Justification::centredLeft);
        g.setColour(amber);
        g.drawText("LANES", 84, 10, 90, 30, Justification::centredLeft);

        g.setColour(dim);
        g.setFont(font(10.f, true));
        g.drawText("PATTERN", 16, 54, 70, 26, Justification::centredLeft);
        static const char* const heads[] = { "STEPS", "STEP TIME", "DIRECTION", "SLIDE %" };
        static const int headX[] = { 832, 894, 970, 1064 };
        for (int i = 0; i < 4; ++i) g.drawText(heads[i], headX[i], 82, 90, 14, Justification::centredLeft);
        static const char* const knobNames[] = { "SHUFFLE", "GATE", "CHANCE", "VELOCITY", "KIT VOL" };
        for (int i = 0; i < 5; ++i) g.drawText(knobNames[i], 20 + i * 70, 614, 66, 14, Justification::centred);
        g.drawText("PATTERN CHANGE", 384, 562, 110, 14, Justification::centredLeft);
        g.drawText("PLAY", 500, 562, 100, 14, Justification::centredLeft);
        g.drawText("MIDI CHANNEL", 606, 562, 90, 14, Justification::centredLeft);
        g.drawText("CLIP LENGTH", 948, 562, 90, 14, Justification::centredLeft);

        for (int l = 0; l < dl::kLanes; ++l) {
            const float y = (float) (kRowTop + l * kRowH);
            g.setColour(laneColour[l].withAlpha(0.35f + 0.65f * lamp[l]));
            g.fillRoundedRectangle(16.f, y + 8.f, 5.f, (float) kRowH - 16.f, 2.f);
            g.setColour(ink);
            g.setFont(font(13.f, true));
            g.drawText(dl::laneName(l), 28, (int) y + 6, 90, 20, Justification::centredLeft);
        }
    }

    void resized() override {
        preset.setBounds(230, 12, 250, 28); prev.setBounds(194, 12, 30, 28); next.setBounds(486, 12, 30, 28);
        save.setBounds(524, 12, 60, 28); undo.setBounds(1040, 12, 60, 28); redo.setBounds(1108, 12, 60, 28);
        for (int i = 0; i < dl::kPatterns; ++i) patterns[i].setBounds(82 + i * 36, 54, 32, 26);
        copy.setBounds(378, 54, 56, 26); paste.setBounds(438, 54, 56, 26);
        for (int i = 0; i < 4; ++i) modes[i].setBounds(kGridX + 300 + i * 78, 54, 74, 26);
        grid.setBounds(kGridX, kRowTop, kGridW, kRowH * dl::kLanes);
        for (int l = 0; l < dl::kLanes; ++l) {
            auto& c = lanes[l];
            const int y = kRowTop + l * kRowH;
            c.note.setBounds(28, y + 28, 86, 20);
            c.mute.setBounds(122, y + 14, 26, 26); c.solo.setBounds(152, y + 14, 26, 26);
            c.length.setBounds(828, y + 14, 60, 26);
            c.rate.setBounds(891, y + 14, 74, 26);
            c.direction.setBounds(968, y + 14, 92, 26);
            c.slide.setBounds(1064, y + 16, 46, 22);
            c.left.setBounds(1116, y + 5, 24, 21); c.right.setBounds(1142, y + 5, 24, 21);
            c.dice.setBounds(1116, y + 29, 50, 21);
            c.alter.setBounds(180, y + 6, 32, 20); c.clear.setBounds(180, y + 29, 32, 20);
        }
        for (int i = 0; i < 5; ++i) knobs[i].setBounds(20 + i * 70, 556, 66, 60);
        patSwitch.setBounds(384, 580, 108, 28); sync.setBounds(500, 580, 100, 28); channel.setBounds(606, 580, 76, 28);
        midiOut.setBounds(696, 566, 120, 24); synth.setBounds(696, 594, 120, 24); keys.setBounds(818, 594, 124, 24);
        bars.setBounds(948, 580, 80, 28); drag.setBounds(1040, 570, 124, 44);
    }

private:
    void buildLane(int l) {
        auto& c = lanes[l];
        for (Component* x : std::initializer_list<Component*> { &c.note, &c.rate, &c.direction, &c.mute, &c.solo, &c.left,
                                                               &c.right, &c.dice, &c.alter, &c.clear, &c.length, &c.slide })
            addAndMakeVisible(x);
        for (int n = 0; n < 128; ++n)
            c.note.addItem(MidiMessage::getMidiNoteName(n, true, true, 3) + " (" + String(n) + ")", n + 1);
        for (int r = 0; r < dl::kNumRates; ++r) c.rate.addItem(dl::rateName(r), r + 1);
        for (int d = 0; d < dl::kNumDirections; ++d) c.direction.addItem(dl::directionName(d), d + 1);
        c.length.setRange(1, dl::kSteps, 1);
        c.length.setTextBoxStyle(Slider::TextBoxLeft, false, 30, 26);
        c.slide.setRange(-50, 50, 1);
        c.slide.setDoubleClickReturnValue(true, 0.0);

        c.note.setTooltip("MIDI note this lane sends.");
        c.slide.setTooltip("Push this lane earlier or later, in percent of a step.");
        c.left.setTooltip("Rotate the lane one step earlier.");
        c.right.setTooltip("Rotate the lane one step later.");
        c.dice.setTooltip("Write a random lane.");
        c.alter.setTooltip("Reorder the steps you already have.");
        c.clear.setTooltip("Empty this lane.");

        c.note.onChange = [this, l] {
            const int n = lanes[l].note.getSelectedId() - 1;
            if (n >= 0) proc.edit([l, n](dl::Bank& b) { b.notes[(size_t) l] = (uint8_t) n; });
        };
        c.rate.onChange = [this, l] { const int v = lanes[l].rate.getSelectedId() - 1;
            if (v >= 0) editLane(l, [v](dl::Lane& x) { x.rate = (uint8_t) v; }); };
        c.direction.onChange = [this, l] { const int v = lanes[l].direction.getSelectedId() - 1;
            if (v >= 0) editLane(l, [v](dl::Lane& x) { x.direction = (uint8_t) v; }); };
        c.length.onValueChange = [this, l] { const int v = (int) lanes[l].length.getValue();
            editLane(l, [v](dl::Lane& x) { x.length = (uint8_t) v; }); };
        c.slide.onDragStart = [this] { proc.pushUndo(); };
        c.slide.onValueChange = [this, l] { const int v = (int) lanes[l].slide.getValue();
            editLane(l, [v](dl::Lane& x) { x.slide = (int8_t) v; }, false); };
        c.left.onClick = [this, l] { editLane(l, [](dl::Lane& x) { dl::shiftLane(x, -1); }); };
        c.right.onClick = [this, l] { editLane(l, [](dl::Lane& x) { dl::shiftLane(x, 1); }); };
        c.dice.onClick = [this, l] { const auto seed = (uint32_t) Random::getSystemRandom().nextInt();
            editLane(l, [l, seed](dl::Lane& x) { dl::randomiseLane(x, l, seed); }); };
        c.alter.onClick = [this, l] { const auto seed = (uint32_t) Random::getSystemRandom().nextInt();
            editLane(l, [seed](dl::Lane& x) { dl::alterLane(x, seed); }); };
        c.clear.onClick = [this, l] { editLane(l, [](dl::Lane& x) { x.steps = {}; }); };

        const auto n = String(l + 1);
        c.mute.setClickingTogglesState(true); c.solo.setClickingTogglesState(true);
        c.mute.setColour(TextButton::buttonOnColourId, Colour(0xffc4475a));
        c.solo.setColour(TextButton::buttonOnColourId, Colour(0xffb98a1f));
        c.muteAttach = std::make_unique<ButtonParameterAttachment>(*proc.apvts.getParameter("mute" + n), c.mute);
        c.soloAttach = std::make_unique<ButtonParameterAttachment>(*proc.apvts.getParameter("solo" + n), c.solo);
    }

    void editLane(int l, std::function<void(dl::Lane&)> change, bool undoable = true) {
        const int pattern = proc.editPattern();
        proc.edit([&](dl::Bank& b) { change(b.patterns[(size_t) pattern].lanes[(size_t) l]); }, undoable);
    }

    void knob(int i, const char* id) {
        auto& k = knobs[i];
        k.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle(Slider::TextBoxBelow, false, 60, 14);
        addAndMakeVisible(k);
        knobAttach[i] = std::make_unique<SliderParameterAttachment>(*proc.apvts.getParameter(id), k);
    }
    void combo(ComboBox& box, std::unique_ptr<ComboBoxParameterAttachment>& a, const char* id, const String& tip) {
        auto* p = proc.apvts.getParameter(id);
        box.addItemList(p->getAllValueStrings(), 1);
        box.setTooltip(tip);
        a = std::make_unique<ComboBoxParameterAttachment>(*p, box);
        addAndMakeVisible(box);
    }
    void toggle(ToggleButton& b, std::unique_ptr<ButtonParameterAttachment>& a, const char* id) {
        a = std::make_unique<ButtonParameterAttachment>(*proc.apvts.getParameter(id), b);
        addAndMakeVisible(b);
    }

    void fillPresets() {
        preset.clear(dontSendNotification);
        for (int i = 0; i < dlp::numFactory(); ++i) preset.addItem(dlp::factoryName(i), i + 1);
        userFiles = dlp::userFiles();
        if (!userFiles.isEmpty()) preset.addSectionHeading("Yours");
        for (int i = 0; i < userFiles.size(); ++i) preset.addItem(userFiles[i].getFileNameWithoutExtension(), 1000 + i);
        shownName.clear();
    }

    void stepPreset(int by) {
        const int n = dlp::numFactory();
        proc.loadFactoryPreset((jmax(0, proc.factoryIndex()) + by + n) % n);
    }

    void askName() {
        naming = std::make_unique<AlertWindow>("Save preset", "Name your preset", MessageBoxIconType::NoIcon);
        naming->addTextEditor("name", proc.presetName());
        naming->addButton("Save", 1, KeyPress(KeyPress::returnKey));
        naming->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        addAndMakeVisible(*naming);
        naming->centreAroundComponent(this, naming->getWidth(), naming->getHeight());
        naming->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<Content>(this)](int result) {
            if (safe == nullptr || safe->naming == nullptr) return;
            if (result == 1 && safe->proc.saveUserPreset(safe->naming->getTextEditorContents("name"))) safe->fillPresets();
            safe->naming.reset();
        }), false);
    }

    void refresh() {
        const auto bank = proc.bank();
        const int pattern = proc.editPattern();
        for (int l = 0; l < dl::kLanes; ++l) {
            auto& c = lanes[l];
            const auto& x = bank.patterns[(size_t) pattern].lanes[(size_t) l];
            c.note.setSelectedId(bank.notes[(size_t) l] + 1, dontSendNotification);
            c.rate.setSelectedId(x.rate + 1, dontSendNotification);
            c.direction.setSelectedId(x.direction + 1, dontSendNotification);
            c.length.setValue(x.length, dontSendNotification);
            if (!c.slide.isMouseButtonDown()) c.slide.setValue(x.slide, dontSendNotification);
        }
        for (int i = 0; i < dl::kPatterns; ++i) {
            bool used = false;
            for (const auto& l : bank.patterns[(size_t) i].lanes)
                for (const auto& s : l.steps) used = used || s.on;
            patterns[i].setColour(TextButton::buttonColourId, i == pattern ? amber : (used ? cellBeat.brighter(0.15f) : cell));
            patterns[i].setColour(TextButton::textColourOffId, i == pattern ? bg : (used ? ink : dim));
        }
        for (int i = 0; i < 4; ++i) {
            modes[i].setColour(TextButton::buttonColourId, i == (int) grid.mode ? amber : cell);
            modes[i].setColour(TextButton::textColourOffId, i == (int) grid.mode ? bg : ink);
        }
        const auto name = proc.presetName();
        if (name != shownName) {
            shownName = name;
            preset.setText(name, dontSendNotification);
        }
    }

    void timerCallback() override {
        const int rev = proc.revision(), pattern = proc.editPattern();
        const double pos = proc.playPosition.load();
        for (int l = 0; l < dl::kLanes; ++l) {
            const int hits = proc.flash[l].load();
            const float was = lamp[l];
            lamp[l] = hits != seen[l] ? 1.f : lamp[l] * 0.7f;
            seen[l] = hits;
            if (std::abs(was - lamp[l]) > 0.02f) repaint(16, kRowTop + l * kRowH, 6, kRowH);
        }
        if (rev != shownRevision || pattern != shownPattern) {
            shownRevision = rev;
            shownPattern = pattern;
            refresh();
            grid.repaint();
        }
        if (! approximatelyEqual(pos, shownPosition)) { shownPosition = pos; grid.repaint(); }
    }

    DrumLanesProcessor& proc;
    StepGrid grid;
    DragMidi drag;
    ComboBox preset, patSwitch, sync, channel, bars;
    TextButton prev { "<" }, next { ">" }, save { "Save" }, undo { "Undo" }, redo { "Redo" }, copy { "Copy" }, paste { "Paste" };
    TextButton patterns[dl::kPatterns], modes[4];
    LaneControls lanes[dl::kLanes];
    Slider knobs[5];
    std::unique_ptr<SliderParameterAttachment> knobAttach[5];
    ToggleButton midiOut { "MIDI out" }, synth { "Preview kit" }, keys { "Pattern keys" };
    std::unique_ptr<ButtonParameterAttachment> midiAttach, synthAttach, keysAttach;
    std::unique_ptr<ComboBoxParameterAttachment> patSwitchAttach, syncAttach, channelAttach, barsAttach;
    std::unique_ptr<AlertWindow> naming;
    Array<File> userFiles;
    dl::Pattern clipboard;
    bool haveClipboard = false;
    String shownName;
    int shownRevision = -1, shownPattern = -1, seen[dl::kLanes] {};
    double shownPosition = -2.0;
    float lamp[dl::kLanes] {};
};

//==============================================================================
DrumLanesEditor::DrumLanesEditor(DrumLanesProcessor& p) : AudioProcessorEditor(p), proc(p) {
    look.setColourScheme({ bg, panel, panel, cellBeat, ink, amber, bg, amber, ink });
    look.setColour(TextButton::buttonColourId, cell);
    look.setColour(ComboBox::backgroundColourId, cell);
    look.setColour(Slider::rotarySliderFillColourId, amber);
    look.setColour(Slider::rotarySliderOutlineColourId, cellBeat);
    look.setColour(Slider::thumbColourId, amber);
    look.setColour(Slider::trackColourId, cellBeat);
    look.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setLookAndFeel(&look);
    content = std::make_unique<Content>(p);
    content->setBounds(0, 0, W, H);
    addAndMakeVisible(*content);
    content->sendLookAndFeelChange();
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(W * 3 / 4, H * 3 / 4, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio((double) W / H);
    setSize(W, H);
}

DrumLanesEditor::~DrumLanesEditor() { setLookAndFeel(nullptr); }

void DrumLanesEditor::paint(Graphics& g) { g.fillAll(bg); }

void DrumLanesEditor::resized() {
    if (content) content->setTransform(AffineTransform::scale((float) getWidth() / W));
}

bool DrumLanesEditor::keyPressed(const KeyPress& k) {
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) {
        if (k.getModifiers().isShiftDown()) proc.redo(); else proc.undo();
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { proc.redo(); return true; }
    return false;
}
