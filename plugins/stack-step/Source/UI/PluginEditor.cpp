// Stack Step editor: a note lattice (one column per step), a drawable lane strip and a step inspector.
#include "PluginEditor.h"
#include "../Presets.h"
#include <cmath>

namespace {
const juce::Colour kBg { 0xff17131f }, kPanel { 0xff221c2e }, kCell { 0xff2a2338 }, kCellDim { 0xff201b2b },
    kLine { 0xff3a3150 }, kText { 0xffece6f5 }, kMuted { 0xff9a8fb0 }, kAccent { 0xffff7a59 }, kMint { 0xff5fe0c0 },
    kGold { 0xffffc857 };

constexpr int kW = 1180, kH = 760;
constexpr int kKeyW = 58, kRows = 24, kRulerH = 22;

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, kBg);
        setColour(juce::ComboBox::backgroundColourId, kCell);
        setColour(juce::ComboBox::outlineColourId, kLine);
        setColour(juce::ComboBox::textColourId, kText);
        setColour(juce::ComboBox::arrowColourId, kMuted);
        setColour(juce::PopupMenu::backgroundColourId, kPanel);
        setColour(juce::PopupMenu::textColourId, kText);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, kAccent);
        setColour(juce::PopupMenu::highlightedTextColourId, kBg);
        setColour(juce::TextButton::buttonColourId, kCell);
        setColour(juce::TextButton::buttonOnColourId, kAccent);
        setColour(juce::TextButton::textColourOffId, kText);
        setColour(juce::TextButton::textColourOnId, kBg);
        setColour(juce::ToggleButton::textColourId, kText);
        setColour(juce::ToggleButton::tickColourId, kMint);
        setColour(juce::Slider::rotarySliderFillColourId, kAccent);
        setColour(juce::Slider::rotarySliderOutlineColourId, kLine);
        setColour(juce::Slider::thumbColourId, kText);
        setColour(juce::Slider::textBoxTextColourId, kText);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, kText);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::Font(juce::FontOptions(13.0f, juce::Font::bold)); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
};

void caption(juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r,
             juce::Justification j = juce::Justification::centredLeft) {
    g.setColour(kMuted);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(t, r, j);
}

// ------------------------------------------------------------------------------------------------
struct Model {
    StackProcessor& p;
    std::unique_ptr<ss::Bank> bank;
    int selected = 0;           // step shown in the inspector
    int low = 45;               // lowest note row

    explicit Model(StackProcessor& proc) : p(proc), bank(proc.snapshot()) {}
    void refresh() { bank = p.snapshot(); }
    const ss::Pattern& pattern() const { return bank->patterns[(size_t) p.selectedPattern()]; }
    const ss::Variation& var() const { return pattern().vars[(size_t) p.selectedVariation()]; }
    const ss::Step& step(int i) const { return var().steps[(size_t) i]; }
    int shownSteps() const { return juce::jmax(16, var().length); }

    // change the selected variation (no new undo step)
    void change(const std::function<void(ss::Variation&, ss::Pattern&)>& fn) {
        const int pi = p.selectedPattern(), vi = p.selectedVariation();
        p.modify([&](ss::Bank& b) { auto& pat = b.patterns[(size_t) pi]; fn(pat.vars[(size_t) vi], pat); });
        refresh();
    }
    void edit(const std::function<void(ss::Variation&, ss::Pattern&)>& fn) { p.checkpoint(); change(fn); }
    bool isPlayingHere() const {
        return p.running.load() && p.playPattern.load() == p.selectedPattern() && p.playVariation.load() == p.selectedVariation();
    }
};

// ------------------------------------------------------------------------------------------------
class Grid : public juce::Component {
public:
    explicit Grid(Model& model) : m(model) {}

    float colW() const { return (float) (getWidth() - kKeyW) / (float) m.shownSteps(); }
    float rowH() const { return (float) (getHeight() - kRulerH) / (float) kRows; }

