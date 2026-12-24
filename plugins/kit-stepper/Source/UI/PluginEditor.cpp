#include "PluginEditor.h"

using namespace ks;

namespace
{
namespace pal
{
const juce::Colour bg { 0xff12131f }, panel { 0xff1b1d2e }, raised { 0xff272a41 }, line { 0xff383c5a };
const juce::Colour lime { 0xffb6f24a }, sky { 0xff55d6ff }, coral { 0xffff6f61 }, text { 0xffeceefa }, dim { 0xff8a8fb0 };
}

juce::Font font(float h, bool bold = false)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}

// One hue per channel, walking round the wheel.
juce::Colour channelColour(int c) { return juce::Colour::fromHSV(std::fmod(0.22f + 0.1f * (float) c, 1.0f), 0.62f, 0.96f, 1.0f); }

class KsLook : public juce::LookAndFeel_V4
{
public:
    KsLook()
    {
        setColour(juce::TextButton::buttonColourId, pal::raised);
        setColour(juce::TextButton::buttonOnColourId, pal::lime);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
        setColour(juce::ComboBox::backgroundColourId, pal::raised);
        setColour(juce::ComboBox::outlineColourId, pal::line);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::ComboBox::arrowColourId, pal::dim);
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::raised);
        setColour(juce::PopupMenu::highlightedTextColourId, pal::lime);
        setColour(juce::Slider::textBoxTextColourId, pal::text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::trackColourId, pal::sky);
        setColour(juce::Slider::backgroundColourId, pal::line);
        setColour(juce::Slider::thumbColourId, pal::text);
        setColour(juce::TooltipWindow::backgroundColourId, pal::raised);
        setColour(juce::TooltipWindow::textColourId, pal::text);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(13.0f, true); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13.0f, true); }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(colour.brighter(down ? 0.25f : (over ? 0.12f : 0.0f)));
        g.fillRoundedRectangle(r, 5.0f);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(3.0f);
        const float radius = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = a0 + pos * (a1 - a0);
        const bool bipolar = std::abs(s.getMinimum() + s.getMaximum()) < 0.001; // pan, pitch, velocity, tone
        const float from = bipolar ? a0 + (float) s.valueToProportionOfLength(0.0) * (a1 - a0) : a0;
        juce::Path track, value;
        track.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, a0, a1, true);
        value.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, juce::jmin(from, angle), juce::jmax(from, angle), true);
        g.setColour(pal::line);
        g.strokePath(track, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(s.findColour(juce::Slider::rotarySliderFillColourId));
        g.strokePath(value, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(pal::raised);
        g.fillEllipse(juce::Rectangle<float>(radius * 1.25f, radius * 1.25f).withCentre(c));
        g.setColour(pal::text);
        g.drawLine({ c.getPointOnCircumference(radius * 0.2f, angle), c.getPointOnCircumference(radius * 0.6f, angle) }, 2.2f);
    }
};

struct Dial : public juce::Component
{
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::String caption;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;

    explicit Dial(const juce::String& c) : caption(c)
    {
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 15);
        addAndMakeVisible(slider);
    }
    void bind(KitStepperProcessor& p, const juce::String& id, const juce::String& help)
    {
        attachment.reset();
        if (auto* param = p.apvts.getParameter(id))
        {
            attachment = std::make_unique<juce::SliderParameterAttachment>(*param, slider, &p.undo);
            slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
        }
        slider.setTooltip(help);
    }
    void paint(juce::Graphics& g) override
    {
        g.setColour(pal::dim);
        g.setFont(font(11.0f, true));
        g.drawText(caption, getLocalBounds().removeFromTop(13), juce::Justification::centred);
    }
    void resized() override { slider.setBounds(getLocalBounds().withTrimmedTop(13)); }
};

// Drag this onto a Live track to drop the current pattern there as a MIDI clip.
class MidiDrag : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MidiDrag(KitStepperProcessor& p) : proc(p)
    {
        setTooltip("Drag onto a MIDI track to copy this pattern there as a clip");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }
    void paint(juce::Graphics& g) override
    {
        g.setColour(pal::sky);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.5f), 5.0f, 1.5f);
        g.setFont(font(12.0f, true));
        g.drawText("DRAG MIDI", getLocalBounds(), juce::Justification::centred);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 5) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ proc.createMidiFile().getFullPathName() }, false, this);
    }
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }

private:
    KitStepperProcessor& proc;
    bool dragging = false;
};

struct Brush { int strength = kMedium; bool flam = false; };

// Ten channel rows: pad name, mute/solo, and sixteen steps of the current page.
class Grid : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    static constexpr int headerW = 196, rulerH = 20;
    std::function<void(int)> onSelect;
    int selected = 0, page = 0;

    Grid(KitStepperProcessor& p, Brush& b) : proc(p), brush(b) { refreshBank(); }

    void refreshBank() { bank = proc.getBank(); seen = proc.bankVersion.load(); }

    void tick()
    {
        if (seen != proc.bankVersion.load()) refreshBank();
        for (int c = 0; c < kChannels; ++c)
        {
            const int n = proc.hitCount[(size_t) c].load();
            flash[c] = n != lastHits[c] ? 1.0f : flash[c] * 0.7f;
            lastHits[c] = n;
        }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const int index = proc.selectedPattern();
        const auto& pat = bank[(size_t) index];
        const bool here = proc.playPattern.load() == index;
        const int playing = here ? proc.playStep.load() : -1;

        g.setFont(font(11.0f, true));
        for (int i = 0; i < 16; ++i)
        {
            const int step = page * 16 + i;
            auto r = cell(0, i).withY(0).withHeight(rulerH - 4);
            g.setColour(step == playing ? pal::lime : (step < pat.length ? pal::dim : pal::line));
            g.drawText(juce::String(step + 1), r, juce::Justification::centred);
        }

        for (int c = 0; c < kChannels; ++c)
        {
            const auto row = juce::Rectangle<float>(0, rulerH + c * rowH(), (float) getWidth(), rowH() - 3);
            const auto colour = channelColour(c);
            if (c == selected)
            {
                g.setColour(pal::raised);
                g.fillRoundedRectangle(row, 6.0f);
            }
            g.setColour(colour.withAlpha(0.35f + 0.65f * flash[c]));
            g.fillRoundedRectangle(row.withWidth(26.0f).reduced(2.0f), 5.0f);
            g.setColour(flash[c] > 0.4f ? pal::bg : pal::text);
            g.setFont(font(12.0f, true));
            g.drawText(juce::String(c + 1), row.withWidth(26.0f), juce::Justification::centred);

            const bool missing = proc.sampleMissing(c);
            g.setColour(missing ? pal::coral : pal::text);
            g.setFont(font(13.0f, c == selected));
            g.drawText((missing ? "missing: " : "") + proc.channelName(c),
                       row.withTrimmedLeft(32).withWidth(headerW - 32 - 52), juce::Justification::centredLeft, true);

            drawToggle(g, muteBox(c), "M", proc.param(ids::ch(c, ids::mute)) > 0.5f, pal::coral);
            drawToggle(g, soloBox(c), "S", proc.param(ids::ch(c, ids::solo)) > 0.5f, pal::sky);

            for (int i = 0; i < 16; ++i)
            {
                const int step = page * 16 + i;
                const auto r = cell(c, i);
                const bool inside = step < pat.length;
                const uint8_t v = pat.cells[(size_t) c][(size_t) step];
                g.setColour(((step / 4) % 2 == 0 ? pal::raised.brighter(0.08f) : pal::panel.brighter(0.06f))
                                .withMultipliedAlpha(inside ? 1.0f : 0.3f));
                g.fillRoundedRectangle(r, 4.0f);
                if (const int s = strengthOf(v))
                {
                    // strength shows as how much of the cell is filled
                    auto fill = r.reduced(2.0f);
                    fill = fill.removeFromBottom(fill.getHeight() * (0.34f + 0.33f * (float) (s - 1)));
                    g.setColour(colour.withMultipliedAlpha(inside ? 1.0f : 0.3f));
                    g.fillRoundedRectangle(fill, 3.0f);
                    if (flamOf(v))
                    {
                        g.setColour(pal::text);
                        g.fillEllipse(r.getRight() - 9.0f, r.getY() + 4.0f, 4.0f, 4.0f);
                        g.fillEllipse(r.getRight() - 15.0f, r.getY() + 4.0f, 4.0f, 4.0f);
                    }
                }
                if (step == playing)
                {
                    g.setColour(pal::lime);
                    g.drawRoundedRectangle(r, 4.0f, 2.0f);
                }
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        painting = false;
        const int c = rowAt(e.y);
        if (c < 0) return;
        const auto p = e.position;
        if (muteBox(c).contains(p)) { toggle(ids::ch(c, ids::mute)); return; }
        if (soloBox(c).contains(p)) { toggle(ids::ch(c, ids::solo)); return; }
        select(c);
        if (e.x < headerW) { proc.audition(c); return; }

        const int step = stepAt(e.x);
        if (step < 0) return;
        refreshBank();
        auto& pat = bank[(size_t) proc.selectedPattern()];
        if (step >= pat.length) return;
        const uint8_t current = pat.cells[(size_t) c][(size_t) step];
        const uint8_t wanted = (uint8_t) (brush.strength | ((brush.flam || e.mods.isShiftDown()) ? kFlam : 0));
        paintValue = (e.mods.isPopupMenu() || current == wanted) ? (uint8_t) kOff : wanted;
        painting = true;
        paintRow = c;
        apply(step);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        const int step = stepAt(e.x);
        if (painting && step >= 0) apply(step);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (painting && changed) proc.commitBank(bank, "Edit steps");
        painting = changed = false;
    }

    bool isInterestedInFileDrag(const juce::StringArray& files) override
    {
        for (const auto& f : files)
            if (juce::File(f).hasFileExtension("wav;aif;aiff;flac;ogg")) return true;
        return false;
    }

    void filesDropped(const juce::StringArray& files, int, int y) override
    {
        int c = rowAt(y);
        if (c < 0) c = selected;
        // several files fill consecutive channels
        for (const auto& f : files)
            if (c < kChannels && proc.loadSample(c, juce::File(f))) { select(c); proc.audition(c); ++c; }
    }

private:
    float rowH() const { return (float) (getHeight() - rulerH) / (float) kChannels; }
    float cellW() const { return (float) (getWidth() - headerW) / 16.0f; }
    juce::Rectangle<float> cell(int c, int i) const
    {
        const float gap = i % 4 == 0 ? 3.0f : 1.0f;
        return { headerW + i * cellW() + gap, rulerH + c * rowH() + 1.0f, cellW() - gap - 1.0f, rowH() - 5.0f };
    }
    juce::Rectangle<float> muteBox(int c) const { return { headerW - 48.0f, rulerH + c * rowH() + (rowH() - 23) * 0.5f, 21.0f, 20.0f }; }
    juce::Rectangle<float> soloBox(int c) const { return muteBox(c).translated(24.0f, 0.0f); }
    int rowAt(int y) const
    {
        const int c = (int) std::floor((y - rulerH) / rowH());
        return c >= 0 && c < kChannels ? c : -1;
    }
    int stepAt(int x) const
    {
        if (x < headerW) return -1;
        const int i = (int) ((x - headerW) / cellW());
        return i >= 0 && i < 16 ? page * 16 + i : -1;
    }
    static void drawToggle(juce::Graphics& g, juce::Rectangle<float> r, const char* text, bool on, juce::Colour colour)
    {
        g.setColour(on ? colour : pal::panel);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(on ? pal::bg : pal::dim);
        g.setFont(font(11.0f, true));
        g.drawText(text, r, juce::Justification::centred);
    }
    void toggle(const juce::String& id) { proc.setParam(id, proc.param(id) > 0.5f ? 0.0f : 1.0f); repaint(); }
    void select(int c)
    {
        selected = c;
        if (onSelect) onSelect(c);
        repaint();
    }
    void apply(int step)
    {
        auto& pat = bank[(size_t) proc.selectedPattern()];
        if (step >= pat.length) return;
        auto& v = pat.cells[(size_t) paintRow][(size_t) step];
        if (v != paintValue) { v = paintValue; changed = true; repaint(); }
    }

    KitStepperProcessor& proc;
    Brush& brush;
    Bank bank {};
    int seen = -1, paintRow = 0;
    uint8_t paintValue = 0;
    bool painting = false, changed = false;
    float flash[kChannels] {};
    int lastHits[kChannels] {};
};

void style(juce::TextButton& b, const juce::String& text, const juce::String& help, juce::Colour on = pal::lime)
{
    b.setButtonText(text);
    b.setTooltip(help);
    b.setColour(juce::TextButton::buttonOnColourId, on);
    b.setMouseClickGrabsKeyboardFocus(false);
}
} // namespace

