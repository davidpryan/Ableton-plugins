// Riff Mutator editor: a piano roll showing the original riff (outlines) and what you hear (solid),
// a row of mutation dials and a row of kept pattern slots.
#include "PluginEditor.h"
#include "../Presets.h"
#include <cmath>

namespace {
const juce::Colour kBg { 0xff101a18 }, kPanel { 0xff172522 }, kRow { 0xff1e302c }, kRowOut { 0xff182724 },
    kLine { 0xff2f4a43 }, kText { 0xffe8f3ee }, kMuted { 0xff85a398 }, kLime { 0xffc4f24e }, kPink { 0xffff6fa5 },
    kSky { 0xff6fd3ff };

constexpr int kW = 1120, kH = 736;
constexpr int kKeyW = 52, kRulerH = 20, kVelH = 66;

struct Look : juce::LookAndFeel_V4 {
    Look() {
        setColour(juce::ResizableWindow::backgroundColourId, kBg);
        setColour(juce::ComboBox::backgroundColourId, kRow);
        setColour(juce::ComboBox::outlineColourId, kLine);
        setColour(juce::ComboBox::textColourId, kText);
        setColour(juce::ComboBox::arrowColourId, kMuted);
        setColour(juce::PopupMenu::backgroundColourId, kPanel);
        setColour(juce::PopupMenu::textColourId, kText);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, kLime);
        setColour(juce::PopupMenu::highlightedTextColourId, kBg);
        setColour(juce::TextButton::buttonColourId, kRow);
        setColour(juce::TextButton::buttonOnColourId, kLime);
        setColour(juce::TextButton::textColourOffId, kText);
        setColour(juce::TextButton::textColourOnId, kBg);
        setColour(juce::ToggleButton::textColourId, kText);
        setColour(juce::ToggleButton::tickColourId, kLime);
        setColour(juce::Slider::rotarySliderFillColourId, kLime);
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
class Roll : public juce::Component {
public:
    explicit Roll(MutatorProcessor& proc) : p(proc), bank(proc.snapshot()), heard(std::make_unique<rm::NoteList>()) {}
    std::function<void()> changed;

    const rm::Pattern& pattern() const { return bank->slot[(size_t) p.selectedSlot()]; }
    void refresh() {
        bank = p.snapshot();
        rm::mutate(pattern(), p.amounts(), p.shownSeed(), *heard);
        repaint();
    }
    // fit the note range to the riff and what it can turn into
    void centre() {
        const auto& n = pattern().notes;
        if (n.n == 0) { low = 42; rows = 30; return; }
        int lo = 127, hi = 0;
        for (int i = 0; i < n.n; ++i) { lo = juce::jmin(lo, n.note[(size_t) i].pitch); hi = juce::jmax(hi, n.note[(size_t) i].pitch); }
        rows = juce::jlimit(26, 48, hi - lo + 16);
        low = juce::jlimit(0, 128 - rows, (lo + hi) / 2 - rows / 2);
    }

    float colW() const { return (float) (getWidth() - kKeyW) / (float) pattern().steps; }
    float rowH() const { return (float) (getHeight() - kRulerH - kVelH) / (float) rows; }
    float xOf(int tick) const { return kKeyW + (float) tick / rm::stepTicks(pattern()) * colW(); }
    float yOf(int pitch) const { return kRulerH + (low + rows - 1 - pitch) * rowH(); }