    void paint(juce::Graphics& g) override {
        const auto& pat = m.pattern();
        const auto& v = m.var();
        const int n = m.shownSteps();
        const float cw = colW(), rh = rowH();
        g.fillAll(kPanel);
        const int play = m.isPlayingHere() ? m.p.playStep.load() : -1;

        for (int r = 0; r < kRows; ++r) {
            const int note = m.low + kRows - 1 - r;
            const float y = kRulerH + r * rh;
            const bool in = ss::inScale(note, pat.root, pat.scale), isRoot = (note - pat.root + 120) % 12 == 0;
            g.setColour(in ? (isRoot ? kCell.brighter(0.16f) : kCell) : kCellDim);
            g.fillRect((float) kKeyW, y, getWidth() - (float) kKeyW, rh - 1.0f);
            g.setColour(isRoot ? kAccent.withAlpha(0.25f) : kBg);
            g.fillRect(0.0f, y, kKeyW - 4.0f, rh - 1.0f);
            g.setColour(isRoot ? kAccent : in ? kText : kMuted.withAlpha(0.6f));
            g.setFont(juce::Font(juce::FontOptions(11.0f)));
            g.drawText(juce::MidiMessage::getMidiNoteName(note, true, true, 3), 4, (int) y, kKeyW - 12, (int) rh,
                       juce::Justification::centredRight);
        }
        for (int i = 0; i < n; ++i) {
            const float x = kKeyW + i * cw;
            const bool used = i < v.length;
            if (i % 4 == 0) { g.setColour(kLine.brighter(0.3f)); g.fillRect(x, 0.0f, 1.0f, (float) getHeight()); }
            else { g.setColour(kBg.withAlpha(0.5f)); g.fillRect(x, (float) kRulerH, 1.0f, (float) getHeight()); }
            if (!used) { g.setColour(kBg.withAlpha(0.65f)); g.fillRect(x, (float) kRulerH, cw, (float) getHeight()); }
            if (i == play) { g.setColour(kMint.withAlpha(0.16f)); g.fillRect(x, 0.0f, cw, (float) getHeight()); }
            if (i == m.selected) { g.setColour(kText.withAlpha(0.35f)); g.drawRect(x, 0.0f, cw, (float) getHeight(), 1.0f); }
            g.setColour(i == play ? kMint : used ? kText : kMuted.withAlpha(0.5f));
            g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
            g.drawText(juce::String(i + 1), (int) x, 2, (int) cw, kRulerH - 4, juce::Justification::centred);
            if (m.p.recordMode() == RecordStep && i == m.p.recordCursor()) {
                g.setColour(kGold);
                g.fillRect(x + 2.0f, kRulerH - 4.0f, cw - 4.0f, 3.0f);
            }
        }
        // notes: length follows the gate and any ties that follow
        for (int i = 0; i < v.length; ++i) {
            const auto& s = v.steps[(size_t) i];
            if (s.tie || s.count == 0) continue;
            int extend = 0;
            while (i + extend + 1 < v.length && v.steps[(size_t) (i + extend + 1)].tie) ++extend;
            const float len = juce::jmin((float) (n - i), extend + s.gate / 100.0f);
            for (int k = 0; k < s.count; ++k) {
                const int note = s.notes[(size_t) k];
                const float x = kKeyW + i * cw + 1.5f;
                const float alpha = s.muted ? 0.25f : 0.45f + 0.55f * s.velocity / 127.0f;
                if (note >= m.low + kRows || note < m.low) {    // off screen: mark the edge
                    g.setColour(kAccent.withAlpha(alpha));
                    g.fillRect(x, note < m.low ? getHeight() - 3.0f : (float) kRulerH, cw - 3.0f, 3.0f);
                    continue;
                }
                const float y = kRulerH + (m.low + kRows - 1 - note) * rh;
                const juce::Rectangle<float> box(x, y + 1.0f, juce::jmax(5.0f, len * cw - 3.0f), rh - 3.0f);
                g.setColour((s.chance > 0 ? kGold : s.arp != ss::ArpOff ? kMint : kAccent).withAlpha(alpha));
                g.fillRoundedRectangle(box, 3.0f);
                if (s.repeats > 1) {
                    g.setColour(kBg.withAlpha(0.7f));
                    for (int r = 1; r < s.repeats; ++r)
                        g.fillRect(box.getX() + box.getWidth() * r / s.repeats, box.getY(), 1.0f, box.getHeight());
                }
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        dragStep = -1;
        const int i = column(e.position.x);
        if (e.position.x < kKeyW || i < 0) return;
        m.selected = i;
        if (e.position.y < kRulerH) { if (m.p.recordMode() == RecordStep) m.p.setRecordCursor(i); changed(); return; }
        if (i >= m.var().length) { changed(); return; }
        const int note = noteAt(e.position.y);
        const auto& s = m.step(i);
        if (s.has(note)) {
            if (e.mods.isRightButtonDown() || e.getNumberOfClicks() > 1) m.edit([i, note](ss::Variation& v, ss::Pattern&) { v.steps[(size_t) i].remove(note); });
            else { dragStep = i; m.p.checkpoint(); }        // drag to set the length, double-click removes
        } else if (!e.mods.isRightButtonDown()) {
            m.edit([i, note](ss::Variation& v, ss::Pattern&) { v.steps[(size_t) i].tie = false; v.steps[(size_t) i].add(note); });
            dragStep = i;
        }
        changed();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragStep < 0 || std::abs(e.getDistanceFromDragStartX()) < 4) return;
        const int i = dragStep;
        const float steps = (e.position.x - (kKeyW + i * colW())) / colW();
        const int gate = juce::jlimit(5, 1600, juce::roundToInt(steps * 4.0f) * 25);
        m.change([i, gate](ss::Variation& v, ss::Pattern&) { v.steps[(size_t) i].gate = (uint16_t) gate; });
        changed();
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        wheel += w.deltaY * 14.0f;
        const int move = (int) wheel;
        wheel -= (float) move;
        m.low = juce::jlimit(0, 128 - kRows, m.low + move);
        repaint();
    }
    std::function<void()> changed;

private:
    int column(float x) const {
        const int i = (int) ((x - kKeyW) / colW());
        return x >= kKeyW && i < juce::jmin(m.shownSteps(), ss::kMaxSteps) ? i : -1;
    }
    int noteAt(float y) const { return juce::jlimit(0, 127, m.low + kRows - 1 - (int) ((y - kRulerH) / rowH())); }
    Model& m;
    int dragStep = -1;
    float wheel = 0.0f;
};

// ------------------------------------------------------------------------------------------------
enum LaneView { LvVelocity, LvGate, LvRepeats, LvChance, LvNudge, LvStrum, LvCtrl1, LvCtrl2, kLaneViews };

class LaneStrip : public juce::Component {
public:
    explicit LaneStrip(Model& model) : m(model) {}
    int view = LvVelocity;
    std::function<void()> changed;

