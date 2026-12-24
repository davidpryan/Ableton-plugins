// Progression Pad editor: vector drawn, no image assets. Laid out at 1200 x 800 and scaled to the window.
#include "PluginEditor.h"
#include "../PluginProcessor.h"
#include "../Presets.h"
#include <array>
#include <vector>

using namespace juce;

namespace {
constexpr int kW = 1200, kH = 800;
const Colour bg { 0xff10191c }, panel { 0xff18262a }, raised { 0xff23363b }, line { 0xff35505a },
             text { 0xffeef7f5 }, dim { 0xff86a3a6 }, amber { 0xffffc457 }, mint { 0xff4fe0a8 }, rose { 0xffff6f8b };

Font font(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }

Colour levelColour(int level) {
    switch (level) {
        case 3: return Colour(0xff2f9e74);
        case 2: return Colour(0xff25735f);
        case 1: return Colour(0xff32586b);
        case 0: return Colour(0xff41395a);
        default: return raised;
    }
}
Colour padColour(int pad) { return Colour::fromHSV(std::fmod(0.08f + 0.137f * (float) pad, 1.f), 0.55f, 0.95f, 1.f); }

struct Look : LookAndFeel_V4 {
    Look() {
        setColour(TextButton::buttonColourId, raised);
        setColour(TextButton::buttonOnColourId, amber);
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, bg);
        setColour(ComboBox::backgroundColourId, raised);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::outlineColourId, line);
        setColour(ComboBox::arrowColourId, dim);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::textColourId, text);
        setColour(PopupMenu::highlightedBackgroundColourId, amber);
        setColour(PopupMenu::highlightedTextColourId, bg);
        setColour(Slider::trackColourId, amber.withAlpha(0.75f));
        setColour(Slider::backgroundColourId, raised);
        setColour(Slider::thumbColourId, text);
        setColour(Slider::textBoxTextColourId, text);
        setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour(ToggleButton::textColourId, text);
        setColour(ToggleButton::tickColourId, amber);
        setColour(ToggleButton::tickDisabledColourId, dim);
        setColour(AlertWindow::backgroundColourId, panel);
    }
};

struct View {                       // shared editor state
    int spelling = -1;              // -1 follow the key, else 0 sharps / 1 flats
    bool flats = false, editing = false, velEdit = false, velLane = false, audition = true;
    int page = -1;                  // -1 all bars, else first of four bars / 4
};

//==============================================================================
struct PadButton : Component, DragAndDropTarget, SettableTooltipClient {
    PadButton(ProgressionProcessor& p, View& v, int i) : proc(p), view(v), index(i) {
        setTooltip("Click to play. Drag onto the timeline to add it. Alt-drag onto another pad to copy the chord.");
    }
    int level = -1;
    bool playing = false;
    void paint(Graphics& g) override {
        const auto& c = proc.pattern().pads[(size_t) index];
        const auto r = getLocalBounds().toFloat().reduced(3.f);
        g.setColour(levelColour(level));
        g.fillRoundedRectangle(r, 8.f);
        if (playing) { g.setColour(text.withAlpha(0.22f)); g.fillRoundedRectangle(r, 8.f); }
        g.setColour(padColour(index));
        g.fillRoundedRectangle(r.getX() + 8.f, r.getY() + 7.f, 18.f, 4.f, 2.f);
        const bool selected = proc.selectedPad() == index;
        g.setColour(selected ? amber : over ? amber.withAlpha(0.6f) : line);
        g.drawRoundedRectangle(r, 8.f, selected ? 2.5f : 1.f);
        g.setColour(dim.brighter(0.4f));
        g.setFont(font(11.f));
        g.drawText(String(index + 1), getLocalBounds().reduced(11, 8), Justification::topRight);
        if (c.empty()) {
            g.drawText("empty", getLocalBounds(), Justification::centred);
            return;
        }
        g.setColour(text);
        g.setFont(font(20.f, true));
        g.drawFittedText(String(pp::chordName(c, view.flats)) + (c.edited ? " *" : ""), getLocalBounds().reduced(8, 14), Justification::centred, 1);
        g.setColour(text.withAlpha(0.6f));
        g.setFont(font(12.f));
        g.drawText(pp::numeral(c, proc.pattern().s.setRoot), getLocalBounds().reduced(11, 8), Justification::bottomLeft);
        g.drawText(level == 3 ? "strong" : level == 2 ? "good" : level == 1 ? "colour" : level == 0 ? "leftfield" : "",
                   getLocalBounds().reduced(11, 8), Justification::bottomRight);
    }
    void mouseDown(const MouseEvent&) override { dragged = false; proc.padDown(index); }
    void mouseDrag(const MouseEvent& e) override {
        if (!dragged && e.getDistanceFromDragStart() > 6)
            if (auto* dc = DragAndDropContainer::findParentDragContainerFor(this)) {
                dragged = true;
                proc.padUp();
                dc->startDragging(index, this);
            }
    }
    void mouseUp(const MouseEvent&) override { if (!dragged) proc.padUp(); }
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.isInt() && (int) d.description != index; }
    void itemDragEnter(const SourceDetails&) override { over = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { over = false; repaint(); }
    void itemDropped(const SourceDetails& d) override {
        over = false;
        if (!ModifierKeys::currentModifiers.isAltDown()) { repaint(); return; }
        const int from = (int) d.description;
        proc.beginEdit();
        proc.edit([&](pp::Pattern& p) { p.pads[(size_t) index] = p.pads[(size_t) from]; p.pads[(size_t) index].edited = true; });
    }
    ProgressionProcessor& proc;
    View& view;
    const int index;
    bool over = false, dragged = false;
};

