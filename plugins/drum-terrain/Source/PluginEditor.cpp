// Drum Terrain editor. All drawing is vector code or generated from the map data; designed at 1120 x 700 and scaled.
#include "PluginEditor.h"
#include "Presets.h"

using namespace juce;

namespace {
constexpr int W = 1120, H = 700;
constexpr int kMapX = 16, kMapY = 92, kMapSize = 432;

const Colour bg { 0xff101a1c }, panel { 0xff182628 }, cell { 0xff213437 }, ink { 0xffe6f0ea },
             dim { 0xff7f9a96 }, accentColour { 0xffe8c468 };
const Colour partColour[dt::kParts] = { Colour(0xffff7a5c), Colour(0xffffc857), Colour(0xff6fd3c1), Colour(0xffb69cff) };

Font font(float h, bool bold = false) { return Font(FontOptions(h, bold ? Font::bold : Font::plain)); }

//==============================================================================
// The map: a contour drawing of how busy and how syncopated the current map is at every position.
class Terrain : public Component, public SettableTooltipClient {
public:
    explicit Terrain(DrumTerrainProcessor& p) : proc(p) {
        setTooltip("Drag to move through the map. Right and up add syncopation. Double-click for the centre.");
        setMouseCursor(MouseCursor::CrosshairCursor);
    }

    void paint(Graphics& g) override {
        const int map = roundToInt(proc.param("map"));
        if (map != drawnMap) render(map);
        const auto r = getLocalBounds().toFloat();
        g.drawImage(image, r);
        g.setColour(dim.withAlpha(0.8f));
        g.drawRect(r, 1.f);
        g.setFont(font(10.f, true));
        g.drawText("KICK SYNCOPATION  >", getLocalBounds().reduced(8), Justification::bottomRight);
        g.drawText("^  SNARE SYNCOPATION", getLocalBounds().reduced(8), Justification::topLeft);

        const auto s = proc.settings();
        for (int i = 0; i < dt::kParts; ++i) {
            const auto& part = s.parts[(size_t) i];
            if (!part.locked) continue;
            const auto at = toPoint(part.lockX, part.lockY).translated((float) (i - 2) * 3.f, 0.f);
            g.setColour(partColour[i]);
            g.fillEllipse(Rectangle<float>(14.f, 14.f).withCentre(at));
            g.setColour(bg);
            g.setFont(font(10.f, true));
            g.drawText(String(dt::partName(i)).substring(0, 1), Rectangle<float>(14.f, 14.f).withCentre(at),
                       Justification::centred);
        }
        const auto p = toPoint(s.x, s.y);
        g.setColour(ink.withAlpha(0.35f));
        g.drawHorizontalLine((int) p.y, 0.f, r.getWidth());
        g.drawVerticalLine((int) p.x, 0.f, r.getHeight());
        g.setColour(ink);
        g.drawEllipse(Rectangle<float>(20.f, 20.f).withCentre(p), 2.4f);
        g.fillEllipse(Rectangle<float>(6.f, 6.f).withCentre(p));
    }