    void paint(juce::Graphics& g) override {
        g.fillAll(kPanel);
        const int n = m.shownSteps();
        const float cw = (float) (getWidth() - kKeyW) / n, h = (float) getHeight() - tieH;
        const int play = m.isPlayingHere() ? m.p.playStep.load() : -1;
        caption(g, "TIE", { 4, (int) h, kKeyW - 10, tieH }, juce::Justification::centredRight);
        for (int i = 0; i < n; ++i) {
            const float x = kKeyW + i * cw;
            const auto& s = m.step(i);
            const bool used = i < m.var().length;
            g.setColour(i == play ? kCell.brighter(0.2f) : used ? kCell : kCellDim);
            g.fillRect(x + 1.0f, 0.0f, cw - 2.0f, h - 2.0f);
            g.setColour(s.tie ? kMint : kCell);
            g.fillRoundedRectangle(x + 3.0f, h + 2.0f, cw - 6.0f, tieH - 5.0f, 3.0f);
            if (!used) continue;
            const float value = norm(s);
            juce::String text;
            switch (view) {
                case LvVelocity: text = juce::String((int) s.velocity); break;
                case LvGate: text = juce::String((int) s.gate) + "%"; break;
                case LvRepeats: text = juce::String((int) s.repeats); break;
                case LvChance: text = ss::chanceName(s.chance); break;
                case LvNudge: text = juce::String((int) s.nudge); break;
                case LvStrum: text = juce::String((int) s.strumAmount); break;
                default: text = s.lane[(size_t) (view - LvCtrl1)] < 0 ? "-" : juce::String(s.lane[(size_t) (view - LvCtrl1)]); break;
            }
            g.setColour((view >= LvCtrl1 ? kMint : view == LvChance ? kGold : kAccent).withAlpha(0.85f));
            if (view == LvNudge) {
                const float mid = (h - 2.0f) * 0.5f, y = mid - (value - 0.5f) * (h - 2.0f);
                g.fillRect(x + 3.0f, juce::jmin(mid, y), cw - 6.0f, juce::jmax(2.0f, std::abs(mid - y)));
            } else if (value >= 0.0f)
                g.fillRect(x + 3.0f, (h - 2.0f) * (1.0f - value), cw - 6.0f, (h - 2.0f) * value);
            g.setColour(kText);
            g.setFont(juce::Font(juce::FontOptions(10.0f)));
            g.drawText(text, (int) x, 2, (int) cw, 14, juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        const int i = column(e.position.x);
        dragging = false;
        if (i < 0 || i >= m.var().length) return;
        m.selected = i;
        if (e.position.y >= getHeight() - tieH) {
            m.edit([i](ss::Variation& v, ss::Pattern&) { auto& s = v.steps[(size_t) i]; s.tie = !s.tie; });
        } else {
            m.p.checkpoint();
            dragging = true;
            draw(e);
        }
        changed();
    }
    void mouseDrag(const juce::MouseEvent& e) override { if (dragging) { draw(e); changed(); } }

private:
    static constexpr int tieH = 20;
    int column(float x) const {
        const float cw = (float) (getWidth() - kKeyW) / m.shownSteps();
        const int i = (int) ((x - kKeyW) / cw);
        return x >= kKeyW && i < m.shownSteps() && i < ss::kMaxSteps ? i : -1;
    }
    float norm(const ss::Step& s) const {
        switch (view) {
            case LvVelocity: return s.velocity / 127.0f;
            case LvGate: return std::sqrt(s.gate / 1600.0f);     // more room for short gates
            case LvRepeats: return s.repeats / 16.0f;
            case LvChance: return 1.0f - (float) s.chance / (ss::kNumChances - 1);
            case LvNudge: return 0.5f + s.nudge / 100.0f;
            case LvStrum: return s.strumAmount / 100.0f;
            default: { const int v = s.lane[(size_t) (view - LvCtrl1)]; return v < 0 ? -1.0f : v / 127.0f; }
        }
    }
    void draw(const juce::MouseEvent& e) {
        const int i = column(e.position.x);
        if (i < 0 || i >= m.var().length) return;
        const float h = (float) getHeight() - tieH - 2.0f;
        const float t = juce::jlimit(0.0f, 1.0f, 1.0f - e.position.y / h);
        const bool erase = e.mods.isRightButtonDown();
        const int lv = view;
        m.selected = i;
        m.change([i, t, erase, lv](ss::Variation& v, ss::Pattern&) {
            auto& s = v.steps[(size_t) i];
            switch (lv) {
                case LvVelocity: s.velocity = (uint8_t) juce::jlimit(1, 127, erase ? 100 : juce::roundToInt(t * 127)); break;
                case LvGate: s.gate = (uint16_t) juce::jlimit(5, 1600, erase ? 80 : juce::roundToInt(t * t * 1600 / 5) * 5); break;
                case LvRepeats: s.repeats = (uint8_t) juce::jlimit(1, 16, erase ? 1 : juce::roundToInt(t * 16)); break;
                case LvChance: s.chance = (uint8_t) (erase ? 0 : juce::roundToInt((1.0f - t) * (ss::kNumChances - 1))); break;
                case LvNudge: s.nudge = (int8_t) (erase ? 0 : juce::roundToInt((t - 0.5f) * 100)); break;
                case LvStrum: s.strumAmount = (uint8_t) (erase ? 40 : juce::roundToInt(t * 100)); break;
                default: s.lane[(size_t) (lv - LvCtrl1)] = (int16_t) (erase ? -1 : juce::roundToInt(t * 127)); break;
            }
        });
    }
    Model& m;
    bool dragging = false;
};

// ------------------------------------------------------------------------------------------------
struct DragMidi : juce::Component {
    explicit DragMidi(StackProcessor& proc) : p(proc) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
    void paint(juce::Graphics& g) override {
        g.setColour(kMint.withAlpha(isMouseOver() ? 1.0f : 0.85f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
        g.setColour(kBg);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("DRAG MIDI", getLocalBounds(), juce::Justification::centred);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (sent || e.getDistanceFromDragStart() < 6) return;
        sent = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ p.createMidiExportFile().getFullPathName() }, false, this);
    }
    void mouseUp(const juce::MouseEvent&) override { sent = false; }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    StackProcessor& p;
    bool sent = false;
};
} // namespace

// ------------------------------------------------------------------------------------------------
class StackView : public juce::Component, private juce::Timer {
public:
    explicit StackView(StackProcessor& proc) : p(proc), m(proc), grid(m), lanes(m), drag(proc) {
        grid.changed = lanes.changed = [this] { sync(); };
        addAndMakeVisible(grid);
        addAndMakeVisible(lanes);
        addAndMakeVisible(drag);

        // header
        for (int i = 0; i < numFactoryPresets(); ++i) {
            const juce::String cat = factoryPreset(i).category;
            if (i == 0 || cat != factoryPreset(i - 1).category) preset.addSectionHeading(cat);
            preset.addItem(factoryPreset(i).name, i + 1);
        }
        preset.setTooltip("Factory riffs load into the selected pattern slot");
        preset.onChange = [this] { const int i = preset.getSelectedId() - 1; if (i >= 0) { p.loadPreset(i); reload(); } };
        addAndMakeVisible(preset);
        button(prev, "<", [this] { p.loadPreset((p.getCurrentProgram() + numFactoryPresets() - 1) % numFactoryPresets()); reload(); });
        button(next, ">", [this] { p.loadPreset((p.getCurrentProgram() + 1) % numFactoryPresets()); reload(); });
        button(save, "Save", [this] { chooseFile(true); });
        button(open, "Open", [this] { chooseFile(false); });
        button(undo, "Undo", [this] { p.undo(); reload(); });
        button(redo, "Redo", [this] { p.redo(); reload(); });

        // pattern row
        for (int i = 0; i < ss::kPatterns; ++i)
            button(slot[i], juce::String(i + 1), [this, i] { p.setChoice("pattern", i); reload(); });
        for (int i = 0; i < ss::kVariations; ++i)
            button(vari[i], juce::String::charToString((juce::juce_wchar) ('A' + i)), [this, i] { p.setChoice("variation", i); reload(); });
        combo(autoBox, "auto");
        combo(rateBox, "rate");
        combo(runBox, "run");
        for (int i = 0; i < 12; ++i) rootBox.addItem(ss::noteName(i), i + 1);
        for (int i = 0; i < ss::kNumScales; ++i) scaleBox.addItem(ss::scaleName(i), i + 1);
        auto setKey = [this] {
            const int r = rootBox.getSelectedId() - 1, s = scaleBox.getSelectedId() - 1;
            if (r >= 0 && s >= 0) { m.edit([r, s](ss::Variation&, ss::Pattern& pat) { pat.root = r; pat.scale = s; }); sync(); }
        };
        rootBox.onChange = setKey;
        scaleBox.onChange = setKey;
        addAndMakeVisible(rootBox);
        addAndMakeVisible(scaleBox);

        // lane tabs and lane routing
        static const char* tabNames[kLaneViews] = { "Velocity", "Gate", "Repeats", "Chance", "Nudge", "Strum", "Ctrl 1", "Ctrl 2" };
        for (int i = 0; i < kLaneViews; ++i) button(tab[i], tabNames[i], [this, i] { lanes.view = i; sync(); });
        targetBox.addItemList({ "Off", "CC", "Pitch bend", "Pressure" }, 1);
        targetBox.onChange = [this] { laneEdit([this](ss::Lane& l) { l.target = targetBox.getSelectedId() - 1; }); };
        addChildComponent(targetBox);
        number(ccSlider, 0, 119, "CC ", [this](ss::Lane& l) { l.cc = (int) ccSlider.getValue(); });
        number(lagSlider, 0, 100, "Lag ", [this](ss::Lane& l) { l.lag = (int) lagSlider.getValue(); });

        // step inspector
        for (int i = 0; i < ss::kNumShapes; ++i) shapeBox.addItem(ss::shapeName(i), i + 1);
        shapeBox.setTextWhenNothingSelected("Build a chord...");
        shapeBox.onChange = [this] {
            const int shape = shapeBox.getSelectedId() - 1, i = m.selected;
            if (shape < 0 || i >= m.var().length) return;
            m.edit([shape, i](ss::Variation& v, ss::Pattern& pat) {
                auto& s = v.steps[(size_t) i];
                int root = 48 + pat.root;
                if (s.count > 0) { root = 127; for (int k = 0; k < s.count; ++k) root = juce::jmin(root, (int) s.notes[(size_t) k]); }
                s.tie = false;
                ss::applyShape(s, shape, root, pat.root, pat.scale);
            });
            shapeBox.setSelectedId(0, juce::dontSendNotification);
            sync();
        };
        addAndMakeVisible(shapeBox);
        for (int i = 0; i < ss::kNumArps; ++i) arpBox.addItem(ss::arpName(i), i + 1);
        for (int i = 0; i < ss::kNumStrums; ++i) strumBox.addItem(ss::strumName(i), i + 1);
        for (int i = 0; i < ss::kNumChances; ++i) chanceBox.addItem(ss::chanceName(i), i + 1);
        arpBox.onChange = [this] { stepEdit([this](ss::Step& s) { s.arp = (uint8_t) (arpBox.getSelectedId() - 1); }); };
        strumBox.onChange = [this] { stepEdit([this](ss::Step& s) { s.strum = (uint8_t) (strumBox.getSelectedId() - 1); }); };
        chanceBox.onChange = [this] { stepEdit([this](ss::Step& s) { s.chance = (uint8_t) (chanceBox.getSelectedId() - 1); }); };
        addAndMakeVisible(arpBox);
        addAndMakeVisible(strumBox);
        addAndMakeVisible(chanceBox);
        button(mute, "Mute step", [this] { stepEdit([](ss::Step& s) { s.muted = !s.muted; }); });
        button(clearStep, "Clear step", [this] { stepEdit([](ss::Step& s) { s = ss::Step(); }); });

        // variation tools
        for (int i = 1; i <= ss::kMaxSteps; ++i) lengthBox.addItem(juce::String(i) + " steps", i);
        lengthBox.onChange = [this] {
            const int n = lengthBox.getSelectedId();
            if (n > 0) { m.edit([n](ss::Variation& v, ss::Pattern&) { v.length = n; }); sync(); }
        };
        for (int i = 0; i < ss::kNumDirections; ++i) dirBox.addItem(ss::directionName(i), i + 1);
        dirBox.onChange = [this] {
            const int d = dirBox.getSelectedId() - 1;
            if (d >= 0) { m.edit([d](ss::Variation& v, ss::Pattern&) { v.direction = d; }); sync(); }
        };
        addAndMakeVisible(lengthBox);
        addAndMakeVisible(dirBox);
        tool(shiftL, "< Shift", [](ss::Variation& v, ss::Pattern&) { ss::rotate(v, -1); });
        tool(shiftR, "Shift >", [](ss::Variation& v, ss::Pattern&) { ss::rotate(v, 1); });
        tool(down, "Note -", [](ss::Variation& v, ss::Pattern& pt) { ss::transposeSteps(v, -1, true, pt.root, pt.scale); });
        tool(up, "Note +", [](ss::Variation& v, ss::Pattern& pt) { ss::transposeSteps(v, 1, true, pt.root, pt.scale); });
        tool(octDown, "Oct -", [](ss::Variation& v, ss::Pattern& pt) { ss::transposeSteps(v, -12, false, pt.root, pt.scale); });
        tool(octUp, "Oct +", [](ss::Variation& v, ss::Pattern& pt) { ss::transposeSteps(v, 12, false, pt.root, pt.scale); });
        tool(random, "Random", [this](ss::Variation& v, ss::Pattern& pt) { ss::randomize(v, pt.root, pt.scale, m.low + 4, seed(), false); });
        tool(randomAll, "Random+", [this](ss::Variation& v, ss::Pattern& pt) { ss::randomize(v, pt.root, pt.scale, m.low + 4, seed(), true); });
        tool(alter, "Alter", [this](ss::Variation& v, ss::Pattern& pt) { ss::alterPitches(v, pt.root, pt.scale, seed()); });
        tool(snap, "Snap to key", [](ss::Variation& v, ss::Pattern& pt) { ss::snapVariation(v, pt.root, pt.scale); });
        button(copy, "Copy", [this] { clipboard = std::make_unique<ss::Variation>(m.var()); sync(); });
        tool(paste, "Paste", [this](ss::Variation& v, ss::Pattern&) { if (clipboard) v = *clipboard; });
        tool(toAll, "Copy to A-D", [](ss::Variation& v, ss::Pattern& pt) { const auto c = v; for (auto& o : pt.vars) o = c; });
        tool(clearVar, "Clear", [](ss::Variation& v, ss::Pattern&) { for (auto& s : v.steps) s = ss::Step(); });

        // recording
        button(recStep, "Step record", [this] { p.setRecordMode(p.recordMode() == RecordStep ? RecordOff : RecordStep); sync(); });
        button(recLive, "Live record", [this] { p.setRecordMode(p.recordMode() == RecordLive ? RecordOff : RecordLive); sync(); });
        button(rest, "Rest", [this] { p.recordRest(); reload(); });
        button(tie, "Tie", [this] { p.recordTie(); reload(); });

        // performance row
        knob(0, "swing", "Swing");
        knob(1, "gate", "Gate");
        knob(2, "velocity", "Velocity");
        knob(3, "density", "Density");
        knob(4, "transpose", "Transpose");
        knob(5, "synthvol", "Volume");
        knob(6, "synthcutoff", "Tone");
        knob(7, "synthspace", "Space");
        combo(keysBox, "keys");
        combo(styleBox, "keystyle");
        combo(channelBox, "channel");
        combo(waveBox, "synthwave");
        toggle(legato, "Legato", "legato");
        toggle(synth, "Preview synth", "synth");
        toggle(midiOut, "MIDI out", "midiout");

        // show the notes of the current pattern
        centreNotes();
        setSize(kW, kH);
        reload();
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(kBg);
        g.setColour(kText);
        g.setFont(juce::Font(juce::FontOptions(24.0f, juce::Font::bold)));
        g.drawText("STACK", 16, 10, 90, 30, juce::Justification::centredLeft);
        g.setColour(kAccent);
        g.drawText("STEP", 100, 10, 80, 30, juce::Justification::centredLeft);
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle(172.0f, 15.0f + i * 7.0f, 18.0f - i * 4.0f, 5.0f, 2.0f);
        caption(g, "PATTERN", { 16, 52, 60, 14 });
        caption(g, "VARIATION", { 348, 52, 80, 14 });
        caption(g, "AT LOOP END", { 526, 52, 90, 14 });
        caption(g, "RATE", { 640, 52, 60, 14 });
        caption(g, "RUNS WITH", { 732, 52, 90, 14 });
        caption(g, "KEY", { 892, 52, 40, 14 });
        caption(g, "SCALE", { 970, 52, 60, 14 });

        g.setColour(kPanel);
        g.fillRoundedRectangle(940.0f, 100.0f, 228.0f, 522.0f, 8.0f);
        caption(g, "STEP " + juce::String(m.selected + 1), { 952, 108, 120, 16 });
        caption(g, "THIS VARIATION", { 952, 306, 160, 16 });
        g.setColour(kPanel);
        g.fillRoundedRectangle(12.0f, 632.0f, 1156.0f, 116.0f, 8.0f);
        caption(g, "RECORD FROM KEYS", { 24, 640, 160, 14 });
        static const char* knobs[8] = { "SWING", "GATE", "VELOCITY", "DENSITY", "TRANSPOSE", "VOLUME", "TONE", "SPACE" };
        for (int i = 0; i < 8; ++i) caption(g, knobs[i], { knobX(i), 640, 68, 14 }, juce::Justification::centred);
        caption(g, "KEYS TRANSPOSE", { 576, 640, 120, 14 });
        caption(g, "MIDI CHANNEL", { 576, 692, 100, 14 });
        caption(g, "SOUND", { 1056, 640, 60, 14 });
    }