    void paint(juce::Graphics& g) override {
        const auto& pat = pattern();
        const auto a = p.amounts();
        const float cw = colW(), rh = rowH(), bottom = (float) getHeight() - kVelH;
        g.fillAll(kPanel);
        for (int r = 0; r < rows; ++r) {
            const int note = low + r;
            const float y = yOf(note);
            const bool in = a.scale == 0 ? !juce::MidiMessage::isMidiNoteBlack(note) : rm::inScale(note, a.root, a.scale);
            g.setColour(in ? kRow : kRowOut);
            g.fillRect((float) kKeyW, y, (float) getWidth() - kKeyW, rh - 1.0f);
            if (note % 12 == 0 || (a.scale > 0 && (note - a.root + 120) % 12 == 0)) {
                g.setColour(note % 12 == 0 ? kMuted : kLime);
                g.setFont(juce::Font(juce::FontOptions(10.0f)));
                g.drawText(juce::MidiMessage::getMidiNoteName(note, true, true, 3), 4, (int) (y - 3), kKeyW - 10, (int) rh + 6,
                           juce::Justification::centredRight);
            }
        }
        const int perBeat = juce::jmax(1, rm::kTicks / rm::stepTicks(pat));
        const int play = p.running.load() && p.playSlot.load() == p.selectedSlot() ? p.playStep.load() : -1;
        for (int i = 0; i < pat.steps; ++i) {
            const float x = kKeyW + i * cw;
            g.setColour(i % perBeat == 0 ? kLine.brighter(0.35f) : kBg.withAlpha(0.6f));
            g.fillRect(x, (float) kRulerH, 1.0f, (float) getHeight() - kRulerH);
            if (i == play) { g.setColour(kSky.withAlpha(0.14f)); g.fillRect(x, 0.0f, cw, (float) getHeight()); }
            if (pat.steps <= 48 || i % perBeat == 0) {
                g.setColour(i == play ? kSky : kMuted);
                g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
                g.drawText(juce::String(i + 1), (int) x, 3, juce::jmax(20, (int) cw), kRulerH - 6,
                           pat.steps <= 48 ? juce::Justification::centred : juce::Justification::centredLeft);
            }
            if (p.recordMode() == RecordStep && i == p.recordCursor()) {
                g.setColour(kPink);
                g.fillRect(x + 1.0f, kRulerH - 4.0f, cw - 2.0f, 4.0f);
            }
        }
        g.setColour(kBg);
        g.fillRect(0.0f, bottom, (float) getWidth(), 2.0f);
        caption(g, "VEL", { 0, (int) bottom + 6, kKeyW - 4, 14 }, juce::Justification::centred);

        // what you hear
        for (int i = 0; i < heard->n; ++i) {
            const auto& n = heard->note[(size_t) i];
            const auto colour = n.accent ? kPink : kLime;
            const float x = xOf(n.start) + 1.0f, w = juce::jmax(3.0f, xOf(n.start + n.length) - x - 1.0f);
            if (n.pitch >= low && n.pitch < low + rows) {
                g.setColour(colour.withAlpha(0.35f + 0.65f * n.velocity / 127.0f));
                g.fillRoundedRectangle(x, yOf(n.pitch) + 1.0f, juce::jmin(w, (float) getWidth() - x), juce::jmax(2.0f, rh - 2.0f), 2.5f);
            } else {
                g.setColour(colour);
                g.fillRect(x, n.pitch < low ? bottom - 3.0f : (float) kRulerH, juce::jmin(w, cw), 3.0f);
            }
            const float vh = (kVelH - 8.0f) * n.velocity / 127.0f;
            g.setColour(colour.withAlpha(0.85f));
            g.fillRect(x + 1.0f, getHeight() - vh, juce::jlimit(3.0f, 10.0f, cw * 0.4f), vh);
        }
        // the original, as outlines
        g.setColour(kText.withAlpha(pat.mutate ? 0.55f : 0.9f));
        for (int i = 0; i < pat.notes.n; ++i) {
            const auto& n = pat.notes.note[(size_t) i];
            if (n.pitch < low || n.pitch >= low + rows) continue;
            const float x = xOf(n.start) + 1.0f, w = juce::jmax(3.0f, xOf(n.start + n.length) - x - 1.0f);
            g.drawRoundedRectangle(x, yOf(n.pitch) + 1.0f, juce::jmin(w, (float) getWidth() - x), juce::jmax(2.0f, rh - 2.0f), 2.5f, 1.3f);
        }
        if (pat.notes.n == 0) {
            g.setColour(kMuted);
            g.setFont(juce::Font(juce::FontOptions(16.0f)));
            g.drawText("Empty slot: click to draw notes, record from your keyboard, or drop a MIDI clip here",
                       getLocalBounds(), juce::Justification::centred);
        }
    }