class KitStepperEditor::Content : public juce::Component, private juce::Timer
{
public:
    Content(KitStepperProcessor& p) : proc(p), grid(p, brush), midiDrag(p)
    {
        auto add = [this](juce::Component& c) { addAndMakeVisible(c); };
        add(grid);
        grid.onSelect = [this](int c) { bindChannel(c); };

        // ---- top bar ----
        for (int i = 0; i < numFactoryPresets(); ++i) presetBox.addItem(factoryPreset(i).name, i + 1);
        presetBox.setTextWhenNothingSelected(proc.presetName());
        presetBox.onChange = [this] {
            if (presetBox.getSelectedId() > 0) proc.loadFactory(presetBox.getSelectedId() - 1);
        };
        add(presetBox);
        style(prev, "<", "Previous preset");
        style(next, ">", "Next preset");
        style(save, "Save", "Save kit and patterns to a file");
        style(load, "Load", "Load a saved kit");
        prev.onClick = [this] { step(-1); };
        next.onClick = [this] { step(1); };
        save.onClick = [this] { chooseFile(true); };
        load.onClick = [this] { chooseFile(false); };
        for (auto* b : { &prev, &next, &save, &load }) add(*b);

        toggle(run, ids::run, "RUN", "Play the pattern while the host is stopped");
        toggle(follow, ids::seqOn, "FOLLOW HOST", "Play along whenever Live is playing");
        toggle(midiOut, ids::midiOut, "MIDI OUT", "Send the pattern as MIDI notes, channel 1-10 on C1-A1", pal::sky);
        master.setSliderStyle(juce::Slider::LinearHorizontal);
        master.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 18);
        bindSlider(master, ids::master, "Master level", masterAtt);
        add(master);