    void resized() override {
        preset.setBounds(232, 12, 250, 28);
        prev.setBounds(200, 12, 28, 28);
        next.setBounds(486, 12, 28, 28);
        save.setBounds(524, 12, 60, 28);
        open.setBounds(588, 12, 60, 28);
        undo.setBounds(664, 12, 60, 28);
        redo.setBounds(728, 12, 60, 28);
        drag.setBounds(1040, 12, 126, 28);
        for (int i = 0; i < ss::kPatterns; ++i) slot[i].setBounds(16 + i * 40, 68, 36, 24);
        for (int i = 0; i < ss::kVariations; ++i) vari[i].setBounds(348 + i * 40, 68, 36, 24);
        autoBox.setBounds(526, 68, 106, 24);
        rateBox.setBounds(640, 68, 84, 24);
        runBox.setBounds(732, 68, 148, 24);
        rootBox.setBounds(892, 68, 70, 24);
        scaleBox.setBounds(970, 68, 196, 24);

        grid.setBounds(12, 100, 916, 382);
        for (int i = 0; i < kLaneViews; ++i) tab[i].setBounds(12 + kKeyW + i * 74, 488, 72, 22);
        targetBox.setBounds(668, 488, 96, 22);
        ccSlider.setBounds(768, 488, 80, 22);
        lagSlider.setBounds(850, 488, 78, 22);
        lanes.setBounds(12, 514, 916, 108);

        shapeBox.setBounds(952, 128, 204, 24);
        arpBox.setBounds(952, 158, 204, 24);
        strumBox.setBounds(952, 188, 204, 24);
        chanceBox.setBounds(952, 218, 204, 24);
        mute.setBounds(952, 252, 100, 26);
        clearStep.setBounds(1056, 252, 100, 26);

        lengthBox.setBounds(952, 326, 100, 24);
        dirBox.setBounds(1056, 326, 100, 24);
        juce::TextButton* pairs[] = { &shiftL, &shiftR, &down, &up, &octDown, &octUp, &random, &randomAll,
                                      &alter, &snap, &copy, &paste, &toAll, &clearVar };
        for (int i = 0; i < 14; ++i) pairs[i]->setBounds(952 + (i % 2) * 104, 358 + (i / 2) * 36, 100, 30);

        recStep.setBounds(24, 660, 110, 34);
        recLive.setBounds(140, 660, 110, 34);
        rest.setBounds(24, 702, 110, 30);
        tie.setBounds(140, 702, 110, 30);
        for (int i = 0; i < 8; ++i) knob_[i].setBounds(knobX(i), 658, 68, 76);
        keysBox.setBounds(576, 658, 110, 24);
        styleBox.setBounds(690, 658, 100, 24);
        channelBox.setBounds(576, 710, 76, 24);
        legato.setBounds(690, 690, 100, 24);
        midiOut.setBounds(690, 714, 100, 24);
        waveBox.setBounds(1056, 658, 100, 24);
        synth.setBounds(1052, 690, 114, 24);
    }