//==============================================================================
// Shows what is sounding; in edit mode it shows and changes the selected pad's notes.
struct Keyboard : Component, SettableTooltipClient {
    Keyboard(ProgressionProcessor& p, View& v) : proc(p), view(v) {
        setTooltip("With Edit chord on, click keys to add or remove notes. With Note velocity on, drag up and down on a note.");
    }
    static constexpr int kLo = 24, kHi = 108;
    static bool black(int n) { const int p = n % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
    static int whitesBelow(int n) { int c = 0; for (int i = kLo; i < n; ++i) c += !black(i); return c; }
    float whiteW() const { return (float) getWidth() / (float) whitesBelow(kHi + 1); }
    Rectangle<float> keyRect(int n) const {
        const float w = whiteW(), x = (float) whitesBelow(n) * w;
        return black(n) ? Rectangle<float>(x - w * 0.33f, 0.f, w * 0.66f, (float) getHeight() * 0.6f)
                        : Rectangle<float>(x, 0.f, w - 1.f, (float) getHeight());
    }
    void paint(Graphics& g) override {
        const auto& c = proc.pattern().pads[(size_t) proc.selectedPad()];
        const uint64_t lo = proc.soundingNotes[0].load(), hi = proc.soundingNotes[1].load();
        for (bool drawBlack : { false, true })
            for (int n = kLo; n <= kHi; ++n) {
                if (black(n) != drawBlack) continue;
                const auto r = keyRect(n);
                const bool on = ((n < 64 ? lo : hi) >> (n & 63)) & 1;
                const bool inChord = view.editing && c.has(n);
                g.setColour(on ? rose : inChord ? amber : drawBlack ? Colour(0xff1b2023) : Colour(0xffdde6e4));
                g.fillRect(r);
                if (inChord && view.velEdit)
                    for (int i = 0; i < c.n; ++i) if (c.note[(size_t) i] == n) {
                        g.setColour(bg.withAlpha(0.55f));
                        g.fillRect(r.withHeight(r.getHeight() * (1.f - (float) c.vel[(size_t) i] / 127.f)));
                        g.setColour(drawBlack ? text : bg);
                        g.setFont(font(10.f, true));
                        g.drawText(String(c.vel[(size_t) i]), r.expanded(5.f, 0.f).removeFromBottom(14.f), Justification::centred, false);
                    }
                if (n % 12 == 0 && !on && !inChord) {
                    g.setColour(bg);
                    g.setFont(font(10.f));
                    g.drawText(pp::noteName(n, view.flats), r.withTrimmedTop(r.getHeight() - 14.f), Justification::centred, false);
                }
            }
    }
    int keyAt(Point<float> p) const {
        for (int n = kLo; n <= kHi; ++n) if (black(n) && keyRect(n).contains(p)) return n;
        for (int n = kLo; n <= kHi; ++n) if (!black(n) && keyRect(n).withWidth(whiteW()).contains(p)) return n;
        return -1;
    }
    void mouseDown(const MouseEvent& e) override {
        velNote = -1;
        const int n = keyAt(e.position);
        if (!view.editing || n < 0) return;
        const int pad = proc.selectedPad();
        const bool had = proc.pattern().pads[(size_t) pad].has(n);
        proc.beginEdit();
        if (view.velEdit) { if (had) { velNote = n; drag(e); } return; }
        proc.edit([&](pp::Pattern& p) {
            auto& c = p.pads[(size_t) pad];
            const bool was = c.empty();
            if (had) c.remove(n); else c.add(n, 96);
            if (was) c.root = n % 12;
            c.edited = true;
        });
        if (!had) { proc.padDown(pad); sounding = true; }
    }
    void mouseDrag(const MouseEvent& e) override { if (velNote >= 0) drag(e); }
    void mouseUp(const MouseEvent&) override { if (sounding) proc.padUp(); sounding = false; velNote = -1; }
    void drag(const MouseEvent& e) {
        const int pad = proc.selectedPad();
        const int vel = jlimit(1, 127, roundToInt(127.f * (1.f - e.position.y / (black(velNote) ? getHeight() * 0.6f : (float) getHeight()))));
        proc.edit([&](pp::Pattern& p) {
            auto& c = p.pads[(size_t) pad];
            for (int i = 0; i < c.n; ++i) if (c.note[(size_t) i] == velNote || e.mods.isShiftDown()) c.vel[(size_t) i] = (uint8_t) vel;
            c.edited = true;
        });
        repaint();
    }
    ProgressionProcessor& proc;
    View& view;
    int velNote = -1;
    bool sounding = false;
};

//==============================================================================
struct Timeline : Component, DragAndDropTarget, SettableTooltipClient {
    static constexpr int ruler = 18, name = 26;
    Timeline(ProgressionProcessor& p, View& v) : proc(p), view(v) {
        setTooltip("Drag pads here, or double-click to add the selected chord. Drag to move (Alt copies), drag the right edge to resize, "
                   "double-click or drag off to delete.");
    }
    int firstStep() const { return view.page < 0 ? 0 : view.page * 4 * pp::kBarSteps; }
    int shownSteps() const {
        if (view.page >= 0) return 4 * pp::kBarSteps;
        int bars = proc.pattern().s.bars;
        for (int i = 0; i < proc.pattern().numEvents; ++i)
            bars = jmax(bars, (proc.pattern().ev[(size_t) i].start + proc.pattern().ev[(size_t) i].len + pp::kBarSteps - 1) / pp::kBarSteps);
        return jmax(4, bars) * pp::kBarSteps;
    }
    float xOf(int step) const { return (float) (step - firstStep()) * (float) getWidth() / (float) shownSteps(); }
    float stepAt(float x) const { return (float) firstStep() + x * (float) shownSteps() / (float) getWidth(); }
    int snapped(float x) const {
        const int s = pp::snapSteps(proc.pattern().s.snap);
        return jlimit(0, pp::kMaxBars * pp::kBarSteps - s, (int) (stepAt(x) / (float) s) * s);
    }
    Rectangle<float> rectOf(const pp::Event& e) const {
        return { xOf(e.start) + 1.f, (float) ruler, xOf(e.start + e.len) - xOf(e.start) - 2.f, (float) (getHeight() - ruler) };
    }
    void paint(Graphics& g) override {
        const auto& p = proc.pattern();
        g.fillAll(panel);
        const int loop = p.s.bars * pp::kBarSteps;
        for (int s = firstStep(); s < firstStep() + shownSteps(); ++s) {
            const bool bar = s % pp::kBarSteps == 0, beat = s % 4 == 0;
            if (!bar && !beat && shownSteps() > 8 * pp::kBarSteps) continue;
            g.setColour(bar ? line.brighter(0.3f) : beat ? line : line.withAlpha(0.35f));
            g.fillRect(xOf(s), bar ? 0.f : (float) ruler, 1.f, (float) getHeight());
            if (bar) { g.setColour(dim); g.setFont(font(11.f, true)); g.drawText(String(s / pp::kBarSteps + 1), (int) xOf(s) + 4, 1, 40, ruler - 2, Justification::centredLeft); }
        }
        for (int i = 0; i < p.numEvents; ++i) {
            const auto& e = p.ev[(size_t) i];
            const auto r = rectOf(e);
            if (r.getRight() < 0 || r.getX() > (float) getWidth()) continue;
            const auto& c = p.pads[(size_t) e.pad];
            const Colour col = padColour(e.pad).withMultipliedAlpha(e.start < loop ? 1.f : 0.3f);
            g.setColour(col.withMultipliedAlpha(0.28f));
            g.fillRoundedRectangle(r, 4.f);
            g.setColour(col);
            g.drawRoundedRectangle(r, 4.f, 1.2f);
            g.fillRect(r.withHeight((float) name).reduced(1.f));
            g.setColour(bg);
            g.setFont(font(12.5f, true));
            g.drawText(c.empty() ? String("-") : String(pp::chordName(c, view.flats)), r.withHeight((float) name).reduced(3.f, 0.f), Justification::centredLeft, true);
            auto body = r.withTrimmedTop((float) name + 3.f).reduced(3.f, 2.f);
            g.setColour(col);
            if (view.velLane) {
                const float mid = body.getCentreY(), h = body.getHeight() * 0.5f * (float) e.vel / 100.f;
                g.fillRect(Rectangle<float>(body.getX(), jmin(mid, mid - h), body.getWidth(), jmax(1.5f, std::abs(h))));
                g.setColour(text);
                g.setFont(font(11.f));
                g.drawText((e.vel > 0 ? "+" : "") + String(e.vel), body.toNearestInt(), Justification::centredBottom);
            } else
                for (int k = 0; k < c.n; ++k)              // a tiny piano roll of the pad's notes
                    g.fillRect(body.getX(), body.getBottom() - 2.f - body.getHeight() * jlimit(0.f, 1.f, (float) (c.note[(size_t) k] - 30) / 60.f), body.getWidth(), 2.f);
        }
        g.setColour(amber);
        g.fillRect(xOf(loop) - 1.f, 0.f, 2.f, (float) getHeight());
        const double pos = proc.playPos.load();
        if (pos >= 0.0 && proc.playPattern.load() == proc.currentPattern()) {
            g.setColour(text);
            g.fillRect(xOf(0) + (float) pos * (float) getWidth() / (float) shownSteps(), 0.f, 2.f, (float) getHeight());
        }
        if (dropStep >= 0) {
            g.setColour(amber.withAlpha(0.3f));
            g.fillRect(xOf(dropStep), (float) ruler, xOf(dropStep + pp::snapSteps(p.s.snap)) - xOf(dropStep), (float) (getHeight() - ruler));
        }
    }
    int hit(Point<float> at) const {
        for (int i = 0; i < proc.pattern().numEvents; ++i)
            if (rectOf(proc.pattern().ev[(size_t) i]).expanded(1.f, 0.f).contains(at)) return i;
        return -1;
    }
    void mouseMove(const MouseEvent& e) override {
        const int i = hit(e.position);
        setMouseCursor(i >= 0 && !view.velLane && e.position.x > rectOf(proc.pattern().ev[(size_t) i]).getRight() - 8.f
                           ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
    }
    void mouseDown(const MouseEvent& e) override {
        mode = none;
        const int i = hit(e.position);
        if (i < 0) return;
        original = proc.pattern().ev[(size_t) i];
        before = proc.pattern();
        mode = view.velLane ? velocity : e.position.x > rectOf(original).getRight() - 8.f ? resize : move;
        started = false;
        grab = stepAt(e.position.x) - (float) original.start;
        if (view.audition && mode == move) { proc.padDown(original.pad); sounding = true; }
    }
    void mouseDrag(const MouseEvent& e) override {
        if (mode == none || (!started && e.getDistanceFromDragStart() < 4)) return;
        if (!started) { started = true; proc.beginEdit(); silence(); }
        auto edited = std::make_unique<pp::Pattern>(before);    // rebuild from the start of the drag
        int index = -1;
        for (int i = 0; i < edited->numEvents; ++i) if (edited->ev[(size_t) i].start == original.start) index = i;
        if (index < 0) return;
        if (mode == velocity) {
            const int vel = jlimit(-100, 100, original.vel - e.getDistanceFromDragStartY());
            for (int i = 0; i < edited->numEvents; ++i)
                if (i == index || e.mods.isShiftDown()) edited->ev[(size_t) i].vel = vel;
        } else if (mode == resize) {
            const int len = jmax(1, roundToInt(stepAt(e.position.x)) - original.start);
            pp::removeEvent(*edited, index);
            pp::addEvent(*edited, original.start, len, original.pad, original.vel);
        } else {
            if (!e.mods.isAltDown()) pp::removeEvent(*edited, index);
            const bool off = e.position.y < -30.f || e.position.y > (float) getHeight() + 30.f;
            if (!off) {
                const int s = pp::snapSteps(before.s.snap);
                const int delta = roundToInt((stepAt(e.position.x) - grab - (float) original.start) / (float) s) * s;
                pp::addEvent(*edited, jmax(0, original.start + delta), original.len, original.pad, original.vel);
            }
        }
        proc.edit([&](pp::Pattern& p) { p = *edited; });
        repaint();
    }
    void mouseUp(const MouseEvent&) override { silence(); mode = none; }
    void silence() { if (sounding) proc.padUp(); sounding = false; }
    void mouseDoubleClick(const MouseEvent& e) override {
        if (e.position.y < ruler) return;
        const int i = hit(e.position);
        proc.beginEdit();
        proc.edit([&](pp::Pattern& p) {
            if (i >= 0) pp::removeEvent(p, i);
            else pp::addEvent(p, snapped(e.position.x), pp::snapSteps(p.s.snap), proc.selectedPad());
        });
        repaint();
    }
    bool isInterestedInDragSource(const SourceDetails& d) override { return d.description.isInt(); }
    void itemDragMove(const SourceDetails& d) override { dropStep = snapped((float) d.localPosition.x); repaint(); }
    void itemDragExit(const SourceDetails&) override { dropStep = -1; repaint(); }
    void itemDropped(const SourceDetails& d) override {
        dropStep = -1;
        const int pad = (int) d.description;
        const int i = hit(d.localPosition.toFloat());
        proc.beginEdit();
        proc.edit([&](pp::Pattern& p) {
            if (i >= 0 && d.localPosition.y < ruler + name) p.ev[(size_t) i].pad = pad;   // on the name: swap, keep length
            else pp::addEvent(p, snapped((float) d.localPosition.x), pp::snapSteps(p.s.snap), pad);
        });
        repaint();
    }

    enum Mode { none, move, resize, velocity };
    ProgressionProcessor& proc;
    View& view;
    Mode mode = none;
    pp::Event original;
    pp::Pattern before;
    float grab = 0.f;
    bool started = false, sounding = false;
    int dropStep = -1;
};

struct DragMidi : Component, SettableTooltipClient {
    explicit DragMidi(ProgressionProcessor& p) : proc(p) { setTooltip("Drag into a clip slot or the arrangement to keep this progression as a MIDI clip."); }
    void paint(Graphics& g) override {
        g.setColour(amber);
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
    ProgressionProcessor& proc;
    bool dragging = false;
};
} // namespace

//==============================================================================
struct ProgressionEditor::Content : Component, private Timer {
    using SA = AudioProcessorValueTreeState::SliderAttachment;
    using BA = AudioProcessorValueTreeState::ButtonAttachment;
    using CA = AudioProcessorValueTreeState::ComboBoxAttachment;