    void mouseDown(const MouseEvent& e) override {
        proc.pushUndo();
        for (auto* id : { "x", "y" }) proc.apvts.getParameter(id)->beginChangeGesture();
        dragging = true;
        move(e.position);
    }
    void mouseDrag(const MouseEvent& e) override { move(e.position); }
    void mouseUp(const MouseEvent&) override {
        if (dragging)
            for (auto* id : { "x", "y" }) proc.apvts.getParameter(id)->endChangeGesture();
        dragging = false;
    }
    void mouseDoubleClick(const MouseEvent&) override {
        proc.setParam("x", 0.5f);
        proc.setParam("y", 0.5f);
    }

private:
    Point<float> toPoint(float x, float y) const { return { x * (float) getWidth(), (1.f - y) * (float) getHeight() }; }
    void move(Point<float> p) {
        if (!dragging) return;
        proc.apvts.getParameter("x")->setValueNotifyingHost(jlimit(0.f, 1.f, p.x / (float) getWidth()));
        proc.apvts.getParameter("y")->setValueNotifyingHost(jlimit(0.f, 1.f, 1.f - p.y / (float) getHeight()));
        repaint();
    }
    // Height = how much is going on between the beats at this position.
    static float height(int map, float x, float y) {
        float sum = 0.f;
        for (int part = 0; part < dt::kParts; ++part)
            for (int step = 0; step < 16; ++step)
                // the soft threshold bends the contours where steps come in and drop out
                sum += (step % 4 == 0 ? 0.3f : step % 2 == 0 ? 0.8f : 1.4f)
                       / (1.f + std::exp(2.2f * (4.5f - dt::weightAt(map, part, x, y, step))));
        return sum;
    }
    void render(int map) {
        constexpr int n = 216;
        std::vector<float> h((size_t) (n * n));
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i)
                h[(size_t) (j * n + i)] = height(map, (float) i / (n - 1), 1.f - (float) j / (n - 1));
        const auto range = std::minmax_element(h.begin(), h.end());
        const float lo = *range.first, span = jmax(1.f, *range.second - lo);
        static const Colour low[dt::kMaps] = { Colour(0xff1d2b3a), Colour(0xff15323a), Colour(0xff231f3d), Colour(0xff0f3136) };
        static const Colour high[dt::kMaps] = { Colour(0xffb8623f), Colour(0xff6f9a52), Colour(0xff9878b8), Colour(0xff4fae9c) };
        image = Image(Image::RGB, n, n, true);
        auto band = [&](int i, int j) { return (int) ((h[(size_t) (j * n + i)] - lo) / span * 11.99f); };
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const int b = band(i, j);
                auto c = low[map].interpolatedWith(high[map], (float) b / 11.f);
                if ((i + 1 < n && band(i + 1, j) != b) || (j + 1 < n && band(i, j + 1) != b)) c = c.brighter(0.35f);
                image.setPixelAt(i, j, c);
            }
        drawnMap = map;
    }

    DrumTerrainProcessor& proc;
    Image image;
    int drawnMap = -1;
    bool dragging = false;
};

//==============================================================================
// One bar of 16 steps at a time from the current beat, with the playhead.
class Roll : public Component {
public:
    explicit Roll(DrumTerrainProcessor& p) : proc(p) {}
    void paint(Graphics& g) override {
        const auto s = proc.settings();
        const double pos = proc.playPosition.load();
        const long long length = jlimit(1, dt::kMaxLength, s.length);
        long long head = -1;
        if (pos >= 0.0) {
            const long long tick = (long long) std::floor(pos / dt::rateBeats(s.rate)) - s.resetTick;
            head = ((tick % length) + length) % length;
        }
        const float labelW = 46.f, cw = ((float) getWidth() - labelW) / (float) length, rh = (float) getHeight() / dt::kParts;
        for (int part = 0; part < dt::kParts; ++part) {
            const float y = rh * (float) part;
            g.setColour(partColour[part]);
            g.setFont(font(10.f, true));
            g.drawText(String(dt::partName(part)).toUpperCase(), 0, (int) y, (int) labelW, (int) rh, Justification::centredLeft);
            for (long long k = 0; k < length; ++k) {
                const auto r = Rectangle<float>(labelW + cw * (float) k, y + 1.f, jmax(1.f, cw - 1.f), rh - 2.f);
                g.setColour(cell.withAlpha(k / 4 % 2 == 0 ? 1.f : 0.6f));
                g.fillRect(r);
                const long long tick = s.resetTick + k;
                const int v = dt::partVelocity(s, part, tick), e = dt::echoVelocity(s, part, tick);
                const float alpha = s.parts[(size_t) part].mute ? 0.25f : 1.f;
                if (v > 0) {
                    g.setColour(partColour[part].withAlpha(alpha));
                    g.fillRect(r.withTop(r.getBottom() - r.getHeight() * (float) v / 127.f));
                } else if (e > 0) {
                    g.setColour(partColour[part].withAlpha(0.6f * alpha));
                    g.drawRect(r.withTop(r.getBottom() - r.getHeight() * (float) e / 127.f), 1.f);
                }
            }
        }
        if (head >= 0) {
            g.setColour(ink.withAlpha(0.8f));
            g.drawRect(Rectangle<float>(labelW + cw * (float) head, 0.f, jmax(2.f, cw), (float) getHeight()), 1.2f);
        }
    }
private:
    DrumTerrainProcessor& proc;
};