    // edits always go to the original
    void mouseDown(const juce::MouseEvent& e) override {
        dragNote = -1;
        const auto& pat = pattern();
        if (e.position.x < kKeyW || e.position.y < kRulerH) return;
        const int tick = (int) ((e.position.x - kKeyW) / colW() * rm::stepTicks(pat));
        if (e.position.y > getHeight() - kVelH) { p.checkpoint(); velocityDrag = true; drawVelocity(e); return; }
        velocityDrag = false;
        const int pitch = juce::jlimit(0, 127, low + rows - 1 - (int) ((e.position.y - kRulerH) / rowH()));
        int hit = -1;
        for (int i = 0; i < pat.notes.n; ++i) {
            const auto& n = pat.notes.note[(size_t) i];
            if (n.pitch == pitch && tick >= n.start && tick < n.start + juce::jmax(n.length, rm::stepTicks(pat) / 2)) hit = i;
        }
        const int slot = p.selectedSlot();
        if (hit >= 0) {
            if (e.mods.isRightButtonDown() || e.getNumberOfClicks() > 1) {
                p.edit([slot, hit](rm::Bank& b) { b.slot[(size_t) slot].notes.removeAt(hit); });
            } else { p.checkpoint(); dragNote = hit; dragStart = pat.notes.note[(size_t) hit].start; }
        } else if (!e.mods.isRightButtonDown()) {
            rm::Note n;
            n.start = tick / rm::stepTicks(pat) * rm::stepTicks(pat);
            n.length = rm::stepTicks(pat) * 4 / 5;
            n.pitch = pitch;
            if (n.start < rm::loopTicks(pat))
                p.edit([slot, n](rm::Bank& b) { b.slot[(size_t) slot].notes.add(n); rm::tidy(b.slot[(size_t) slot].notes, rm::loopTicks(b.slot[(size_t) slot])); });
        }
        refresh();
        if (changed) changed();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (velocityDrag) { drawVelocity(e); return; }
        if (dragNote < 0 || std::abs(e.getDistanceFromDragStartX()) < 4) return;
        const int step = rm::stepTicks(pattern()), slot = p.selectedSlot(), index = dragNote;
        const float steps = (e.position.x - xOf(dragStart)) / colW();
        const int length = juce::jmax(step / 4, juce::roundToInt(steps * 4.0f) * step / 4);
        p.modify([slot, index, length](rm::Bank& b) {
            auto& n = b.slot[(size_t) slot].notes;
            if (index < n.n) n.note[(size_t) index].length = length;
        });
        refresh();
    }
    void mouseUp(const juce::MouseEvent&) override {
        velocityDrag = false;
        if (dragNote >= 0) {
            const int slot = p.selectedSlot();
            p.modify([slot](rm::Bank& b) { rm::tidy(b.slot[(size_t) slot].notes, rm::loopTicks(b.slot[(size_t) slot])); });
            dragNote = -1;
            refresh();
        }
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        wheel += w.deltaY * 14.0f;
        const int move = (int) wheel;
        wheel -= (float) move;
        low = juce::jlimit(0, 128 - rows, low + move);
        repaint();
    }

private:
    void drawVelocity(const juce::MouseEvent& e) {
        const auto& pat = pattern();
        const int tick = (int) ((e.position.x - kKeyW) / colW() * rm::stepTicks(pat));
        const int step = rm::stepTicks(pat), slot = p.selectedSlot();
        const int velocity = juce::jlimit(1, 127, juce::roundToInt((getHeight() - e.position.y) / (kVelH - 8.0f) * 127.0f));
        p.modify([=](rm::Bank& b) {
            auto& notes = b.slot[(size_t) slot].notes;
            for (int i = 0; i < notes.n; ++i)
                if (notes.note[(size_t) i].start / step == tick / step) notes.note[(size_t) i].velocity = velocity;
        });
        refresh();
    }