    ProgressionProcessor& proc;
    View view;
    std::array<std::unique_ptr<PadButton>, pp::kPads> pads;
    Keyboard keys { proc, view };
    Timeline timeline { proc, view };
    DragMidi drag { proc };
    ComboBox presetBox, keyBox, snapBox, barsBox, viewBox;
    TextButton prev { "<" }, next { ">" }, save { "Save" }, load { "Load" }, undoB { "Undo" }, redoB { "Redo" };
    std::array<TextButton, pp::kPatterns> patterns;
    TextButton patternMenu { "Pattern..." }, setButton, setPrev { "<" }, setNext { ">" }, flats { "b / #" };
    TextButton editB { "Edit chord" }, learnB { "Learn" }, noteVel { "Note velocity" }, rootDown { "Root -" }, rootUp { "Root +" },
               down { "Notes -" }, up { "Notes +" }, reset { "Reset" }, clearChord { "Clear" }, copyC { "Copy" }, pasteC { "Paste" };
    TextButton rec { "REC" }, audition { "Audition" }, velLane { "Velocity" }, clearSeq { "Clear" }, pageMenu { "Copy bars..." };
    Slider shuffle;
    struct Row { std::unique_ptr<Label> label; std::unique_ptr<Component> control; };
    std::vector<Row> outputRows, soundRows;
    struct Setting { Component* control; int pp::Settings::* field; int offset; };
    std::vector<Setting> settings;
    std::vector<std::unique_ptr<SA>> sliderLinks;
    std::vector<std::unique_ptr<BA>> buttonLinks;
    std::vector<std::unique_ptr<CA>> comboLinks;
    std::unique_ptr<FileChooser> chooser;
    int shownVersion = -1, shownPattern = -1, shownSelected = -1, shownFrom = -2;