//==============================================================================
class DragMidi : public Component, public SettableTooltipClient {
public:
    explicit DragMidi(DrumTerrainProcessor& p) : proc(p) {
        setTooltip("Drag into a Live clip slot or track to drop the beat as a MIDI clip you can edit.");
        setMouseCursor(MouseCursor::DraggingHandCursor);
    }
    void paint(Graphics& g) override {
        const auto r = getLocalBounds().toFloat().reduced(1.f);
        g.setColour(accentColour.withAlpha(isMouseOver() ? 0.3f : 0.16f));
        g.fillRoundedRectangle(r, 6.f);
        g.setColour(accentColour);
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
    DrumTerrainProcessor& proc;
    bool dragging = false;
};

class Lamp : public Button {
public:
    Lamp(Colour c) : Button("lamp"), colour(c) {}
    float glow = 0.f;
    void paintButton(Graphics& g, bool over, bool) override {
        const auto r = getLocalBounds().toFloat().reduced(3.f);
        g.setColour(colour.withAlpha(jlimit(0.f, 1.f, 0.25f + 0.75f * glow + (over ? 0.2f : 0.f))));
        g.fillEllipse(r);
        g.setColour(colour);
        g.drawEllipse(r, 1.2f);
    }
private:
    Colour colour;
};

struct PartControls {
    Slider density, accent, random, echo;
    Slider note, echoNote;
    TextButton mute { "MUTE" }, lock { "LOCK POS" };
    std::unique_ptr<Lamp> lamp, echoLamp;
    std::unique_ptr<SliderParameterAttachment> densityA, accentA, randomA, echoA, noteA, echoNoteA;
    std::unique_ptr<ButtonParameterAttachment> muteA;
};
} // namespace

//==============================================================================
class DrumTerrainEditor::Content : public Component, private Timer {
public:
    explicit Content(DrumTerrainProcessor& p) : proc(p), terrain(p), roll(p), drag(p) {
        for (Component* c : std::initializer_list<Component*> { &preset, &prev, &next, &save, &undo, &redo, &terrain, &roll,
                                                                &spawn, &dice, &reseed, &learn, &drag })
            addAndMakeVisible(c);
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
        spawn.onClick = [this] { proc.spawnPosition(); };
        dice.onClick = [this] { proc.randomDensity(); };
        reseed.onClick = [this] { proc.reseed(); };
        learn.onClick = [this] { proc.learn(proc.learning() >= 0 ? -1 : 0); };
        spawn.setTooltip("Jump to a random place on the map.");
        dice.setTooltip("New random Density for all four parts.");
        reseed.setTooltip("A different take on the Random amounts.");
        learn.setTooltip("Click, then play a key for each note box in turn. Click a box to choose it. Click Learn again to finish.");

        for (int i = 0; i < dt::kMaps; ++i) {
            auto& b = maps[i];
            b.setButtonText(dt::mapName(i));
            b.setTooltip(dt::mapBlurb(i));
            b.onClick = [this, i] { proc.pushUndo(); proc.setParam("map", (float) i); };
            addAndMakeVisible(b);
        }
        for (int i = 0; i < dt::kParts; ++i) buildPart(i);

        knob(swing, swingA, "swing"); knob(length, lengthA, "length"); knob(gate, gateA, "gate");
        knob(volume, volumeA, "volume");
        combo(rate, rateA, "rate", "Length of one step.");
        combo(sync, syncA, "sync", "Follow Live's transport, or run on its own.");
        for (int i = 1; i <= 16; ++i) { channel.addItem("Ch " + String(i), i); bars.addItem(String(i) + (i == 1 ? " bar" : " bars"), i); }
        channelA = std::make_unique<ComboBoxParameterAttachment>(*proc.apvts.getParameter("channel"), channel);
        barsA = std::make_unique<ComboBoxParameterAttachment>(*proc.apvts.getParameter("bars"), bars);
        addAndMakeVisible(channel); addAndMakeVisible(bars);
        toggle(on, onA, "on"); toggle(midiOut, midiOutA, "midiOut"); toggle(synth, synthA, "synth");
        toggle(resetKey, resetKeyA, "resetKey");
        on.setTooltip("Automate this to start and stop the drummer.");
        resetKey.setTooltip("Sending MIDI note 24 to this track restarts the beat from step one.");

        fillPresets();
        refresh();
        startTimerHz(30);
    }