    MutatorProcessor& p;
    std::unique_ptr<rm::Bank> bank;
    std::unique_ptr<rm::NoteList> heard;
    int low = 42, rows = 30, dragNote = -1, dragStart = 0;
    bool velocityDrag = false;
    float wheel = 0.0f;
};

// ------------------------------------------------------------------------------------------------
struct DragMidi : juce::Component {
    explicit DragMidi(MutatorProcessor& proc) : p(proc) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
    void paint(juce::Graphics& g) override {
        g.setColour(kSky.withAlpha(isMouseOver() ? 1.0f : 0.85f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
        g.setColour(kBg);
        g.setFont(juce::Font(juce::FontOptions(13.0f, juce::Font::bold)));
        g.drawText("DRAG MIDI OUT", getLocalBounds(), juce::Justification::centred);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (sent || e.getDistanceFromDragStart() < 6) return;
        sent = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ p.createMidiExportFile().getFullPathName() }, false, this);
    }
    void mouseUp(const juce::MouseEvent&) override { sent = false; }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    MutatorProcessor& p;
    bool sent = false;
};

struct SlotButton : juce::TextButton {
    std::function<void()> keepHere;
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) { if (keepHere) keepHere(); }
        else juce::TextButton::mouseDown(e);
    }
};

struct Dial { juce::Slider slider; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> link; juce::String name; };
} // namespace

// ------------------------------------------------------------------------------------------------
class MutatorView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit MutatorView(MutatorProcessor& proc) : p(proc), roll(proc), drag(proc) {
        roll.changed = [this] { sync(); };
        addAndMakeVisible(roll);
        addAndMakeVisible(drag);

        for (int i = 0; i < numFactoryPresets(); ++i) {
            const juce::String cat = factoryPreset(i).category;
            if (i == 0 || cat != factoryPreset(i - 1).category) preset.addSectionHeading(cat);
            preset.addItem(factoryPreset(i).name, i + 1);
        }
        preset.setTooltip("Factory riffs load into the selected slot");
        preset.onChange = [this] { const int i = preset.getSelectedId() - 1; if (i >= 0) { p.loadPreset(i); reload(); } };
        addAndMakeVisible(preset);
        button(prev, "<", [this] { p.loadPreset((p.getCurrentProgram() + numFactoryPresets() - 1) % numFactoryPresets()); reload(); });
        button(next, ">", [this] { p.loadPreset((p.getCurrentProgram() + 1) % numFactoryPresets()); reload(); });
        button(save, "Save", [this] { chooseFile(0); });
        button(open, "Open", [this] { chooseFile(1); });
        button(import, "Import MIDI", [this] { chooseFile(2); });
        button(undo, "Undo", [this] { p.undo(); reload(); });
        button(redo, "Redo", [this] { p.redo(); reload(); });

        for (int i = 0; i < rm::kSlots; ++i) {
            button(slot[i], juce::String(i + 1), [this, i] { p.setValue("slot", (float) i); p.setRecordMode(RecordOff); reload(); });
            slot[i].keepHere = [this, i] { p.keepInSlot(i); reload(); };
            slot[i].setTooltip("Click to play this slot. Right-click to keep what you hear in it.");
        }
        button(keep, "Keep this variation", [this] {
            const int free = p.nextFreeSlot();
            if (free >= 0) { p.keepInSlot(free); note = "Kept in slot " + juce::String(free + 1); }
            else note = "All slots are full: right-click a slot to replace it";
            noteTicks = 90;
            sync();
        });
        button(original, "Original", [this] { p.setMutating(false); sync(); });
        button(mutated, "Mutation", [this] { p.setMutating(true); sync(); });
        button(mutate, "MUTATE", [this] { p.mutateAgain(); sync(); });
        button(seedBack, "<", [this] { p.setMutating(true); p.stepSeed(-1); sync(); });
        button(seedNext, ">", [this] { p.setMutating(true); p.stepSeed(1); sync(); });
        mutate.setColour(juce::TextButton::buttonColourId, kPink);
        mutate.setColour(juce::TextButton::textColourOffId, kBg);