        // ---- pattern bar ----
        for (int i = 0; i < kBanks; ++i)
        {
            style(banks[i], juce::String::charToString((juce::juce_wchar) ('A' + i)), "Pattern bank", pal::sky);
            banks[i].onClick = [this, i] { setPattern(i * kPatternsPerBank + proc.selectedPattern() % kPatternsPerBank); };
            add(banks[i]);
        }
        for (int i = 0; i < kPatternsPerBank; ++i)
        {
            style(pats[i], juce::String(i + 1), "Pattern. While playing, the change lands on the next bar");
            pats[i].onClick = [this, i] { setPattern(proc.selectedPattern() / kPatternsPerBank * kPatternsPerBank + i); };
            add(pats[i]);
        }
        for (int i = 1; i <= kMaxSteps; ++i) lengthBox.addItem(juce::String(i) + " steps", i);
        lengthBox.onChange = [this] { editPattern("Pattern length", [this](Pattern& q) { q.length = lengthBox.getSelectedId(); }); };
        for (int i = 0; i < kNumResolutions; ++i) resBox.addItem(resolutionName(i), i + 1);
        resBox.onChange = [this] { editPattern("Step size", [this](Pattern& q) { q.resolution = resBox.getSelectedId() - 1; }); };
        style(shuffle, "SHUFFLE", "Swing this pattern's off-beat steps");
        shuffle.onClick = [this] { editPattern("Shuffle", [](Pattern& q) { q.shuffle = ! q.shuffle; }); };
        add(lengthBox); add(resBox); add(shuffle);
        for (auto* s : { &swing, &flam })
        {
            s->setSliderStyle(juce::Slider::LinearHorizontal);
            s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 46, 18);
            add(*s);
        }
        bindSlider(swing, ids::swing, "Shuffle amount, shared by all patterns", swingAtt);
        bindSlider(flam, ids::flam, "Gap between the two hits of a flam", flamAtt);

        // ---- brush, pages, tools ----
        const char* strengthNames[3] = { "SOFT", "MED", "HARD" };
        for (int i = 0; i < 3; ++i)
        {
            style(strengths[i], strengthNames[i], "Strength of the steps you draw");
            strengths[i].onClick = [this, i] { brush.strength = i + 1; refresh(); };
            add(strengths[i]);
        }
        style(flamBrush, "FLAM", "Draw steps as flams (or shift-click a step)", pal::sky);
        flamBrush.onClick = [this] { brush.flam = ! brush.flam; refresh(); };
        add(flamBrush);
        for (int i = 0; i < 4; ++i)
        {
            style(pages[i], juce::String(i * 16 + 1) + "-" + juce::String(i * 16 + 16), "Show these steps");
            pages[i].onClick = [this, i] { grid.page = i; followPage.setToggleState(false, juce::dontSendNotification); refresh(); };
            add(pages[i]);
        }
        style(followPage, "FOLLOW", "Turn pages with the playhead", pal::sky);
        followPage.setClickingTogglesState(true);
        add(followPage);

        tool(0, "Copy", "Copy this pattern", [this] { clip = proc.getBank()[(size_t) proc.selectedPattern()]; hasClip = true; });
        tool(1, "Paste", "Paste over this pattern", [this] { if (hasClip) editPattern("Paste", [this](Pattern& q) { q = clip; }); });
        tool(2, "Clear", "Clear the pattern", [this] { editPattern("Clear", [](Pattern& q) { clearPattern(q); }); });
        tool(3, "Clear ch", "Clear the selected channel", [this] { editPattern("Clear channel", [this](Pattern& q) { clearChannel(q, grid.selected); }); });
        tool(4, "Shift <", "Move the selected channel one step earlier (shift-click: whole pattern)", [this] { shift(-1); });
        tool(5, "Shift >", "Move the selected channel one step later (shift-click: whole pattern)", [this] { shift(1); });
        tool(6, "Random ch", "New random steps for the selected channel", [this] { editPattern("Randomise channel", [this](Pattern& q) { randomizeChannel(q, grid.selected, seed()); }); });
        tool(7, "Random", "New random pattern", [this] { editPattern("Randomise", [this](Pattern& q) { randomizePattern(q, seed()); }); });
        tool(8, "Alter", "Same hits, moved around", [this] { editPattern("Alter", [this](Pattern& q) { alterPattern(q, seed()); }); });
        tool(9, "Double", "Repeat the pattern into twice the length", [this] { editPattern("Double", [](Pattern& q) { doublePattern(q); }); });
        tool(10, "Undo", "Undo", [this] { proc.undo.undo(); });
        tool(11, "Redo", "Redo", [this] { proc.undo.redo(); });
        add(midiDrag);

        // ---- channel panel ----
        for (int i = 0; i < kNumBuiltIns; ++i) soundBox.addItem(builtInName(i), i + 1);
        soundBox.onChange = [this] {
            const int i = soundBox.getSelectedId() - 1;
            if (i >= 0) { proc.chooseBuiltIn(grid.selected, i); proc.audition(grid.selected); }
        };
        add(soundBox);
        style(loadSample, "Load sample...", "Use your own WAV, AIFF or FLAC (or drop it on a row)");
        style(builtIn, "Built-in", "Go back to the built-in sound");
        loadSample.onClick = [this] { chooseSample(); };
        builtIn.onClick = [this] { proc.clearSample(grid.selected); };
        add(loadSample); add(builtIn);
        for (auto* d : { &level, &pan, &pitch, &length, &vel, &tone, &start }) add(*d);
        style(gate, "GATE", "Cut the sound when the note or step ends", pal::sky);
        gate.onClick = [this] {
            const auto id = ids::ch(grid.selected, ids::gate);
            proc.setParam(id, proc.param(id) > 0.5f ? 0.0f : 1.0f);
        };
        add(gate);
        for (int i = 1; i <= 4; ++i) chokeBox.addItem(i == 1 ? juce::String("No choke") : "Choke group " + juce::String::charToString((juce::juce_wchar) ('A' + i - 2)), i);
        chokeBox.setTooltip("Channels in the same group cut each other off");
        chokeBox.onChange = [this] { if (chokeBox.getSelectedId() > 0) proc.setParam(ids::ch(grid.selected, ids::choke), (float) (chokeBox.getSelectedId() - 1)); };
        add(chokeBox);
        for (int n = 0; n < 128; ++n) noteBox.addItem("MIDI " + juce::MidiMessage::getMidiNoteName(n, true, true, 3), n + 1);
        noteBox.setTooltip("The note that plays this channel, and the note it sends");
        noteBox.onChange = [this] { if (noteBox.getSelectedId() > 0) proc.setParam(ids::ch(grid.selected, ids::note), (float) (noteBox.getSelectedId() - 1)); };
        add(noteBox);

        bindChannel(0);
        refresh();
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(pal::bg);
        g.setColour(pal::panel);
        g.fillRoundedRectangle(8, 60, 1104, 42, 8);
        g.fillRoundedRectangle(8, 108, 826, 500, 8);
        g.fillRoundedRectangle(842, 108, 270, 500, 8);
        g.fillRoundedRectangle(8, 614, 1104, 78, 8);

        g.setColour(pal::lime);
        g.setFont(font(24.0f, true));
        g.drawText("KIT STEPPER", 16, 8, 190, 30, juce::Justification::centredLeft);
        g.setColour(pal::dim);
        g.setFont(font(11.0f, true));
        g.drawText("OlAudio  -  drum machine", 17, 36, 190, 14, juce::Justification::centredLeft);
        g.drawText("MASTER", 906, 8, 80, 14, juce::Justification::centredLeft);
        g.drawText("BANK", 18, 72, 40, 18, juce::Justification::centredLeft);
        g.drawText("PATTERN", 196, 72, 60, 18, juce::Justification::centredLeft);
        g.drawText("AMOUNT", 797, 72, 52, 18, juce::Justification::centredLeft);
        g.drawText("FLAM", 962, 72, 34, 18, juce::Justification::centredLeft);

        g.setColour(channelColour(grid.selected));
        g.fillRoundedRectangle(854, 118, 4, 22, 2);
        g.setColour(pal::text);
        g.setFont(font(15.0f, true));
        g.drawText("Ch " + juce::String(grid.selected + 1) + "  " + proc.channelName(grid.selected), 866, 118, 236, 22,
                   juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        presetBox.setBounds(246, 16, 232, 28);
        prev.setBounds(216, 16, 28, 28);
        next.setBounds(480, 16, 28, 28);
        save.setBounds(516, 16, 50, 28);
        load.setBounds(568, 16, 50, 28);
        run.setBounds(636, 16, 62, 28);
        follow.setBounds(702, 16, 104, 28);
        midiOut.setBounds(810, 16, 86, 28);
        master.setBounds(902, 24, 208, 24);

        for (int i = 0; i < kBanks; ++i) banks[i].setBounds(56 + i * 32, 68, 30, 26);
        for (int i = 0; i < kPatternsPerBank; ++i) pats[i].setBounds(254 + i * 32, 68, 30, 26);
        lengthBox.setBounds(520, 68, 96, 26);
        resBox.setBounds(620, 68, 76, 26);
        shuffle.setBounds(704, 68, 86, 26);
        swing.setBounds(846, 68, 112, 26);
        flam.setBounds(994, 68, 112, 26);

        grid.setBounds(16, 112, 812, 492);

        soundBox.setBounds(854, 148, 246, 26);
        loadSample.setBounds(854, 180, 160, 26);
        builtIn.setBounds(1018, 180, 82, 26);
        Dial* dials[] = { &level, &pan, &pitch, &length, &vel, &tone, &start };
        for (int i = 0; i < 7; ++i) dials[i]->setBounds(854 + (i % 3) * 82, 218 + (i / 3) * 102, 82, 94);
        gate.setBounds(954, 448, 64, 28);
        chokeBox.setBounds(854, 532, 120, 26);
        noteBox.setBounds(980, 532, 120, 26);

        for (int i = 0; i < 3; ++i) strengths[i].setBounds(18 + i * 54, 622, 52, 28);
        flamBrush.setBounds(184, 622, 58, 28);
        for (int i = 0; i < 4; ++i) pages[i].setBounds(262 + i * 62, 622, 60, 28);
        followPage.setBounds(512, 622, 72, 28);
        midiDrag.setBounds(996, 622, 106, 28);
        for (int i = 0; i < (int) tools.size(); ++i) tools[(size_t) i].setBounds(18 + i * 90, 656, 86, 28);
    }