    void paint(Graphics& g) override {
        g.fillAll(bg);
        g.setFont(font(22.f, true));
        g.setColour(ink);
        g.drawText("DRUM", 16, 10, 70, 30, Justification::centredLeft);
        g.setColour(accentColour);
        g.drawText("TERRAIN", 84, 10, 130, 30, Justification::centredLeft);

        g.setColour(panel);
        for (int i = 0; i < dt::kParts; ++i) g.fillRoundedRectangle(partBounds(i).toFloat(), 8.f);
        g.fillRoundedRectangle(8.f, 578.f, (float) W - 16.f, 114.f, 8.f);

        g.setFont(font(10.f, true));
        static const char* const heads[] = { "DENSITY", "ACCENT", "RANDOM", "ECHO" };
        for (int i = 0; i < dt::kParts; ++i) {
            const auto r = partBounds(i);
            g.setColour(partColour[i]);
            g.setFont(font(15.f, true));
            g.drawText(String(dt::partName(i)).toUpperCase(), r.getX() + 34, r.getY() + 8, 80, 20, Justification::centredLeft);
            g.setColour(dim);
            g.setFont(font(10.f, true));
            for (int k = 0; k < 4; ++k)
                g.drawText(heads[k], r.getX() + 130 + k * 76, r.getY() + 90, 72, 14, Justification::centred);
            g.drawText("NOTE", r.getX() + 12, r.getY() + 56, 40, 20, Justification::centredLeft);
            g.drawText("ECHO", r.getX() + 12, r.getY() + 80, 40, 20, Justification::centredLeft);
        }
        static const char* const names[] = { "SHUFFLE %", "RESET STEP", "GATE", "KIT VOL" };
        for (int i = 0; i < 4; ++i) g.drawText(names[i], 20 + i * 76, 674, 72, 14, Justification::centred);
        g.drawText("RATE", 336, 596, 80, 14, Justification::centredLeft);
        g.drawText("PLAY", 428, 596, 80, 14, Justification::centredLeft);
        g.drawText("MIDI CHANNEL", 540, 596, 100, 14, Justification::centredLeft);
        g.drawText("CLIP LENGTH", 884, 596, 100, 14, Justification::centredLeft);
    }

    void resized() override {
        preset.setBounds(250, 12, 250, 28); prev.setBounds(216, 12, 30, 28); next.setBounds(506, 12, 30, 28);
        save.setBounds(544, 12, 60, 28); undo.setBounds(980, 12, 60, 28); redo.setBounds(1044, 12, 60, 28);
        for (int i = 0; i < dt::kMaps; ++i) maps[i].setBounds(kMapX + i * 109, 54, 105, 28);
        terrain.setBounds(kMapX, kMapY, kMapSize, kMapSize);
        spawn.setBounds(kMapX, 536, 140, 30); dice.setBounds(kMapX + 146, 536, 140, 30); reseed.setBounds(kMapX + 292, 536, 140, 30);
        learn.setBounds(880, 12, 90, 28);
        for (int i = 0; i < dt::kParts; ++i) {
            auto& c = parts[i];
            const auto r = partBounds(i);
            c.lamp->setBounds(r.getX() + 8, r.getY() + 8, 20, 20);
            c.mute.setBounds(r.getX() + 12, r.getY() + 32, 44, 20);
            c.lock.setBounds(r.getX() + 60, r.getY() + 32, 62, 20);
            c.note.setBounds(r.getX() + 50, r.getY() + 57, 58, 20);
            c.echoNote.setBounds(r.getX() + 50, r.getY() + 81, 58, 20);
            c.echoLamp->setBounds(r.getX() + 108, r.getY() + 81, 20, 20);
            Slider* k[] = { &c.density, &c.accent, &c.random, &c.echo };
            for (int j = 0; j < 4; ++j) k[j]->setBounds(r.getX() + 130 + j * 76, r.getY() + 8, 72, 82);
        }
        // the roll sits under the part strips
        roll.setBounds(468, 516, 636, 54);
        Slider* k[] = { &swing, &length, &gate, &volume };
        for (int i = 0; i < 4; ++i) k[i]->setBounds(20 + i * 76, 588, 72, 86);
        rate.setBounds(336, 614, 80, 28); sync.setBounds(428, 614, 100, 28); channel.setBounds(540, 614, 80, 28);
        on.setBounds(640, 592, 100, 24); midiOut.setBounds(640, 618, 100, 24); synth.setBounds(640, 644, 110, 24);
        resetKey.setBounds(752, 644, 130, 24);
        bars.setBounds(884, 614, 90, 28); drag.setBounds(984, 606, 120, 44);
    }

private:
    static Rectangle<int> partBounds(int i) { return { 468, 54 + i * 115, 644, 109 }; }