        static const char* const ids[8] = { "rhythm", "pitch", "octave", "order", "density", "length", "accent", "stray" };
        static const char* const names[8] = { "RHYTHM", "PITCH", "OCTAVE", "ORDER", "DENSITY", "LENGTH", "ACCENT", "STRAY" };
        for (int i = 0; i < 8; ++i) {
            dial(dials[i], ids[i], names[i]);
            dials[i].slider.onDragStart = [this] { p.setMutating(true); };   // turning a dial means you want to hear it
        }
        dials[7].slider.setColour(juce::Slider::rotarySliderFillColourId, kPink);
        combo(anchorBox, "anchor");
        combo(rootBox, "root");
        combo(scaleBox, "scale");
        combo(evolveBox, "evolve");
        button(detect, "Detect key", [this] {
            int root = 0, scale = 1;
            rm::detectKey(roll.pattern().notes, root, scale);
            p.setValue("root", (float) root);
            p.setValue("scale", (float) scale);
            sync();
        });

        // pattern settings (stored per slot)
        for (int i = 0; i < rm::kNumRates; ++i) rateBox.addItem(rm::rateName(i), i + 1);
        rateBox.onChange = [this] { const int r = rateBox.getSelectedId() - 1; if (r >= 0 && r != roll.pattern().rate) { p.editSlot([r](rm::Pattern& pt) { rm::setRate(pt, r); }); reload(); } };
        for (int i = 1; i <= rm::kMaxSteps; ++i) stepsBox.addItem(juce::String(i) + (i == 1 ? " step" : " steps"), i);
        stepsBox.onChange = [this] { const int n = stepsBox.getSelectedId(); if (n > 0 && n != roll.pattern().steps) { p.editSlot([n](rm::Pattern& pt) { pt.steps = n; rm::tidy(pt.notes, rm::loopTicks(pt)); }); reload(); } };
        shuffleBox.addItem("Straight", 50);
        for (int i = 51; i <= 75; ++i) shuffleBox.addItem("Shuffle " + juce::String(i) + "%", i);
        shuffleBox.onChange = [this] { const int n = shuffleBox.getSelectedId(); if (n > 0 && n != roll.pattern().shuffle) { p.editSlot([n](rm::Pattern& pt) { pt.shuffle = n; }); sync(); } };
        addAndMakeVisible(rateBox);
        addAndMakeVisible(stepsBox);
        addAndMakeVisible(shuffleBox);
        button(rotateL, "< Shift", [this] { p.editSlot([](rm::Pattern& pt) { rm::rotate(pt, -1); }); sync(); });
        button(rotateR, "Shift >", [this] { p.editSlot([](rm::Pattern& pt) { rm::rotate(pt, 1); }); sync(); });
        button(clear, "Clear", [this] { p.clearSlot(); reload(); });

        button(recLive, "Record", [this] { p.setRecordMode(p.recordMode() == RecordLive ? RecordOff : RecordLive); reload(); });
        button(recStep, "Step record", [this] { p.setRecordMode(p.recordMode() == RecordStep ? RecordOff : RecordStep); reload(); });
        recLive.setColour(juce::TextButton::buttonOnColourId, kPink);
        recStep.setColour(juce::TextButton::buttonOnColourId, kPink);
        button(rest, "Rest", [this] { p.recordRest(); sync(); });
        button(tie, "Tie", [this] { p.recordTie(); sync(); });
        button(del, "Del", [this] { p.recordDelete(); sync(); });
        toggle(quantise, "Quantise", "quantise");

        combo(runBox, "run");
        toggle(keytrans, "Keys transpose", "keytrans");
        toggle(keyvel, "Keys set velocity", "keyvel");
        static const char* const pids[6] = { "gate", "velocity", "transpose", "synthvol", "synthcutoff", "synthspace" };
        static const char* const pnames[6] = { "GATE", "VELOCITY", "TRANSPOSE", "VOLUME", "TONE", "SPACE" };
        for (int i = 0; i < 6; ++i) dial(perf[i], pids[i], pnames[i]);
        combo(waveBox, "synthwave");
        toggle(synth, "Preview synth", "synth");
        toggle(midiOut, "MIDI out", "midiout");
        combo(channelBox, "channel");
        combo(accentBox, "accentch");
        cc(cc1, "cc1", "CC A ");
        cc(cc2, "cc2", "CC B ");
        toggle(bipolar, "Centred", "bipolar");