    bool keyPressed(const juce::KeyPress& k) override {
        if (k == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) { p.undo(); reload(); return true; }
        if (k == juce::KeyPress('y', juce::ModifierKeys::commandModifier, 0)) { p.redo(); reload(); return true; }
        return false;
    }

private:
    static int knobX(int i) { return i < 5 ? 262 + i * 61 : 842 + (i - 5) * 70; }
    uint32_t seed() const { return (uint32_t) juce::Random::getSystemRandom().nextInt(0x7fffffff); }

    void button(juce::TextButton& b, const juce::String& text, std::function<void()> fn) {
        b.setButtonText(text);
        b.onClick = std::move(fn);
        addAndMakeVisible(b);
    }
    void tool(juce::TextButton& b, const juce::String& text, std::function<void(ss::Variation&, ss::Pattern&)> fn) {
        button(b, text, [this, fn] { m.edit(fn); sync(); });
    }
    void combo(juce::ComboBox& box, const juce::String& id) {
        auto* param = p.apvts.getParameter(id);
        if (id == "channel") for (int i = 1; i <= 16; ++i) box.addItem(juce::String(i), i);
        else box.addItemList(param->getAllValueStrings(), 1);
        addAndMakeVisible(box);
        comboLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, id, box));
    }
    void knob(int i, const char* id, const char* name) {
        auto& s = knob_[i];
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
        s.setName(name);
        addAndMakeVisible(s);
        sliderLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, id, s));
    }
    void toggle(juce::ToggleButton& b, const char* text, const char* id) {
        b.setButtonText(text);
        addAndMakeVisible(b);
        buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, id, b));
    }
    void number(juce::Slider& s, int lo, int hi, const juce::String& prefix, std::function<void(ss::Lane&)> fn) {
        s.setSliderStyle(juce::Slider::LinearBar);
        s.setRange(lo, hi, 1);
        s.textFromValueFunction = [prefix](double v) { return prefix + juce::String((int) v); };
        s.setColour(juce::Slider::trackColourId, kLine);
        s.onDragStart = [this] { p.checkpoint(); };
        s.onValueChange = [this, fn] { laneEdit(fn, false); };
        addChildComponent(s);
    }
    void laneEdit(const std::function<void(ss::Lane&)>& fn, bool undoable = true) {
        if (lanes.view < LvCtrl1) return;
        const int i = lanes.view - LvCtrl1;
        if (undoable) p.checkpoint();
        m.change([&](ss::Variation&, ss::Pattern& pat) { fn(pat.lanes[(size_t) i]); });
        sync();
    }
    void stepEdit(const std::function<void(ss::Step&)>& fn) {
        const int i = m.selected;
        if (i >= m.var().length) return;
        m.edit([i, &fn](ss::Variation& v, ss::Pattern&) { fn(v.steps[(size_t) i]); });
        sync();
    }
    void chooseFile(bool saving) {
        auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("OlAudio/Stack Step");
        dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser>(saving ? "Save patterns" : "Open patterns", dir, "*.stackstep");
        const int flags = juce::FileBrowserComponent::canSelectFiles
                          | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                    : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags, [this, saving](const juce::FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            if (saving) p.saveFile(f.withFileExtension("stackstep"));
            else p.loadFile(f);
            reload();
        });
    }
    void centreNotes() {
        int sum = 0, count = 0;
        for (const auto& s : m.var().steps)
            for (int k = 0; k < s.count; ++k) { sum += s.notes[(size_t) k]; ++count; }
        m.low = juce::jlimit(0, 128 - kRows, (count > 0 ? sum / count : 57) - kRows / 2);
    }
    // bank changed: take a new copy and update everything
    void reload() {
        seenPattern = p.selectedPattern();
        seenVariation = p.selectedVariation();
        seenRevision = p.bankRevision();
        m.refresh();
        sync();
    }
    void sync() {
        const auto quiet = juce::dontSendNotification;
        for (int i = 0; i < ss::kPatterns; ++i) slot[i].setToggleState(i == p.selectedPattern(), quiet);
        for (int i = 0; i < ss::kVariations; ++i) vari[i].setToggleState(i == p.selectedVariation(), quiet);
        rootBox.setSelectedId(m.pattern().root + 1, quiet);
        scaleBox.setSelectedId(m.pattern().scale + 1, quiet);
        lengthBox.setSelectedId(m.var().length, quiet);
        dirBox.setSelectedId(m.var().direction + 1, quiet);
        const auto& s = m.step(juce::jmin(m.selected, ss::kMaxSteps - 1));
        arpBox.setSelectedId(s.arp + 1, quiet);
        strumBox.setSelectedId(s.strum + 1, quiet);
        chanceBox.setSelectedId(s.chance + 1, quiet);
        mute.setToggleState(s.muted, quiet);
        for (int i = 0; i < kLaneViews; ++i) tab[i].setToggleState(i == lanes.view, quiet);
        const bool routing = lanes.view >= LvCtrl1;
        targetBox.setVisible(routing);
        ccSlider.setVisible(routing);
        lagSlider.setVisible(routing);
        if (routing) {
            const auto& l = m.pattern().lanes[(size_t) (lanes.view - LvCtrl1)];
            targetBox.setSelectedId(l.target + 1, quiet);
            ccSlider.setValue(l.cc, quiet);
            ccSlider.setEnabled(l.target == ss::LaneCC);
            lagSlider.setValue(l.lag, quiet);
        }
        const int rec = p.recordMode();
        recStep.setToggleState(rec == RecordStep, quiet);
        recLive.setToggleState(rec == RecordLive, quiet);
        rest.setEnabled(rec == RecordStep);
        tie.setEnabled(rec == RecordStep);
        paste.setEnabled(clipboard != nullptr);
        preset.setText(p.presetName(), quiet);
        seenRevision = p.bankRevision();
        repaint();
    }
    void timerCallback() override {
        if (p.bankRevision() != seenRevision || p.selectedPattern() != seenPattern || p.selectedVariation() != seenVariation) {
            reload();
            return;
        }
        const int step = p.playStep.load(), pat = p.playPattern.load(), var = p.playVariation.load();
        const bool run = p.running.load();
        if (step != lastStep || run != lastRun || pat != lastPat || var != lastVar) {
            lastStep = step; lastRun = run; lastPat = pat; lastVar = var;
            // show which slot is sounding while it differs from the one being edited
            for (int i = 0; i < ss::kPatterns; ++i)
                slot[i].setColour(juce::TextButton::buttonColourId, run && i == pat ? kMint.darker(0.6f) : kCell);
            for (int i = 0; i < ss::kVariations; ++i)
                vari[i].setColour(juce::TextButton::buttonColourId, run && i == var ? kMint.darker(0.6f) : kCell);
            grid.repaint();
            lanes.repaint();
        }
    }

    StackProcessor& p;
    Model m;
    Grid grid;
    LaneStrip lanes;
    DragMidi drag;
    juce::ComboBox preset, autoBox, rateBox, runBox, rootBox, scaleBox, targetBox, shapeBox, arpBox, strumBox, chanceBox,
        lengthBox, dirBox, keysBox, styleBox, channelBox, waveBox;
    juce::TextButton prev, next, save, open, undo, redo, slot[ss::kPatterns], vari[ss::kVariations], tab[kLaneViews],
        mute, clearStep, shiftL, shiftR, down, up, octDown, octUp, random, randomAll, alter, snap, copy, paste, toAll, clearVar,
        recStep, recLive, rest, tie;
    juce::Slider ccSlider, lagSlider, knob_[8];
    juce::ToggleButton legato, synth, midiOut;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
    std::unique_ptr<ss::Variation> clipboard;
    std::unique_ptr<juce::FileChooser> chooser;
    uint32_t seenRevision = 0;
    int seenPattern = 0, seenVariation = 0, lastStep = -2, lastPat = -1, lastVar = -1;
    bool lastRun = false;
};

StackEditor::StackEditor(StackProcessor& proc) : AudioProcessorEditor(proc), look(std::make_unique<Look>()) {
    setLookAndFeel(look.get());
    view = std::make_unique<StackView>(proc);
    addAndMakeVisible(*view);
    view->sendLookAndFeelChange();
    view->setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio((double) kW / kH);
    setSize(kW, kH);
}
StackEditor::~StackEditor() {
    view.reset();
    setLookAndFeel(nullptr);
}
void StackEditor::resized() {
    if (view != nullptr) view->setTransform(juce::AffineTransform::scale((float) getWidth() / kW));
}