    void buildPart(int i) {
        auto& c = parts[i];
        const String n(i + 1);
        auto rotary = [&](Slider& s, std::unique_ptr<SliderParameterAttachment>& a, const String& id, const String& tip) {
            s.setSliderStyle(Slider::RotaryVerticalDrag);
            s.setTextBoxStyle(Slider::TextBoxBelow, false, 56, 16);
            s.setColour(Slider::rotarySliderFillColourId, partColour[i]);
            s.setColour(Slider::thumbColourId, partColour[i]);
            s.setTooltip(tip);
            addAndMakeVisible(s);
            a = std::make_unique<SliderParameterAttachment>(*proc.apvts.getParameter(id), s);
        };
        rotary(c.density, c.densityA, "density" + n, "How many notes. Zero silences the part.");
        rotary(c.accent, c.accentA, "accent" + n, "How far strong and weak hits differ in velocity.");
        rotary(c.random, c.randomA, "random" + n, "How much hits come and go from one repeat to the next.");
        rotary(c.echo, c.echoA, "echo" + n, "Velocity of extra notes half way between hits. Zero is off.");
        auto noteBox = [&](Slider& s, std::unique_ptr<SliderParameterAttachment>& a, int output) {
            s.setSliderStyle(Slider::LinearBarVertical);
            s.setColour(Slider::trackColourId, Colours::transparentBlack);
            s.setTooltip("Output note. Drag up or down, or use Learn.");
            addAndMakeVisible(s);
            a = std::make_unique<SliderParameterAttachment>(*proc.apvts.getParameter("note" + String(output + 1)), s);
            s.textFromValueFunction = [](double v) { return MidiMessage::getMidiNoteName(roundToInt(v), true, true, 3); };
            s.updateText();
            s.onDragStart = [this, output] { if (proc.learning() >= 0) proc.learn(output); };
        };
        noteBox(c.note, c.noteA, i);
        noteBox(c.echoNote, c.echoNoteA, i + dt::kParts);
        c.lamp = std::make_unique<Lamp>(partColour[i]);
        c.echoLamp = std::make_unique<Lamp>(partColour[i]);
        c.lamp->setTooltip("Click to hear this note.");
        c.echoLamp->setTooltip("Click to hear the echo note.");
        c.lamp->onClick = [this, i] { proc.audition(i); };
        c.echoLamp->onClick = [this, i] { proc.audition(i + dt::kParts); };
        addAndMakeVisible(*c.lamp);
        addAndMakeVisible(*c.echoLamp);
        c.mute.setClickingTogglesState(true);
        c.mute.setColour(TextButton::buttonOnColourId, Colour(0xffa8483c));
        addAndMakeVisible(c.mute);
        c.muteA = std::make_unique<ButtonParameterAttachment>(*proc.apvts.getParameter("mute" + n), c.mute);
        c.lock.setColour(TextButton::buttonOnColourId, partColour[i].darker(0.5f));
        c.lock.setTooltip("Hold this part at the current map position while the others move.");
        c.lock.onClick = [this, i, n] { proc.setLock(i, proc.param("lock" + n) < 0.5f); };
        addAndMakeVisible(c.lock);
    }

    void knob(Slider& s, std::unique_ptr<SliderParameterAttachment>& a, const String& id) {
        s.setSliderStyle(Slider::RotaryVerticalDrag);
        s.setTextBoxStyle(Slider::TextBoxBelow, false, 56, 16);
        s.setColour(Slider::rotarySliderFillColourId, accentColour);
        s.setColour(Slider::thumbColourId, accentColour);
        addAndMakeVisible(s);
        a = std::make_unique<SliderParameterAttachment>(*proc.apvts.getParameter(id), s);
    }
    void combo(ComboBox& c, std::unique_ptr<ComboBoxParameterAttachment>& a, const String& id, const String& tip) {
        auto* p = dynamic_cast<AudioParameterChoice*>(proc.apvts.getParameter(id));
        c.addItemList(p->choices, 1);
        c.setTooltip(tip);
        addAndMakeVisible(c);
        a = std::make_unique<ComboBoxParameterAttachment>(*p, c);
    }
    void toggle(ToggleButton& b, std::unique_ptr<ButtonParameterAttachment>& a, const String& id) {
        addAndMakeVisible(b);
        a = std::make_unique<ButtonParameterAttachment>(*proc.apvts.getParameter(id), b);
    }