        setSize(kW, kH);
        roll.refresh();
        roll.centre();
        reload();
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(kBg);
        g.setFont(juce::Font(juce::FontOptions(23.0f, juce::Font::bold)));
        g.setColour(kText);
        g.drawText("RIFF", 14, 10, 56, 30, juce::Justification::centredLeft);
        g.setColour(kLime);
        g.drawText("MUTATOR", 66, 10, 126, 30, juce::Justification::centredLeft);

        g.setColour(kPanel);
        g.fillRoundedRectangle(12.0f, 472.0f, 1096.0f, 122.0f, 8.0f);
        g.fillRoundedRectangle(12.0f, 602.0f, 1096.0f, 122.0f, 8.0f);
        caption(g, "PATTERNS", { 14, 52, 70, 24 });
        for (int i = 0; i < 8; ++i) caption(g, dials[i].name, { dialX(i), 480, 64, 14 }, juce::Justification::centred);
        caption(g, "PROTECT", { 940, 480, 80, 14 });
        caption(g, "KEY AND SCALE LOCK", { 254, 568, 130, 20 });
        caption(g, "AUTO MUTATE", { 748, 568, 90, 20 });
        caption(g, "RECORD", { 24, 610, 80, 14 });
        caption(g, "PLAYS WITH", { 270, 610, 90, 14 });
        for (int i = 0; i < 6; ++i) caption(g, perf[i].name, { perfX(i), 610, 62, 14 }, juce::Justification::centred);
        caption(g, "MIDI CHANNEL", { 862, 610, 90, 14 });
        caption(g, "ACCENTS TO", { 966, 610, 90, 14 });
        caption(g, "RANDOM CC PER NOTE", { 862, 662, 140, 14 });
    }

    void resized() override {
        prev.setBounds(200, 12, 28, 28);
        preset.setBounds(232, 12, 230, 28);
        next.setBounds(466, 12, 28, 28);
        save.setBounds(504, 12, 56, 28);
        open.setBounds(564, 12, 56, 28);
        import.setBounds(624, 12, 100, 28);
        undo.setBounds(736, 12, 56, 28);
        redo.setBounds(796, 12, 56, 28);
        drag.setBounds(962, 12, 146, 28);

        for (int i = 0; i < rm::kSlots; ++i) slot[i].setBounds(84 + i * 38, 52, 34, 24);
        keep.setBounds(392, 52, 150, 24);
        rateBox.setBounds(562, 52, 76, 24);
        stepsBox.setBounds(642, 52, 100, 24);
        shuffleBox.setBounds(746, 52, 122, 24);
        rotateL.setBounds(880, 52, 74, 24);
        rotateR.setBounds(958, 52, 74, 24);
        clear.setBounds(1036, 52, 72, 24);

        roll.setBounds(12, 84, 1096, 380);

        mutate.setBounds(24, 482, 216, 50);
        seedBack.setBounds(24, 538, 36, 24);
        seedNext.setBounds(204, 538, 36, 24);
        original.setBounds(62, 538, 70, 24);
        mutated.setBounds(132, 538, 70, 24);
        original.setConnectedEdges(juce::Button::ConnectedOnRight);
        mutated.setConnectedEdges(juce::Button::ConnectedOnLeft);
        for (int i = 0; i < 8; ++i) dials[i].slider.setBounds(dialX(i), 494, 64, 70);
        anchorBox.setBounds(940, 498, 156, 24);
        rootBox.setBounds(388, 566, 62, 22);
        scaleBox.setBounds(454, 566, 160, 22);
        detect.setBounds(618, 566, 90, 22);
        evolveBox.setBounds(840, 566, 130, 22);

        recLive.setBounds(24, 628, 110, 30);
        recStep.setBounds(138, 628, 110, 30);
        rest.setBounds(24, 664, 72, 26);
        tie.setBounds(100, 664, 72, 26);
        del.setBounds(176, 664, 72, 26);
        quantise.setBounds(24, 694, 120, 22);
        runBox.setBounds(270, 628, 160, 24);
        keytrans.setBounds(270, 660, 160, 22);
        keyvel.setBounds(270, 686, 160, 22);
        for (int i = 0; i < 6; ++i) perf[i].slider.setBounds(perfX(i), 624, 62, 68);
        synth.setBounds(652, 696, 116, 22);
        waveBox.setBounds(770, 696, 80, 22);
        midiOut.setBounds(446, 696, 100, 22);
        channelBox.setBounds(862, 628, 92, 24);
        accentBox.setBounds(966, 628, 92, 24);
        cc1.setBounds(862, 680, 84, 24);
        cc2.setBounds(950, 680, 84, 24);
        bipolar.setBounds(1038, 680, 68, 24);
    }

    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        return files.size() == 1 && (files[0].endsWithIgnoreCase(".mid") || files[0].endsWithIgnoreCase(".midi"));
    }
    void filesDropped(const juce::StringArray& files, int, int) override {
        if (files.size() > 0) load(juce::File(files[0]));
    }