    explicit Content(ProgressionProcessor& p) : proc(p) {
        setSize(kW, kH);
        for (int i = 0; i < pp::kPads; ++i) {
            pads[(size_t) i] = std::make_unique<PadButton>(proc, view, i);
            addAndMakeVisible(*pads[(size_t) i]);
        }
        for (auto* c : std::initializer_list<Component*> { &keys, &timeline, &drag, &presetBox, &keyBox, &snapBox, &barsBox, &viewBox,
                 &prev, &next, &save, &load, &undoB, &redoB, &patternMenu, &setButton, &setPrev, &setNext, &flats, &editB, &learnB,
                 &noteVel, &rootDown, &rootUp, &down, &up, &reset, &clearChord, &copyC, &pasteC, &rec, &audition, &velLane, &clearSeq,
                 &pageMenu, &shuffle })
            addAndMakeVisible(c);

        int id = 1;
        String category;
        for (const auto& f : pp::factoryPresets()) {
            if (category != f.category) { category = f.category; presetBox.addSectionHeading(category); }
            presetBox.addItem(f.name, id++);
        }
        presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) { proc.loadFactory(presetBox.getSelectedId() - 1); refresh(); } };
        auto step = [this](int d) {
            const int n = (int) pp::factoryPresets().size();
            proc.loadFactory((proc.getCurrentProgram() + d + n) % n);
            refresh();
        };
        prev.onClick = [step] { step(-1); };
        next.onClick = [step] { step(1); };
        save.onClick = [this] { browse(true); };
        load.onClick = [this] { browse(false); };
        undoB.onClick = [this] { proc.undo(); refresh(); };
        redoB.onClick = [this] { proc.redo(); refresh(); };