private:
    void toggle(juce::TextButton& b, const juce::String& id, const juce::String& text, const juce::String& help,
                juce::Colour on = pal::lime)
    {
        style(b, text, help, on);
        b.onClick = [this, id] { proc.setParam(id, proc.param(id) > 0.5f ? 0.0f : 1.0f); refresh(); };
        addAndMakeVisible(b);
    }
    void tool(int i, const juce::String& text, const juce::String& help, std::function<void()> action)
    {
        auto& b = tools[(size_t) i];
        style(b, text, help);
        b.onClick = std::move(action);
        addAndMakeVisible(b);
    }
    void bindSlider(juce::Slider& s, const juce::String& id, const juce::String& help,
                    std::unique_ptr<juce::SliderParameterAttachment>& att)
    {
        s.setTooltip(help);
        att = std::make_unique<juce::SliderParameterAttachment>(*proc.apvts.getParameter(id), s, &proc.undo);
    }
    void bindChannel(int c)
    {
        auto bind = [this, c](Dial& d, const char* suffix, const char* help) {
            d.bind(proc, ids::ch(c, suffix), help);
            d.slider.setColour(juce::Slider::rotarySliderFillColourId, channelColour(c));
        };
        bind(level, ids::level, "Channel level");
        bind(pan, ids::pan, "Left / right");
        bind(pitch, ids::pitch, "Tuning in semitones");
        bind(length, ids::length, "How long the sound rings; 100% plays it all");
        bind(vel, ids::vel, "How much hit strength changes loudness; negative reverses it");
        bind(tone, ids::tone, "Left of centre darkens, right of centre thins");
        bind(start, ids::start, "Skip into the start of the sample");
        refresh();
        repaint();
    }
    void setPattern(int i) { proc.setParam(ids::pattern, (float) i); refresh(); }
    template <typename F> void editPattern(const juce::String& name, F&& f)
    {
        auto bank = proc.getBank();
        auto& q = bank[(size_t) proc.selectedPattern()];
        const Pattern before = q;
        f(q);
        if (! (q == before)) proc.commitBank(bank, name);
        grid.refreshBank();
        refresh();
    }
    void shift(int by)
    {
        const bool all = juce::ModifierKeys::currentModifiers.isShiftDown();
        editPattern("Shift", [this, by, all](Pattern& q) { if (all) shiftPattern(q, by); else shiftChannel(q, grid.selected, by); });
    }
    static uint32_t seed() { return (uint32_t) juce::Random::getSystemRandom().nextInt(); }
    void step(int by)
    {
        const int n = numFactoryPresets();
        proc.loadFactory((proc.factoryIndex() + by + n) % n);
        refresh();
    }
    void chooseFile(bool saving)
    {
        const auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        chooser = std::make_unique<juce::FileChooser>(saving ? "Save kit" : "Load kit", dir, "*.kitstepper");
        const int mode = juce::FileBrowserComponent::canSelectFiles
                          | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                    : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(mode, [this, saving](const juce::FileChooser& fc) {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            if (saving) proc.savePreset(f.withFileExtension("kitstepper"));
            else proc.loadPreset(f);
            refresh();
        });
    }
    void chooseSample()
    {
        const int c = grid.selected;
        chooser = std::make_unique<juce::FileChooser>("Load a sample", juce::File(proc.samplePath(c)), proc.wildcard());
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this, c](const juce::FileChooser& fc) {
                                 const auto f = fc.getResult();
                                 if (f.existsAsFile() && proc.loadSample(c, f)) proc.audition(c);
                             });
    }

    void refresh()
    {
        const int index = proc.selectedPattern();
        const auto bank = proc.getBank();
        const auto& q = bank[(size_t) index];
        for (int i = 0; i < kBanks; ++i) banks[i].setToggleState(index / kPatternsPerBank == i, juce::dontSendNotification);
        for (int i = 0; i < kPatternsPerBank; ++i)
        {
            const int n = index / kPatternsPerBank * kPatternsPerBank + i;
            pats[i].setToggleState(n == index, juce::dontSendNotification);
            pats[i].setColour(juce::TextButton::textColourOffId, bank[(size_t) n].isEmpty() ? pal::dim : pal::lime);
        }
        lengthBox.setSelectedId(q.length, juce::dontSendNotification);
        resBox.setSelectedId(q.resolution + 1, juce::dontSendNotification);
        shuffle.setToggleState(q.shuffle, juce::dontSendNotification);
        for (int i = 0; i < 3; ++i) strengths[i].setToggleState(brush.strength == i + 1, juce::dontSendNotification);
        flamBrush.setToggleState(brush.flam, juce::dontSendNotification);
        const int last = (q.length - 1) / 16;
        const int playing = proc.playPattern.load() == index ? proc.playStep.load() : -1;
        if (followPage.getToggleState() && playing >= 0) grid.page = playing / 16;
        for (int i = 0; i < 4; ++i)
        {
            pages[i].setToggleState(grid.page == i, juce::dontSendNotification);
            pages[i].setColour(juce::TextButton::textColourOffId, i <= last ? pal::text : pal::dim);
        }
        run.setToggleState(proc.param(ids::run) > 0.5f, juce::dontSendNotification);
        follow.setToggleState(proc.param(ids::seqOn) > 0.5f, juce::dontSendNotification);
        midiOut.setToggleState(proc.param(ids::midiOut) > 0.5f, juce::dontSendNotification);

        const int c = grid.selected;
        const bool user = proc.samplePath(c).isNotEmpty();
        soundBox.setSelectedId(user ? 0 : juce::roundToInt(proc.param(ids::ch(c, ids::sound))) + 1, juce::dontSendNotification);
        soundBox.setTextWhenNothingSelected(proc.channelName(c));
        builtIn.setEnabled(user);
        gate.setToggleState(proc.param(ids::ch(c, ids::gate)) > 0.5f, juce::dontSendNotification);
        chokeBox.setSelectedId(juce::roundToInt(proc.param(ids::ch(c, ids::choke))) + 1, juce::dontSendNotification);
        noteBox.setSelectedId(juce::roundToInt(proc.param(ids::ch(c, ids::note))) + 1, juce::dontSendNotification);
        if (presetBox.getText() != proc.presetName()) presetBox.setText(proc.presetName(), juce::dontSendNotification);
    }

    void timerCallback() override
    {
        refresh();
        grid.tick();
        repaint(850, 112, 260, 34);
    }

    KitStepperProcessor& proc;
    Brush brush;
    Grid grid;
    MidiDrag midiDrag;
    juce::ComboBox presetBox, lengthBox, resBox, soundBox, chokeBox, noteBox;
    juce::TextButton prev, next, save, load, run, follow, midiOut, shuffle, flamBrush, followPage, loadSample, builtIn, gate;
    juce::TextButton banks[kBanks], pats[kPatternsPerBank], strengths[3], pages[4];
    std::array<juce::TextButton, 12> tools;
    juce::Slider master, swing, flam;
    std::unique_ptr<juce::SliderParameterAttachment> masterAtt, swingAtt, flamAtt;
    Dial level { "LEVEL" }, pan { "PAN" }, pitch { "PITCH" }, length { "LENGTH" }, vel { "VELOCITY" }, tone { "TONE" }, start { "START" };
    Pattern clip;
    bool hasClip = false;
    std::unique_ptr<juce::FileChooser> chooser;
};

KitStepperEditor::KitStepperEditor(KitStepperProcessor& p)
    : AudioProcessorEditor(p), lnf(std::make_unique<KsLook>()), tooltip(this, 600)
{
    setLookAndFeel(lnf.get());
    content = std::make_unique<Content>(p);
    addAndMakeVisible(*content);
    setResizable(true, true);
    setResizeLimits(baseWidth * 7 / 10, baseHeight * 7 / 10, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio((double) baseWidth / baseHeight);
    setSize(baseWidth, baseHeight);
}

KitStepperEditor::~KitStepperEditor()
{
    content.reset();
    setLookAndFeel(nullptr);
}

void KitStepperEditor::paint(juce::Graphics& g) { g.fillAll(pal::bg); }

void KitStepperEditor::resized()
{
    content->setBounds(0, 0, baseWidth, baseHeight);
    content->setTransform(juce::AffineTransform::scale((float) getWidth() / (float) baseWidth));
}