private:
    static int dialX(int i) { return 252 + i * 68 + (i == 7 ? 60 : 0); }
    static int perfX(int i) { return 446 + i * 68; }

    void button(juce::TextButton& b, const juce::String& text, std::function<void()> fn) {
        b.setButtonText(text);
        b.onClick = std::move(fn);
        addAndMakeVisible(b);
    }
    void toggle(juce::ToggleButton& b, const juce::String& text, const char* id) {
        b.setButtonText(text);
        addAndMakeVisible(b);
        buttonLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, id, b));
    }
    void combo(juce::ComboBox& c, const char* id) {
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(p.apvts.getParameter(id))) c.addItemList(choice->choices, 1);
        else if (auto* range = dynamic_cast<juce::AudioParameterInt*>(p.apvts.getParameter(id)))
            for (int i = range->getRange().getStart(); i <= range->getRange().getEnd(); ++i) c.addItem("Channel " + juce::String(i), i);
        addAndMakeVisible(c);
        comboLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, id, c));
    }
    void dial(Dial& d, const char* id, const char* name) {
        d.name = name;
        d.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        d.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 14);
        d.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible(d.slider);
        d.link = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, id, d.slider);
    }
    void cc(juce::Slider& s, const char* id, const juce::String& prefix) {
        s.setSliderStyle(juce::Slider::IncDecButtons);
        s.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 52, 24);
        addAndMakeVisible(s);
        ccLinks.push_back(std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, id, s));
        s.textFromValueFunction = [prefix](double v) { return v < 0.5 ? prefix + "off" : prefix + juce::String((int) v); };
        s.updateText();
    }

    void load(const juce::File& f) {
        const bool midi = f.hasFileExtension("mid;midi");
        if (midi ? !p.importMidi(f) : !p.loadFile(f)) { note = "Could not read " + f.getFileName(); noteTicks = 120; }
        reload();
    }
    void chooseFile(int kind) {   // 0 save, 1 open, 2 import MIDI
        const auto pattern = kind == 2 ? "*.mid;*.midi" : "*.riffmutator";
        chooser = std::make_unique<juce::FileChooser>(kind == 0 ? "Save all slots" : kind == 1 ? "Open" : "Import a MIDI clip",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), pattern);
        const int mode = juce::FileBrowserComponent::canSelectFiles
            | (kind == 0 ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                         : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(mode, [safe = juce::Component::SafePointer<MutatorView>(this), kind](const juce::FileChooser& fc) {
            const auto f = fc.getResult();
            if (safe == nullptr || f == juce::File()) return;
            if (kind == 0) safe->p.saveFile(f.withFileExtension("riffmutator"));
            else safe->load(f);
        });
    }

    // after the slot or its contents changed wholesale
    void reload() {
        sync();
        roll.centre();
        roll.repaint();
    }
    void sync() {
        seenRevision = p.bankRevision();
        roll.refresh();
        const auto& pat = roll.pattern();
        const auto bank = p.snapshot();
        for (int i = 0; i < rm::kSlots; ++i) {
            slot[i].setToggleState(i == p.selectedSlot(), juce::dontSendNotification);
            slot[i].setColour(juce::TextButton::buttonColourId, bank->slot[(size_t) i].notes.n > 0 ? kLine.brighter(0.25f) : kRow);
        }
        original.setToggleState(!pat.mutate, juce::dontSendNotification);
        mutated.setToggleState(pat.mutate, juce::dontSendNotification);
        rateBox.setSelectedId(pat.rate + 1, juce::dontSendNotification);
        stepsBox.setSelectedId(pat.steps, juce::dontSendNotification);
        shuffleBox.setSelectedId(pat.shuffle, juce::dontSendNotification);
        recLive.setToggleState(p.recordMode() == RecordLive, juce::dontSendNotification);
        recStep.setToggleState(p.recordMode() == RecordStep, juce::dontSendNotification);
        for (auto* b : { &rest, &tie, &del }) b->setEnabled(p.recordMode() == RecordStep);
        keep.setButtonText(noteTicks > 0 && note.isNotEmpty() ? note : "Keep this variation");
        mutate.setButtonText(pat.mutate ? "MUTATE  (now " + juce::String((int) p.shownSeed()) + ")" : "MUTATE");
        preset.setText(p.presetName(), juce::dontSendNotification);
        repaint();
    }
    juce::String stateKey() const {
        const auto a = p.amounts();
        juce::String k;
        k << (int) p.shownSeed() << ' ' << p.selectedSlot() << ' ' << a.rhythm << ' ' << a.pitch << ' ' << a.octave << ' '
          << a.order << ' ' << a.density << ' ' << a.length << ' ' << a.accent << ' ' << a.stray << ' ' << a.anchor << ' '
          << a.root << ' ' << a.scale;
        return k;
    }
    void timerCallback() override {
        const auto key = stateKey();
        const bool noteDone = noteTicks > 0 && --noteTicks == 0;
        if (seenRevision != p.bankRevision() || key != seenKey || noteDone) { seenKey = key; sync(); }
        const int step = p.playStep.load();
        if (step != seenStep) { seenStep = step; roll.repaint(); }
    }

    MutatorProcessor& p;
    Roll roll;
    DragMidi drag;
    juce::ComboBox preset, anchorBox, rootBox, scaleBox, evolveBox, rateBox, stepsBox, shuffleBox, runBox, waveBox, channelBox, accentBox;
    juce::TextButton prev, next, save, open, import, undo, redo, keep, original, mutated, mutate, seedBack, seedNext, detect,
        rotateL, rotateR, clear, recLive, recStep, rest, tie, del;
    SlotButton slot[rm::kSlots];
    Dial dials[8], perf[6];
    juce::Slider cc1, cc2;
    juce::ToggleButton quantise, keytrans, keyvel, synth, midiOut, bipolar;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboLinks;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> ccLinks;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String note, seenKey;
    int noteTicks = 0, seenStep = -2;
    uint32_t seenRevision = 0;
};

MutatorEditor::MutatorEditor(MutatorProcessor& p)
    : juce::AudioProcessorEditor(p), look(std::make_unique<Look>()) {
    setLookAndFeel(look.get());
    view = std::make_unique<MutatorView>(p);
    addAndMakeVisible(*view);
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double) kW / kH);
    setResizeLimits(kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    setSize(kW, kH);
}
MutatorEditor::~MutatorEditor() { view.reset(); setLookAndFeel(nullptr); }
void MutatorEditor::resized() {
    if (view) view->setTransform(juce::AffineTransform::scale((float) getWidth() / kW));
}