    void fillPresets() {
        preset.clear(dontSendNotification);
        for (int i = 0; i < dtp::numFactory(); ++i) preset.addItem(dtp::factoryName(i), i + 1);
        userFiles = dtp::userDirectory().findChildFiles(File::findFiles, false, "*.dtpreset");
        userFiles.sort();
        if (!userFiles.isEmpty()) preset.addSectionHeading("Your presets");
        for (int i = 0; i < userFiles.size(); ++i) preset.addItem(userFiles[i].getFileNameWithoutExtension(), 1000 + i);
        shownPreset = {};
    }
    void stepPreset(int by) {
        const int n = dtp::numFactory();
        const int now = proc.factoryIndex();
        proc.loadFactoryPreset(now < 0 ? 0 : (now + by + n) % n);
    }
    void askName() {
        auto* w = new AlertWindow("Save preset", "Name", MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", proc.presetName());
        w->addButton("Save", 1, KeyPress(KeyPress::returnKey));
        w->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        Component::SafePointer<Content> self(this);
        w->enterModalState(true, ModalCallbackFunction::create([self, w](int result) {
            if (result == 1 && self != nullptr && self->proc.saveUserPreset(w->getTextEditorContents("name")))
                self->fillPresets();
        }), true);
    }

    void refresh() {
        const auto name = proc.presetName();
        if (name != shownPreset) {
            shownPreset = name;
            preset.setText(name, dontSendNotification);
        }
        const int map = roundToInt(proc.param("map"));
        for (int i = 0; i < dt::kMaps; ++i) maps[i].setToggleState(i == map, dontSendNotification);
        const int learning = proc.learning();
        learn.setToggleState(learning >= 0, dontSendNotification);
        learn.setButtonText(learning >= 0 ? "Learning..." : "Learn Key");
        for (int i = 0; i < dt::kParts; ++i) {
            auto& c = parts[i];
            c.lock.setToggleState(proc.param("lock" + String(i + 1)) > 0.5f, dontSendNotification);
            for (int k = 0; k < 2; ++k) {
                const int output = i + k * dt::kParts;
                auto& lamp = k == 0 ? *c.lamp : *c.echoLamp;
                const int f = proc.flash[output].load();
                lamp.glow = f != seen[output] ? 1.f : lamp.glow * 0.7f;
                seen[output] = f;
                lamp.repaint();
                auto& box = k == 0 ? c.note : c.echoNote;
                box.setColour(Slider::textBoxOutlineColourId, learning == output ? accentColour : dim.withAlpha(0.4f));
            }
        }
    }
    void timerCallback() override {
        refresh();
        terrain.repaint();
        roll.repaint();
    }

    DrumTerrainProcessor& proc;
    Terrain terrain;
    Roll roll;
    DragMidi drag;
    ComboBox preset, rate, sync, channel, bars;
    TextButton prev { "<" }, next { ">" }, save { "Save" }, undo { "Undo" }, redo { "Redo" }, learn { "Learn Key" },
               spawn { "Spawn XY" }, dice { "Random Density" }, reseed { "New Random Take" };
    TextButton maps[dt::kMaps];
    ToggleButton on { "On" }, midiOut { "MIDI out" }, synth { "Preview kit" }, resetKey { "Note 24 restarts" };
    PartControls parts[dt::kParts];
    Slider swing, length, gate, volume;
    std::unique_ptr<SliderParameterAttachment> swingA, lengthA, gateA, volumeA;
    std::unique_ptr<ComboBoxParameterAttachment> rateA, syncA, channelA, barsA;
    std::unique_ptr<ButtonParameterAttachment> onA, midiOutA, synthA, resetKeyA;
    Array<File> userFiles;
    String shownPreset;
    int seen[dt::kOutputs] {};
};

//==============================================================================
DrumTerrainEditor::DrumTerrainEditor(DrumTerrainProcessor& p) : AudioProcessorEditor(p), proc(p) {
    look.setColourScheme(LookAndFeel_V4::getMidnightColourScheme());
    look.setColour(TextButton::buttonColourId, cell);
    look.setColour(TextButton::buttonOnColourId, Colour(0xff8a6d2c));
    look.setColour(ComboBox::backgroundColourId, cell);
    look.setColour(Slider::rotarySliderOutlineColourId, cell);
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

DrumTerrainEditor::~DrumTerrainEditor() { setLookAndFeel(nullptr); }

void DrumTerrainEditor::paint(Graphics& g) { g.fillAll(bg); }

void DrumTerrainEditor::resized() {
    if (content) content->setTransform(AffineTransform::scale((float) getWidth() / W));
}

bool DrumTerrainEditor::keyPressed(const KeyPress& k) {
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z')) {
        if (k.getModifiers().isShiftDown()) proc.redo(); else proc.undo();
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { proc.redo(); return true; }
    return false;
}