        for (int i = 0; i < pp::kPatterns; ++i) {
            patterns[(size_t) i].setButtonText(String(i + 1));
            patterns[(size_t) i].onClick = [this, i] { proc.setParam(ids::pattern, (float) i); refresh(); };
            addAndMakeVisible(patterns[(size_t) i]);
        }
        patternMenu.onClick = [this] { showPatternMenu(); };

        setButton.setTooltip("Choose a chord set. It fills all 16 pads; the timeline follows.");
        setButton.onClick = [this] { showSetMenu(); };
        setPrev.onClick = [this] { stepSet(-1); };
        setNext.onClick = [this] { stepSet(1); };
        for (int i = 0; i < 12; ++i) keyBox.addItem("Key of " + String(pp::pcName(i, false)), i + 1);
        keyBox.onChange = [this] { change([this](pp::Pattern& q) { pp::changeRoot(q, keyBox.getSelectedId() - 1); }); };
        flats.setTooltip("Show flats or sharps. Only the names change.");
        flats.onClick = [this] { view.spelling = view.flats ? 0 : 1; refresh(); };

        editB.setClickingTogglesState(true);
        learnB.setClickingTogglesState(true);
        noteVel.setClickingTogglesState(true);
        learnB.setTooltip("Play a chord on your MIDI keyboard to put it on the selected pad.");
        editB.onClick = [this] { view.editing = editB.getToggleState(); if (!view.editing) noteVel.setToggleState(false, dontSendNotification), view.velEdit = false; refresh(); };
        noteVel.onClick = [this] { view.velEdit = noteVel.getToggleState(); if (view.velEdit) view.editing = true, editB.setToggleState(true, dontSendNotification); refresh(); };
        learnB.onClick = [this] { proc.learning = learnB.getToggleState(); };
        rootDown.onClick = [this] { chord([](pp::Chord& c) { c.root = (c.root + 11) % 12; }); };
        rootUp.onClick = [this] { chord([](pp::Chord& c) { c.root = (c.root + 1) % 12; }); };
        rootDown.setTooltip("Change which note the chord is named from (and which root is sent).");
        down.onClick = [this] { chord([](pp::Chord& c) { c.transpose(-1); }); };
        up.onClick = [this] { chord([](pp::Chord& c) { c.transpose(1); }); };
        reset.onClick = [this] {
            change([this](pp::Pattern& q) { q.pads[(size_t) proc.selectedPad()] = pp::buildSet(q.s.set, q.s.setRoot)[(size_t) proc.selectedPad()]; });
        };
        clearChord.onClick = [this] { chord([](pp::Chord& c) { c.n = 0; }); };
        copyC.onClick = [this] { proc.copyChord(); };
        pasteC.onClick = [this] { proc.pasteChord(); refresh(); };

        // ---- playback settings saved with the pattern ----
        addSetting("Velocity", &pp::Settings::velMode, { "Original", "Fixed 100" }, 0);
        addSetting("Vel. amount", &pp::Settings::velAmount, -64, 64);
        addSetting("Humanize vel.", &pp::Settings::humanVel, 0, 100);
        addSetting("Humanize time", &pp::Settings::humanTime, 0, 100);
        addSetting("Bass notes", &pp::Settings::bassMode, { "Keep", "Remove low bass", "Remove below" }, 0);
        addSetting("Below note", &pp::Settings::bassBelow, 0, 127, true);
        addSetting("Add root", &pp::Settings::addRoot, { "Off", "On top", "At bottom", "Both" }, 0);
        addSetting("Inversion", &pp::Settings::inversion, -3, 3);
        addSetting("Voicing", &pp::Settings::spread, { "As written", "Drop 2", "Drop 3", "Wide" }, 0);
        addSetting("Voice leading", &pp::Settings::lead, { "Off", "Smooth" }, 0);
        addSetting("Range low", &pp::Settings::rangeLo, 0, 127, true);
        addSetting("Range high", &pp::Settings::rangeHi, 0, 127, true);

        // ---- MIDI and sound ----
        addSlider(outputRows, "Octave", ids::octave);
        addSlider(outputRows, "Velocity +/-", ids::velocity);
        addToggle(outputRows, "Keys play pads (C1, C3, C5)", ids::midiTrig);
        addToggle(outputRows, "Keys only select (B plays)", ids::extOnly);
        addToggle(outputRows, "Use key velocity", ids::velSens);
        addSlider(outputRows, "Channel", ids::channel);
        addToggle(outputRows, "Also send root note", ids::rootOut);
        addSlider(outputRows, "Root channel", ids::rootChannel);
        addSlider(outputRows, "Root octave", ids::rootOctave);
        addToggle(soundRows, "Preview synth", ids::synthOn);
        addSlider(soundRows, "Volume", ids::synthVol);
        addSlider(soundRows, "Tone", ids::tone);
        addSlider(soundRows, "Release", ids::release);

        addChoice("Pattern change", ids::switchMode);
        addChoice("Clock", ids::sync);
        auto run = std::make_unique<ToggleButton>("Run timeline");
        buttonLinks.push_back(std::make_unique<BA>(proc.apvts, ids::run, *run));
        addAndMakeVisible(*run);
        runToggle = std::move(run);

        const char* const snaps[] = { "1 bar", "1/2", "1/4", "1/8", "1/16" };
        for (int i = 0; i < 5; ++i) snapBox.addItem(String("Snap ") + snaps[i], i + 1);
        for (int i = 1; i <= pp::kMaxBars; ++i) barsBox.addItem(String(i) + (i == 1 ? " bar" : " bars"), i);
        viewBox.addItemList({ "All bars", "Bars 1-4", "Bars 5-8", "Bars 9-12", "Bars 13-16" }, 1);
        viewBox.setSelectedId(1, dontSendNotification);
        snapBox.onChange = [this] { change([this](pp::Pattern& q) { q.s.snap = snapBox.getSelectedId() - 1; }); };
        barsBox.onChange = [this] { change([this](pp::Pattern& q) { q.s.bars = barsBox.getSelectedId(); }); };
        viewBox.onChange = [this] { view.page = viewBox.getSelectedId() - 2; timeline.repaint(); };
        shuffle.setSliderStyle(Slider::LinearHorizontal);
        shuffle.setTextBoxStyle(Slider::TextBoxRight, false, 44, 20);
        shuffle.setRange(50, 75, 1);
        shuffle.setTextValueSuffix("%");
        shuffle.onDragStart = [this] { proc.beginEdit(); };
        shuffle.onValueChange = [this] { proc.edit([this](pp::Pattern& q) { q.s.shuffle = roundToInt(shuffle.getValue()); }); };
        rec.setClickingTogglesState(true);
        rec.setColour(TextButton::buttonOnColourId, rose);
        rec.setTooltip("Record the pads you play while the timeline is running.");
        rec.onClick = [this] { proc.recording = rec.getToggleState(); };
        audition.setClickingTogglesState(true);
        audition.setToggleState(true, dontSendNotification);
        audition.onClick = [this] { view.audition = audition.getToggleState(); };
        velLane.setClickingTogglesState(true);
        velLane.setTooltip("Drag chords up or down to make them louder or softer. Shift changes all.");
        velLane.onClick = [this] { view.velLane = velLane.getToggleState(); timeline.repaint(); };
        clearSeq.onClick = [this] { change([](pp::Pattern& q) { q.numEvents = 0; }); };
        pageMenu.onClick = [this] { showPageMenu(); };

        layout();
        refresh();
        startTimerHz(30);
    }
    ~Content() override { proc.learning = false; proc.recording = false; }

    std::unique_ptr<ToggleButton> runToggle;
    std::vector<std::unique_ptr<ComboBox>> topChoices;

    void change(const std::function<void(pp::Pattern&)>& fn) { proc.beginEdit(); proc.edit(fn); refresh(); }
    void chord(const std::function<void(pp::Chord&)>& fn) {
        change([&](pp::Pattern& q) { auto& c = q.pads[(size_t) proc.selectedPad()]; fn(c); c.edited = true; });
    }

    // ---- per-pattern settings controls ----
    std::vector<std::unique_ptr<Label>> settingLabels;
    std::vector<std::unique_ptr<Component>> settingControls;
    void addSetting(const String& label, int pp::Settings::* field, const StringArray& items, int offset) {
        auto c = std::make_unique<ComboBox>();
        c->addItemList(items, 1);
        auto* raw = c.get();
        raw->onChange = [this, raw, field] { change([&](pp::Pattern& q) { q.s.*field = raw->getSelectedId() - 1; }); };
        keep(label, std::move(c), field, offset);
    }
    void addSetting(const String& label, int pp::Settings::* field, int lo, int hi, bool isNote = false) {
        auto s = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
        s->setTextBoxStyle(Slider::TextBoxRight, false, 40, 20);
        if (isNote) s->textFromValueFunction = [](double v) { return String(pp::noteName(roundToInt(v), false)); };
        s->setRange(lo, hi, 1);
        auto* raw = s.get();
        raw->onDragStart = [this] { proc.beginEdit(); dragging = true; };
        raw->onDragEnd = [this] { dragging = false; };
        raw->onValueChange = [this, raw, field] {
            if (!dragging) proc.beginEdit();
            proc.edit([&](pp::Pattern& q) { q.s.*field = roundToInt(raw->getValue()); });
        };
        keep(label, std::move(s), field, 0);
    }
    void keep(const String& label, std::unique_ptr<Component> c, int pp::Settings::* field, int offset) {
        auto l = std::make_unique<Label>(String(), label);
        l->setFont(font(12.f));
        l->setColour(Label::textColourId, dim);
        addAndMakeVisible(*l);
        addAndMakeVisible(*c);
        settings.push_back({ c.get(), field, offset });
        settingLabels.push_back(std::move(l));
        settingControls.push_back(std::move(c));
    }
    Component& addRow(std::vector<Row>& rows, const String& label, std::unique_ptr<Component> c) {
        auto l = std::make_unique<Label>(String(), label);
        l->setFont(font(12.f));
        l->setColour(Label::textColourId, dim);
        addAndMakeVisible(*l);
        addAndMakeVisible(*c);
        rows.push_back({ std::move(l), std::move(c) });
        return *rows.back().control;
    }
    void addSlider(std::vector<Row>& rows, const String& label, const char* id) {
        auto s = std::make_unique<Slider>(Slider::LinearHorizontal, Slider::TextBoxRight);
        s->setTextBoxStyle(Slider::TextBoxRight, false, 40, 20);
        auto& r = static_cast<Slider&>(addRow(rows, label, std::move(s)));
        sliderLinks.push_back(std::make_unique<SA>(proc.apvts, id, r));
    }
    void addToggle(std::vector<Row>& rows, const String& label, const char* id) {
        auto& r = static_cast<ToggleButton&>(addRow(rows, {}, std::make_unique<ToggleButton>(label)));
        buttonLinks.push_back(std::make_unique<BA>(proc.apvts, id, r));
    }
    void addChoice(const String& label, const char* id) {
        auto c = std::make_unique<ComboBox>();
        c->setTooltip(label);
        c->addItemList(static_cast<AudioParameterChoice*>(proc.apvts.getParameter(id))->choices, 1);
        comboLinks.push_back(std::make_unique<CA>(proc.apvts, id, *c));
        addAndMakeVisible(*c);
        topChoices.push_back(std::move(c));
    }

    // ---- menus ----
    void showSetMenu() {
        PopupMenu menu;
        const auto& sets = pp::chordSets();
        StringArray genres;
        for (const auto& s : sets) genres.addIfNotAlreadyThere(s.genre);
        for (const auto& genre : genres) {
            PopupMenu sub;
            for (int i = 0; i < (int) sets.size(); ++i)
                if (genre == sets[(size_t) i].genre) sub.addItem(i + 1, sets[(size_t) i].name, true, i == proc.pattern().s.set);
            menu.addSubMenu(genre, sub);
        }
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(setButton), [safe = Component::SafePointer<Content>(this)](int r) {
            if (safe && r > 0) safe->chooseSet(r - 1);
        });
    }
    void chooseSet(int set) {
        change([set](pp::Pattern& q) { pp::loadSet(q, set, pp::chordSets()[(size_t) set].defaultRoot); });
    }
    void stepSet(int d) {
        const int n = (int) pp::chordSets().size();
        chooseSet((proc.pattern().s.set + d + n) % n);
    }
    void showPatternMenu() {
        PopupMenu menu, all, chords;
        const int from = proc.currentPattern();
        for (int i = 0; i < pp::kPatterns; ++i) {
            all.addItem(100 + i, "Pattern " + String(i + 1), i != from);
            chords.addItem(200 + i, "Pattern " + String(i + 1), i != from);
        }
        menu.addSubMenu("Copy whole pattern to", all);
        menu.addSubMenu("Copy chords and settings to", chords);
        menu.addItem(1, "Clear pattern");
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(patternMenu), [safe = Component::SafePointer<Content>(this), from](int r) {
            if (!safe || r <= 0) return;
            auto& pr = safe->proc;
            pr.beginEdit();
            pr.editBank([&](pp::Bank& b) {
                auto& src = b[(size_t) from];
                if (r == 1) { src = {}; pp::loadSet(src, 0, 0); }
                else if (r < 200) b[(size_t) (r - 100)] = src;
                else { auto& dst = b[(size_t) (r - 200)]; dst.pads = src.pads; dst.s = src.s; }
            });
            safe->refresh();
        });
    }
    void showPageMenu() {
        PopupMenu menu;
        for (int from = 0; from < 4; ++from) {
            PopupMenu sub;
            for (int to = 0; to < 4; ++to)
                sub.addItem(1 + from * 4 + to, "to bars " + String(to * 4 + 1) + "-" + String(to * 4 + 4), to != from);
            menu.addSubMenu("Bars " + String(from * 4 + 1) + "-" + String(from * 4 + 4), sub);
        }
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(pageMenu), [safe = Component::SafePointer<Content>(this)](int r) {
            if (!safe || r <= 0) return;
            const int from = (r - 1) / 4 * 4, to = (r - 1) % 4 * 4;
            safe->change([&](pp::Pattern& q) { pp::copyBars(q, from, to, 4); q.s.bars = jmax(q.s.bars, to + 4); });
        });
    }
    void browse(bool saving) {
        ProgressionProcessor::userFolder().createDirectory();
        chooser = std::make_unique<FileChooser>(saving ? "Save preset" : "Load preset",
                                                ProgressionProcessor::userFolder().getChildFile(saving ? "My progression.progpad" : ""), "*.progpad");
        const int chooserFlags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
                                        : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(chooserFlags, [this, saving](const FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == File()) return;
            if (saving) proc.saveUser(f.withFileExtension("progpad")); else proc.loadUser(f);
            refresh();
        });
    }

    void layout() {
        presetBox.setBounds(276, 14, 240, 28);
        prev.setBounds(522, 14, 30, 28);
        next.setBounds(556, 14, 30, 28);
        save.setBounds(596, 14, 58, 28);
        load.setBounds(658, 14, 58, 28);
        undoB.setBounds(746, 14, 58, 28);
        redoB.setBounds(808, 14, 58, 28);
        drag.setBounds(1044, 14, 140, 28);
        for (int i = 0; i < pp::kPatterns; ++i) patterns[(size_t) i].setBounds(84 + i * 40, 54, 36, 28);
        patternMenu.setBounds(410, 54, 96, 28);
        topChoices[0]->setBounds(516, 54, 120, 28);
        runToggle->setBounds(660, 54, 130, 28);
        topChoices[1]->setBounds(796, 54, 110, 28);

        setPrev.setBounds(16, 92, 30, 28);
        setButton.setBounds(50, 92, 290, 28);
        setNext.setBounds(344, 92, 30, 28);
        keyBox.setBounds(384, 92, 120, 28);
        flats.setBounds(510, 92, 60, 28);
        for (int i = 0; i < pp::kPads; ++i) pads[(size_t) i]->setBounds(13 + (i % 4) * 140, 126 + (i / 4) * 96, 140, 96);

        // chord editor
        int y = 96;
        auto two = [&](Component& a, Component& b) { a.setBounds(588, y, 112, 26); b.setBounds(704, y, 112, 26); y += 30; };
        two(editB, learnB);
        noteVel.setBounds(588, y, 228, 26); y += 30;
        two(rootDown, rootUp);
        two(down, up);
        two(copyC, pasteC);
        two(reset, clearChord);

        y = 100;
        for (size_t i = 0; i < settings.size(); ++i) {
            settingLabels[i]->setBounds(836, y + (int) i * 32, 96, 24);
            settings[i].control->setBounds(932, y + (int) i * 32, 252, 24);
        }
        y = 300;
        for (auto& r : outputRows) {
            const bool toggle = dynamic_cast<ToggleButton*>(r.control.get()) != nullptr;
            r.label->setBounds(582, y, 90, 22);
            r.control->setBounds(toggle ? 586 : 668, y, toggle ? 236 : 154, 22);
            y += 24;
        }
        for (size_t i = 0; i < soundRows.size(); ++i) {
            const int x = 836 + (int) (i % 2) * 176, yy = 492 + (int) (i / 2) * 26;
            soundRows[i].label->setBounds(x, yy, 56, 22);
            soundRows[i].control->setBounds(i == 0 ? x + 4 : x + 52, yy, i == 0 ? 160 : 120, 22);
        }

        keys.setBounds(16, 550, 1168, 70);
        snapBox.setBounds(16, 630, 100, 28);
        barsBox.setBounds(122, 630, 90, 28);
        shuffle.setBounds(276, 630, 160, 28);
        rec.setBounds(448, 630, 56, 28);
        audition.setBounds(510, 630, 82, 28);
        velLane.setBounds(598, 630, 82, 28);
        clearSeq.setBounds(686, 630, 60, 28);
        viewBox.setBounds(960, 630, 108, 28);
        pageMenu.setBounds(1074, 630, 110, 28);
        timeline.setBounds(16, 664, 1168, 124);
    }

    void refresh() {
        shownVersion = proc.dataVersion.load();
        shownPattern = proc.currentPattern();
        shownSelected = proc.selectedPad();
        const auto& q = proc.pattern();
        const auto& set = pp::chordSets()[(size_t) q.s.set];
        const int major = (q.s.setRoot + (set.minor ? 3 : 0)) % 12;     // relative major decides the spelling
        view.flats = view.spelling >= 0 ? view.spelling == 1 : major == 5 || major == 10 || major == 3 || major == 8 || major == 1;
        for (int i = 0; i < 12; ++i) keyBox.changeItemText(i + 1, "Key of " + String(pp::pcName(i, view.flats)));
        keyBox.setSelectedId(0, dontSendNotification);
        setButton.setButtonText(String(set.genre) + "  /  " + set.name);
        keyBox.setSelectedId(q.s.setRoot + 1, dontSendNotification);
        snapBox.setSelectedId(q.s.snap + 1, dontSendNotification);
        barsBox.setSelectedId(q.s.bars, dontSendNotification);
        shuffle.setValue(q.s.shuffle, dontSendNotification);
        for (const auto& s : settings) {
            if (auto* c = dynamic_cast<ComboBox*>(s.control)) c->setSelectedId(q.s.*(s.field) + 1, dontSendNotification);
            if (auto* sl = dynamic_cast<Slider*>(s.control)) sl->setValue(q.s.*(s.field), dontSendNotification);
        }
        presetBox.setSelectedId(0, dontSendNotification);
        presetBox.setTextWhenNothingSelected(proc.presetName);
        for (int i = 0; i < pp::kPatterns; ++i) patterns[(size_t) i].setToggleState(i == shownPattern, dontSendNotification);
        shownFrom = -2;
        updatePads();
        repaint();
        keys.repaint();
        timeline.repaint();
    }

    void updatePads() {
        const int seq = proc.playSeqPad.load(), live = proc.playLivePad.load();
        const int from = live >= 0 ? live : seq >= 0 ? seq : proc.selectedPad();
        const int key = from * 1000 + (live + 1) * 20 + seq + 1;
        if (key == shownFrom) return;
        shownFrom = key;
        const auto& q = proc.pattern();
        const auto levels = pp::suggest(q.pads, from, q.s.setRoot, pp::chordSets()[(size_t) q.s.set].minor);
        for (int i = 0; i < pp::kPads; ++i) {
            pads[(size_t) i]->level = levels[(size_t) i];
            pads[(size_t) i]->playing = i == live || (live < 0 && i == seq);
            pads[(size_t) i]->repaint();
        }
    }

    void timerCallback() override {
        if (proc.dataVersion.load() != shownVersion || proc.currentPattern() != shownPattern || proc.selectedPad() != shownSelected) refresh();
        updatePads();
        keys.repaint();
        timeline.repaint();
        const int playing = proc.playPattern.load();
        if (playing != lastPlaying) { lastPlaying = playing; repaint(84, 82, 320, 6); }
    }
    int lastPlaying = -1;
    bool dragging = false;

    void paint(Graphics& g) override {
        g.fillAll(bg);
        g.setColour(amber);
        g.setFont(font(23.f, true));
        g.drawText("PROGRESSION PAD", 18, 12, 250, 32, Justification::centredLeft);
        g.setColour(panel);
        g.fillRoundedRectangle(578.f, 90.f, 248.f, 450.f, 8.f);
        g.fillRoundedRectangle(830.f, 90.f, 360.f, 450.f, 8.f);
        g.setColour(dim);
        g.setFont(font(11.f, true));
        g.drawText("PATTERN", 18, 54, 62, 28, Justification::centredLeft);
        g.drawText("MIDI OUT", 588, 280, 120, 14, Justification::centredLeft);
        g.drawText("SHUFFLE", 218, 630, 58, 28, Justification::centredLeft);
        const char* const names[] = { "strong", "good", "colour", "leftfield" };
        g.drawText("NEXT CHORD:", 16, 514, 90, 20, Justification::centredLeft);
        for (int i = 0; i < 4; ++i) {
            g.setColour(levelColour(3 - i));
            g.fillRoundedRectangle(108.f + (float) i * 92.f, 517.f, 14.f, 14.f, 3.f);
            g.setColour(dim);
            g.drawText(names[i], 126 + i * 92, 514, 66, 20, Justification::centredLeft);
        }
        const int playing = proc.playPattern.load();
        if (playing >= 0) {
            g.setColour(rose);
            g.fillRect(84 + playing * 40 + 4, 84, 28, 3);
        }
    }
};

ProgressionEditor::ProgressionEditor(ProgressionProcessor& p) : AudioProcessorEditor(p) {
    look = std::make_unique<Look>();
    setLookAndFeel(look.get());
    content = std::make_unique<Content>(p);
    addAndMakeVisible(*content);
    setResizable(true, true);
    setResizeLimits(kW * 3 / 4, kH * 3 / 4, kW * 3 / 2, kH * 3 / 2);
    getConstrainer()->setFixedAspectRatio((double) kW / kH);
    setSize(kW, kH);
}
ProgressionEditor::~ProgressionEditor() { content.reset(); setLookAndFeel(nullptr); }
void ProgressionEditor::paint(Graphics& g) { g.fillAll(bg); }
void ProgressionEditor::resized() { if (content) content->setTransform(AffineTransform::scale((float) getWidth() / kW)); }
