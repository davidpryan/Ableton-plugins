// Riff and Step - pattern editing components (LaneEditor, LaneStrip, NoteRoll, DragMidiButton).
#include "LaneEditor.h"
#include <cmath>

namespace rsui {

namespace {

inline bool isCellLane(int lane) { return lane == rs::Trig || lane == rs::Slide; }
inline bool isRowLane(int lane)  { return lane == rs::Pitch || lane == rs::Octave || lane == rs::Ratchet; }
inline bool isCentreLane(int lane) { return lane == rs::Pitch || lane == rs::Octave; }

inline int sgn(float v) { return v > 0.f ? 1 : (v < 0.f ? -1 : 0); }

inline juce::String pitchName(const rs::Settings& s, int degree)
{
    const int semis = rs::degreeToSemitones(s.scale, degree);
    const int pc = (((s.root + semis) % 12) + 12) % 12;
    return rs::noteName(pc);
}

// Flat dark look shared by the header controls.
struct RsLookAndFeel : public juce::LookAndFeel_V4
{
    RsLookAndFeel()
    {
        setColour(juce::PopupMenu::backgroundColourId, pal::panel);
        setColour(juce::PopupMenu::textColourId, pal::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, pal::violet.withAlpha(0.35f));
        setColour(juce::PopupMenu::highlightedTextColourId, pal::text);
        setColour(juce::ComboBox::textColourId, pal::text);
        setColour(juce::TextButton::textColourOffId, pal::text);
        setColour(juce::TextButton::textColourOnId, pal::bg);
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return uiFont(12.f); }
    juce::Font getPopupMenuFont() override { return uiFont(13.f); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return uiFont(12.f, true); }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        const auto accent = b.findColour(juce::TextButton::buttonOnColourId);
        juce::Colour fill = pal::panelHi;
        if (b.getToggleState()) fill = accent.withAlpha(0.9f);
        else if (down) fill = pal::line;
        else if (hi) fill = pal::panelHi.brighter(0.2f);
        g.setColour(fill);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(b.getToggleState() ? accent : pal::line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont(uiFont(12.f, true));
        g.setColour(b.getToggleState() ? pal::bg : pal::text);
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
    }
    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0.f, 0.f, (float) w, (float) h).reduced(0.5f);
        g.setColour(pal::panelHi);
        g.fillRoundedRectangle(r, 5.f);
        g.setColour(pal::line);
        g.drawRoundedRectangle(r, 5.f, 1.f);
        const float cx = (float) w - 11.f, cy = (float) h * 0.5f;
        juce::Path p;
        p.addTriangle(cx - 3.5f, cy - 2.f, cx + 3.5f, cy - 2.f, cx, cy + 3.f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(p);
    }
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(6, 1, box.getWidth() - 22, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }
};

} // namespace

//==============================================================================
// LaneEditor
//==============================================================================
struct LaneEditor::Impl : private juce::MouseListener
{
    enum class Mode { None, Paint, Handle, LenBox };

    static constexpr int headerH = 58, bottomH = 15, gutterW = 38;

    Impl(LaneEditor& o) : ed(o), proc(o.proc)
    {
        auto setup = [this](juce::Button& b, const juce::String& help)
        {
            b.setLookAndFeel(&lf);
            ed.addAndMakeVisible(b);
            addHelp(&b, b.getButtonText(), help);
        };
        setup(btnLock, "Lock this lane so Dice and Generate leave it untouched.");
        setup(btnDice, "Re-roll this lane only (respects step locks). Undoable.");
        setup(btnRand, "Fill this lane with musically constrained random values.");
        setup(btnClear, "Reset every step of this lane to its default value.");
        setup(btnRotL, "Rotate the lane one step earlier.");
        setup(btnRotR, "Rotate the lane one step later.");
        setup(btnRev, "Reverse the active steps of this lane.");
        setup(btnDbl, "Copy the first half of the lane over the second half.");
        btnLock.setClickingTogglesState(false);

        for (auto* c : { &cmbDir, &cmbSpeed })
        {
            c->setLookAndFeel(&lf);
            ed.addAndMakeVisible(*c);
            c->setJustificationType(juce::Justification::centredLeft);
        }
        for (int i = 0; i < rs::NumDirections; ++i) cmbDir.addItem(rs::directionName(i), i + 1);
        for (int i = 0; i < rs::kNumSpeeds; ++i) cmbSpeed.addItem(rs::laneSpeedName(i), i + 1);
        addHelp(&cmbDir, "Direction", "Playback direction of this lane. Lanes can run in different directions.");
        addHelp(&cmbSpeed, "Speed", "How fast this lane steps relative to the global step. Mix speeds for polyrhythms.");

        cmbDir.onChange = [this]
        {
            if (updating) return;
            auto p = proc.getPattern();
            p.cfg[(size_t) ed.lane].direction = juce::jlimit(0, rs::NumDirections - 1, cmbDir.getSelectedId() - 1);
            proc.setPattern(p, true);
        };
        cmbSpeed.onChange = [this]
        {
            if (updating) return;
            auto p = proc.getPattern();
            p.cfg[(size_t) ed.lane].speed = juce::jlimit(0, rs::kNumSpeeds - 1, cmbSpeed.getSelectedId() - 1);
            proc.setPattern(p, true);
        };

        btnLock.onClick = [this]
        {
            auto p = proc.getPattern();
            p.laneLock[(size_t) ed.lane] = !p.laneLock[(size_t) ed.lane];
            proc.setPattern(p, true);
        };
        btnDice.onClick = [this] { proc.rollLane(ed.lane); };
        btnRand.onClick = [this] { proc.rollLane(ed.lane); };
        btnClear.onClick = [this] { edit([this](rs::Pattern& p) { p.clearLane(ed.lane); }); };
        btnRotL.onClick = [this] { edit([this](rs::Pattern& p) { p.rotateLane(ed.lane, -1); }); };
        btnRotR.onClick = [this] { edit([this](rs::Pattern& p) { p.rotateLane(ed.lane, 1); }); };
        btnRev.onClick = [this] { edit([this](rs::Pattern& p) { p.reverseLane(ed.lane); }); };
        btnDbl.onClick = [this] { edit([this](rs::Pattern& p) { p.doubleLane(ed.lane); }); };

        for (auto& h : helps) h.comp->addMouseListener(this, false);
        refreshControls();
    }

    ~Impl() override
    {
        for (auto& h : helps) h.comp->removeMouseListener(this);
        for (juce::Component* c : { (juce::Component*) &btnLock, (juce::Component*) &btnDice, (juce::Component*) &btnRand,
                                    (juce::Component*) &btnClear, (juce::Component*) &btnRotL, (juce::Component*) &btnRotR,
                                    (juce::Component*) &btnRev, (juce::Component*) &btnDbl, (juce::Component*) &cmbDir,
                                    (juce::Component*) &cmbSpeed })
            c->setLookAndFeel(nullptr);
    }

    template <typename F> void edit(F&& f)
    {
        auto p = proc.getPattern();
        f(p);
        proc.setPattern(p, true);
    }

    struct HelpEntry { juce::Component* comp; juce::String title, body; };
    void addHelp(juce::Component* c, const juce::String& t, const juce::String& b) { helps.push_back({ c, t, b }); }
    void mouseEnter(const juce::MouseEvent& e) override
    {
        if (! ed.onHelp) return;
        for (auto& h : helps)
            if (h.comp == e.eventComponent) { ed.onHelp(h.title, h.body); return; }
    }

    const rs::LaneInfo& info() const { return rs::laneInfo(ed.lane); }

    void refreshControls()
    {
        const auto accent = laneColour(ed.lane);
        auto p = proc.getPattern();
        const auto& cfg = p.cfg[(size_t) ed.lane];
        updating = true;
        cmbDir.setSelectedId(cfg.direction + 1, juce::dontSendNotification);
        cmbSpeed.setSelectedId(cfg.speed + 1, juce::dontSendNotification);
        updating = false;
        btnLock.setToggleState(p.laneLock[(size_t) ed.lane], juce::dontSendNotification);
        for (auto* b : { &btnLock, &btnDice, &btnRand, &btnClear, &btnRotL, &btnRotR, &btnRev, &btnDbl })
            b->setColour(juce::TextButton::buttonOnColourId, accent);
        cmbDir.setColour(juce::ComboBox::arrowColourId, accent);
        cmbSpeed.setColour(juce::ComboBox::arrowColourId, accent);
        cmbDir.repaint();
        cmbSpeed.repaint();
    }

    void layout()
    {
        auto b = ed.getLocalBounds();
        const int row2y = 29, rowH = 24, gap = 5;
        struct Item { juce::Component* c; int w; };
        std::array<Item, 10> items {{ { &cmbDir, 92 }, { &cmbSpeed, 74 }, { &btnLock, 52 }, { &btnDice, 48 }, { &btnRand, 48 },
                                      { &btnClear, 50 }, { &btnRotL, 28 }, { &btnRotR, 28 }, { &btnRev, 42 }, { &btnDbl, 36 } }};
        const int lenW = 82;
        int total = lenW + gap * (int) items.size();
        for (auto& it : items) total += it.w;
        const float scale = juce::jmin(1.f, (float) (b.getWidth() - 12) / (float) total);
        int x = 6;
        lenBox = { x, row2y, juce::roundToInt((float) lenW * scale), rowH };
        x += lenBox.getWidth() + juce::roundToInt((float) gap * scale);
        for (auto& it : items)
        {
            const int w = juce::roundToInt((float) it.w * scale);
            it.c->setBounds(x, row2y, w, rowH);
            x += w + juce::roundToInt((float) gap * scale);
        }
        grid = juce::Rectangle<int>(gutterW, headerH + 2, juce::jmax(32, b.getWidth() - gutterW - 6),
                                    juce::jmax(20, b.getHeight() - headerH - 2 - bottomH));
    }

    float colW() const { return (float) grid.getWidth() / (float) rs::kMaxSteps; }
    int stepAt(float x) const { return juce::jlimit(0, rs::kMaxSteps - 1, (int) std::floor((x - (float) grid.getX()) / colW())); }
    float colX(int i) const { return (float) grid.getX() + (float) i * colW(); }

    int numRows() const { return info().maxV - info().minV + 1; }
    float rowHf() const { return (float) grid.getHeight() / (float) numRows(); }
    float rowTop(int v) const { return (float) grid.getY() + (float) (info().maxV - v) * rowHf(); }
    float yForValue(int v) const
    {
        const auto& li = info();
        return (float) grid.getY() + (1.f - (float) (v - li.minV) / (float) (li.maxV - li.minV)) * (float) grid.getHeight();
    }
    int valueAt(float y) const
    {
        const auto& li = info();
        const float frac = juce::jlimit(0.f, 1.f, 1.f - (y - (float) grid.getY()) / (float) grid.getHeight());
        if (isRowLane(ed.lane))
        {
            const int r = juce::jlimit(0, numRows() - 1, (int) std::floor((1.f - frac) * (float) numRows() - 1e-4f));
            return li.maxV - r;
        }
        return juce::jlimit(li.minV, li.maxV, juce::roundToInt((float) li.minV + frac * (float) (li.maxV - li.minV)));
    }
    int stepInc() const
    {
        switch (ed.lane) { case rs::Length: return 10; case rs::Prob: return 5; default: return 1; }
    }
    float handleX(const rs::Pattern& p) const { return colX(p.cfg[(size_t) ed.lane].length); }

    //---------------------------------------------------------------- painting
    void paint(juce::Graphics& g)
    {
        const int lane = ed.lane;
        const auto& li = info();
        const auto accent = laneColour(lane);
        const auto pat = proc.getPattern();
        const auto s = proc.buildSettings();
        const int len = pat.cfg[(size_t) lane].length;

        g.fillAll(pal::bg);

        // header
        auto head = juce::Rectangle<float>(1.f, 1.f, (float) ed.getWidth() - 2.f, (float) headerH - 4.f);
        g.setColour(pal::panel);
        g.fillRoundedRectangle(head, 7.f);
        g.setColour(pat.laneLock[(size_t) lane] ? pal::red : pal::line);
        g.drawRoundedRectangle(head, 7.f, pat.laneLock[(size_t) lane] ? 1.8f : 1.f);

        g.setColour(accent);
        g.fillRoundedRectangle(8.f, 7.f, 4.f, 16.f, 2.f);
        g.setFont(uiFont(16.f, true));
        g.setColour(pal::text);
        const juce::String name = li.name;
        const int nameW = juce::roundToInt(juce::GlyphArrangement::getStringWidth(uiFont(16.f, true), name)) + 4;
        g.drawText(name, 18, 4, nameW, 22, juce::Justification::centredLeft, false);
        g.setFont(uiFont(11.5f));
        g.setColour(pal::dim);
        g.drawText(juce::String(li.help), 18 + nameW + 8, 4, ed.getWidth() - nameW - 190, 22, juce::Justification::centredLeft, true);
        if (hoverStep >= 0)
        {
            juce::String t = "Step " + juce::String(hoverStep + 1) + ": " + valueText(pat, s, hoverStep);
            g.setColour(accent);
            g.setFont(uiFont(12.f, true));
            g.drawText(t, ed.getWidth() - 170, 4, 160, 22, juce::Justification::centredRight, false);
        }

        // length box
        {
            auto r = lenBox.toFloat();
            g.setColour(pal::panelHi);
            g.fillRoundedRectangle(r, 5.f);
            g.setColour(mode == Mode::LenBox ? accent : pal::line);
            g.drawRoundedRectangle(r.reduced(0.5f), 5.f, 1.f);
            g.setColour(accent);
            g.setFont(uiFont(12.f, true));
            g.drawText("LEN " + juce::String(len), lenBox, juce::Justification::centred, false);
        }

        // grid background
        const float cw = colW();
        auto gridF = grid.toFloat();
        g.setColour(pal::panel);
        g.fillRoundedRectangle(gridF.expanded(1.f), 4.f);

        // row / level guides
        g.setFont(uiFont(9.5f));
        if (lane == rs::Pitch)
        {
            const float rh = rowHf();
            const int labelEvery = juce::jmax(1, (int) std::ceil(11.f / rh));
            const int sz = juce::jmax(1, rs::scaleSize(s.scale));
            for (int d = li.minV; d <= li.maxV; ++d)
            {
                const bool isRoot = (((d % sz) + sz) % sz) == 0;
                const float y = rowTop(d);
                if (isRoot) { g.setColour(accent.withAlpha(0.10f)); g.fillRect(gridF.getX(), y, gridF.getWidth(), rh); }
                else if (((d - li.minV) & 1) == 0) { g.setColour(juce::Colours::white.withAlpha(0.02f)); g.fillRect(gridF.getX(), y, gridF.getWidth(), rh); }
                if (d == 0) { g.setColour(pal::dim.withAlpha(0.5f)); g.fillRect(gridF.getX(), y + rh * 0.5f - 0.5f, gridF.getWidth(), 1.f); }
                if (((d - li.minV) % labelEvery) == 0 || isRoot)
                {
                    g.setColour(isRoot ? pal::text : pal::dim);
                    g.drawText(pitchName(s, d) + " " + juce::String(d), 2, (int) y - 1, gutterW - 4, juce::jmax(10, (int) rh + 2),
                               juce::Justification::centredRight, false);
                }
            }
        }
        else if (lane == rs::Octave)
        {
            const float rh = rowHf();
            for (int v = li.minV; v <= li.maxV; ++v)
            {
                const float y = rowTop(v);
                if (v == 0) { g.setColour(pal::dim.withAlpha(0.12f)); g.fillRect(gridF.getX(), y, gridF.getWidth(), rh); }
                g.setColour(pal::line.withAlpha(0.6f));
                g.fillRect(gridF.getX(), y, gridF.getWidth(), 1.f);
                g.setColour(v == 0 ? pal::text : pal::dim);
                g.drawText((v > 0 ? "+" : "") + juce::String(v), 2, (int) y, gutterW - 4, (int) rh, juce::Justification::centredRight, false);
            }
        }
        else if (lane == rs::Ratchet)
        {
            const float rh = rowHf();
            for (int v = li.minV; v <= li.maxV; ++v)
            {
                const float y = rowTop(v);
                g.setColour(pal::line.withAlpha(0.5f));
                g.fillRect(gridF.getX(), y, gridF.getWidth(), 1.f);
                g.setColour(pal::dim);
                g.drawText(juce::String(v) + "x", 2, (int) y, gutterW - 4, (int) rh, juce::Justification::centredRight, false);
            }
        }
        else if (isCellLane(lane))
        {
            g.setColour(pal::dim);
            if (lane == rs::Trig)
            {
                g.drawText("note", 2, grid.getY() + grid.getHeight() / 5, gutterW - 4, 14, juce::Justification::centredRight, false);
                g.drawText("rest", 2, grid.getBottom() - 14 - grid.getHeight() / 5, gutterW - 4, 14, juce::Justification::centredRight, false);
            }
            else
            {
                g.drawText("slide", 2, grid.getY() + grid.getHeight() / 5, gutterW - 4, 14, juce::Justification::centredRight, false);
            }
        }
        else
        {
            for (int q = 0; q <= 4; ++q)
            {
                const float y = gridF.getBottom() - gridF.getHeight() * (float) q / 4.f;
                g.setColour(pal::line.withAlpha(q == 0 ? 0.f : 0.5f));
                g.fillRect(gridF.getX(), y - (q == 4 ? 0.f : 0.5f), gridF.getWidth(), 1.f);
                const int val = li.minV + juce::roundToInt((float) (li.maxV - li.minV) * (float) q / 4.f);
                g.setColour(pal::dim);
                g.drawText(juce::String(val), 2, (int) y - 6, gutterW - 4, 12, juce::Justification::centredRight, false);
            }
        }

        // beat separators
        for (int i = 0; i <= rs::kMaxSteps; ++i)
        {
            const float x = colX(i);
            const bool grp = (i % 4) == 0;
            g.setColour(grp ? pal::line.brighter(0.55f).withAlpha(i < len ? 0.9f : 0.4f) : pal::line.withAlpha(0.35f));
            g.fillRect(x - 0.5f, gridF.getY(), 1.f, gridF.getHeight());
        }

        // playhead column
        const int pos = proc.lanePlayPos[(size_t) lane].load();
        if (pos >= 0 && pos < rs::kMaxSteps)
        {
            g.setColour(pal::mint.withAlpha(0.13f));
            g.fillRect(colX(pos), gridF.getY(), cw, gridF.getHeight());
            g.setColour(pal::mint);
            g.fillRect(colX(pos), gridF.getBottom() - 2.f, cw, 2.f);
        }

        // values
        for (int i = 0; i < rs::kMaxSteps; ++i)
        {
            const bool active = i < len;
            const float a = active ? 1.f : 0.28f;
            const int v = pat.get(lane, i);
            const float x0 = colX(i) + 1.5f, w = juce::jmax(2.f, cw - 3.f);
            const auto col = (i == pos ? accent.brighter(0.5f) : accent).withAlpha(a);
            if (lane == rs::Trig) drawTrig(g, pat, i, v, x0, w, col, a);
            else if (lane == rs::Slide)
            {
                const float ch = juce::jmin(gridF.getHeight() * 0.5f, 60.f);
                auto cell = juce::Rectangle<float>(x0, gridF.getCentreY() - ch * 0.5f, w, ch);
                g.setColour(v ? col : pal::line.withAlpha(0.35f * a));
                g.fillRoundedRectangle(cell, 4.f);
            }
            else if (isCentreLane(lane))
            {
                const float yt = rowTop(juce::jmax(v, 0)), yb = rowTop(juce::jmin(v, 0)) + rowHf();
                g.setColour(col.withAlpha(a * (lane == rs::Pitch ? 0.85f : 0.8f)));
                g.fillRoundedRectangle(x0, yt, w, juce::jmax(2.f, yb - yt), 2.f);
                if (v != 0) { g.setColour(col); g.fillRect(x0, v > 0 ? yt : yb - 2.f, w, 2.f); }
            }
            else if (lane == rs::Ratchet)
            {
                const float rh = rowHf();
                for (int k = 1; k <= v; ++k)
                {
                    g.setColour(col.withAlpha(a * (0.55f + 0.45f * (float) k / (float) juce::jmax(1, v))));
                    g.fillRoundedRectangle(x0, rowTop(k) + 1.5f, w, juce::jmax(2.f, rh - 3.f), 2.f);
                }
            }
            else
            {
                const float y = yForValue(v);
                juce::ColourGradient gr(col, 0.f, y, col.withMultipliedAlpha(0.45f), 0.f, gridF.getBottom(), false);
                g.setGradientFill(gr);
                g.fillRoundedRectangle(x0, y, w, juce::jmax(2.f, gridF.getBottom() - y), 2.f);
                g.setColour(col);
                g.fillRect(x0, y, w, 2.f);
            }
            // lock tab
            if (pat.stepLock[(size_t) i])
            {
                g.setColour(pal::red.withAlpha(active ? 1.f : 0.5f));
                g.fillRoundedRectangle(colX(i) + 1.f, gridF.getY(), cw - 2.f, 9.f, 2.f);
                g.setColour(pal::bg);
                g.fillEllipse(colX(i) + cw * 0.5f - 1.8f, gridF.getY() + 2.4f, 3.6f, 3.6f);
            }
        }

        // length handle
        {
            const float hx = handleX(pat);
            g.setColour(accent.withAlpha(0.9f));
            g.fillRect(hx - 1.f, gridF.getY(), 2.f, gridF.getHeight());
            g.fillRoundedRectangle(hx - 3.f, gridF.getCentreY() - 14.f, 6.f, 28.f, 3.f);
        }

        // step numbers
        g.setFont(uiFont(9.5f));
        for (int i = 0; i < rs::kMaxSteps; ++i)
        {
            const bool active = i < len;
            g.setColour(i == pos ? pal::mint : ((i % 4) == 0 ? pal::text : pal::dim).withAlpha(active ? 1.f : 0.4f));
            g.drawText(juce::String(i + 1), (int) colX(i), grid.getBottom() + 1, (int) cw + 1, bottomH - 1, juce::Justification::centred, false);
        }
    }

    void drawTrig(juce::Graphics& g, const rs::Pattern& pat, int i, int v, float x0, float w, juce::Colour col, float a)
    {
        const float ch = juce::jmin((float) grid.getHeight() * 0.62f, 90.f);
        const float cy = (float) grid.getCentreY();
        juce::Rectangle<float> cell(x0, cy - ch * 0.5f, w, ch);
        if (v == 0)
        {
            g.setColour(pal::line.withAlpha(0.35f * a));
            g.fillRoundedRectangle(cell.withSizeKeepingCentre(w, 6.f), 3.f);
            return;
        }
        g.setColour(col);
        g.fillRoundedRectangle(cell, 4.f);
        if (v == 2)
        {
            // dotted continuation joining the previous cell
            const float prevEnd = x0 - 3.f;
            g.setColour(col.withMultipliedAlpha(0.8f));
            for (float x = prevEnd; x < x0 + 2.f; x += 4.f) g.fillRect(x, cy - 1.f, 2.f, 2.f);
            g.setColour(pal::bg.withAlpha(0.55f * a));
            g.fillRoundedRectangle(cell.reduced(3.f, ch * 0.3f), 2.f);
            if (i > 0 && pat.get(rs::Trig, i - 1) != 0)
            {
                g.setColour(col.withMultipliedAlpha(0.7f));
                g.fillRect(x0 - 3.f, cy - 1.5f, 3.f, 3.f);
            }
        }
    }

    juce::String valueText(const rs::Pattern& pat, const rs::Settings& s, int step) const
    {
        const int v = pat.get(ed.lane, step);
        switch (ed.lane)
        {
            case rs::Trig:     return v == 0 ? "rest" : (v == 1 ? "note" : "tie");
            case rs::Pitch:    return juce::String(v) + " (" + pitchName(s, v) + ")";
            case rs::Slide:    return v ? "slide" : "off";
            case rs::Length:
            case rs::Prob:     return juce::String(v) + "%";
            case rs::Ratchet:  return juce::String(v) + "x";
            default:           return juce::String(v);
        }
    }

    //---------------------------------------------------------------- mouse
    void commit(const rs::Pattern& p)
    {
        proc.setPattern(p, ! gestureStarted);
        gestureStarted = true;
    }
    void applyStep(int step, int value)
    {
        if (work.get(ed.lane, step) == value) return;
        work.set(ed.lane, step, value);
        commit(work);
    }
    void setLength(int len)
    {
        len = juce::jlimit(1, rs::kMaxSteps, len);
        if (work.cfg[(size_t) ed.lane].length == len) return;
        work.cfg[(size_t) ed.lane].length = len;
        commit(work);
    }

    void onDown(const juce::MouseEvent& e)
    {
        const int lane = ed.lane;
        gestureStarted = false;
        mode = Mode::None;
        const auto pt = e.position;
        work = proc.getPattern();
        if (lenBox.toFloat().contains(pt))
        {
            mode = Mode::LenBox;
            lenStart = work.cfg[(size_t) lane].length;
            ed.repaint();
            return;
        }
        if (! grid.expanded(6, 0).toFloat().contains(pt)) return;
        if (std::abs(pt.x - handleX(work)) <= 6.f) { mode = Mode::Handle; return; }
        if (! grid.toFloat().contains(pt)) return;

        const int step = stepAt(pt.x);
        if (e.mods.isPopupMenu() || e.mods.isShiftDown())
        {
            work.stepLock[(size_t) step] = ! work.stepLock[(size_t) step];
            commit(work);
            return;
        }
        const int cur = work.get(lane, step);
        if (e.mods.isAltDown()) paintValue = info().defV;
        else if (lane == rs::Trig) paintValue = (cur + 1) % 3;
        else if (lane == rs::Slide) paintValue = cur ? 0 : 1;
        else paintValue = valueAt(pt.y);
        mode = Mode::Paint;
        lastStep = step;
        altPaint = e.mods.isAltDown();
        applyStep(step, paintValue);
    }

    void onDrag(const juce::MouseEvent& e)
    {
        const auto pt = e.position;
        if (mode == Mode::LenBox)
        {
            setLength(lenStart - e.getDistanceFromDragStartY() / 5);
            ed.repaint();
        }
        else if (mode == Mode::Handle)
        {
            setLength(juce::roundToInt((pt.x - (float) grid.getX()) / colW()));
        }
        else if (mode == Mode::Paint)
        {
            const int step = stepAt(pt.x);
            const bool bars = ! isCellLane(ed.lane) && ! altPaint;
            if (bars) paintValue = valueAt(pt.y);
            const int a = juce::jmin(step, lastStep), b = juce::jmax(step, lastStep);
            for (int i = a; i <= b; ++i) applyStep(i, paintValue);
            lastStep = step;
        }
    }

    void onUp(const juce::MouseEvent&)
    {
        mode = Mode::None;
        ed.repaint();
    }

    void onWheel(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        const int dir = sgn(w.deltaY);
        if (dir == 0) return;
        auto p = proc.getPattern();
        const int lane = ed.lane;
        if (e.mods.isCtrlDown() || e.mods.isCommandDown() || lenBox.toFloat().contains(e.position))
        {
            p.cfg[(size_t) lane].length = juce::jlimit(1, rs::kMaxSteps, p.cfg[(size_t) lane].length + dir);
            proc.setPattern(p, true);
            return;
        }
        if (grid.toFloat().contains(e.position))
        {
            const int step = stepAt(e.position.x);
            const int before = p.get(lane, step);
            p.set(lane, step, before + dir * stepInc());
            if (p.get(lane, step) != before) proc.setPattern(p, true);
        }
    }

    void onMove(const juce::MouseEvent& e)
    {
        int hs = -1;
        if (grid.toFloat().contains(e.position)) hs = stepAt(e.position.x);
        if (hs != hoverStep) { hoverStep = hs; ed.repaint(); }
        if (! ed.onHelp) return;
        if (hs >= 0) ed.onHelp(info().name, info().help);
        else if (lenBox.toFloat().contains(e.position))
            ed.onHelp("Lane length", "Drag up/down or scroll to set how many steps this lane plays (1-32). Different lengths make polymeter.");
    }

    void tick()
    {
        const int ver = proc.patternVersion.load();
        const int pos = proc.lanePlayPos[(size_t) ed.lane].load();
        const bool playing = proc.hostPlaying.load();
        const bool changed = ver != lastVersion;
        if (changed) { lastVersion = ver; refreshControls(); }
        if (changed || pos != lastPos || playing != lastPlaying) ed.repaint();
        lastPos = pos;
        lastPlaying = playing;
    }

    LaneEditor& ed;
    RiffStepProcessor& proc;
    RsLookAndFeel lf;
    juce::TextButton btnLock { "Lock" }, btnDice { "Dice" }, btnRand { "Rand" }, btnClear { "Clear" },
                     btnRotL { "<" }, btnRotR { ">" }, btnRev { "Rev" }, btnDbl { "x2" };
    juce::ComboBox cmbDir, cmbSpeed;
    juce::Rectangle<int> lenBox, grid;
    std::vector<HelpEntry> helps;
    Mode mode = Mode::None;
    rs::Pattern work;
    bool gestureStarted = false, updating = false, altPaint = false, lastPlaying = false;
    int paintValue = 0, lastStep = 0, lenStart = 16, hoverStep = -1, lastVersion = -1, lastPos = -2;
};

LaneEditor::LaneEditor(RiffStepProcessor& p) : proc(p)
{
    impl = std::make_unique<Impl>(*this);
    startTimerHz(30);
}
LaneEditor::~LaneEditor() { stopTimer(); }

void LaneEditor::setLane(int l)
{
    lane = juce::jlimit(0, rs::NumLanes - 1, l);
    impl->hoverStep = -1;
    impl->refreshControls();
    repaint();
}
void LaneEditor::paint(juce::Graphics& g) { impl->paint(g); }
void LaneEditor::resized() { impl->layout(); }
void LaneEditor::mouseDown(const juce::MouseEvent& e) { impl->onDown(e); }
void LaneEditor::mouseDrag(const juce::MouseEvent& e) { impl->onDrag(e); }
void LaneEditor::mouseUp(const juce::MouseEvent& e) { impl->onUp(e); }
void LaneEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { impl->onWheel(e, w); }
void LaneEditor::mouseMove(const juce::MouseEvent& e) { impl->onMove(e); }
void LaneEditor::timerCallback() { impl->tick(); }

//==============================================================================
// LaneStrip
//==============================================================================
LaneStrip::LaneStrip(RiffStepProcessor& p) : proc(p) { startTimerHz(30); }
LaneStrip::~LaneStrip() { stopTimer(); }

void LaneStrip::timerCallback()
{
    const int key = (proc.patternVersion.load() << 1) | (proc.hostPlaying.load() ? 1 : 0);
    // repaint while playing (playheads move) and once on any change
    if (key != lastVersion || (key & 1))
    {
        lastVersion = key;
        repaint();
    }
}

void LaneStrip::mouseDown(const juce::MouseEvent& e)
{
    const float rowH = (float) getHeight() / (float) rs::NumLanes;
    const int row = juce::jlimit(0, rs::NumLanes - 1, (int) (e.position.y / rowH));
    selected = row;
    repaint();
    if (onSelect) onSelect(row);
}

void LaneStrip::paint(juce::Graphics& g)
{
    g.fillAll(pal::bg);
    const auto pat = proc.getPattern();
    const float rowH = (float) getHeight() / (float) rs::NumLanes;
    const float labelW = 62.f, infoW = 92.f;
    const float W = (float) getWidth();

    for (int lane = 0; lane < rs::NumLanes; ++lane)
    {
        const auto& li = rs::laneInfo(lane);
        const auto accent = laneColour(lane);
        const auto& cfg = pat.cfg[(size_t) lane];
        const float y = (float) lane * rowH;
        auto row = juce::Rectangle<float>(1.f, y + 1.f, W - 2.f, rowH - 2.f);
        const bool sel = lane == selected;
        g.setColour(sel ? pal::panelHi : pal::panel);
        g.fillRoundedRectangle(row, 4.f);
        if (sel) { g.setColour(accent.withAlpha(0.8f)); g.drawRoundedRectangle(row, 4.f, 1.2f); }
        g.setColour(accent);
        g.fillRoundedRectangle(row.getX() + 3.f, row.getY() + 3.f, 4.f, row.getHeight() - 6.f, 2.f);

        g.setFont(uiFont(juce::jmin(12.f, rowH - 8.f), true));
        g.setColour(sel ? pal::text : pal::dim.brighter(0.3f));
        g.drawText(li.shortName, (int) row.getX() + 11, (int) y, (int) labelW - 12, (int) rowH, juce::Justification::centredLeft, false);

        // mini graph
        const float gx = row.getX() + labelW, gw = juce::jmax(10.f, W - labelW - infoW - 6.f);
        const float cw = gw / (float) rs::kMaxSteps;
        const float gy = row.getY() + 2.f, gh = row.getHeight() - 4.f;
        const int pos = proc.lanePlayPos[(size_t) lane].load();
        for (int i = 0; i < rs::kMaxSteps; ++i)
        {
            const bool active = i < cfg.length;
            const float a = active ? 1.f : 0.25f;
            const int v = pat.get(lane, i);
            const float x = gx + (float) i * cw + 0.5f, w = juce::jmax(1.f, cw - 1.f);
            if (i == pos) { g.setColour(pal::mint.withAlpha(0.25f)); g.fillRect(gx + (float) i * cw, gy, cw, gh); }
            g.setColour(accent.withAlpha(a));
            if (isCellLane(lane))
            {
                if (v) g.fillRect(x, gy + gh * 0.25f, w, gh * (lane == rs::Trig && v == 2 ? 0.25f : 0.5f));
                else { g.setColour(pal::line.withAlpha(a)); g.fillRect(x, gy + gh * 0.45f, w, 1.f); }
            }
            else
            {
                const float frac = (float) (v - li.minV) / (float) (li.maxV - li.minV);
                if (isCentreLane(lane))
                {
                    const float c = (float) (0 - li.minV) / (float) (li.maxV - li.minV);
                    const float y0 = gy + gh * (1.f - c), y1 = gy + gh * (1.f - frac);
                    g.fillRect(x, juce::jmin(y0, y1), w, juce::jmax(1.f, std::abs(y1 - y0)));
                }
                else
                {
                    const float h = juce::jmax(1.f, gh * frac);
                    g.fillRect(x, gy + gh - h, w, h);
                }
            }
            if (pat.stepLock[(size_t) i]) { g.setColour(pal::red.withAlpha(a)); g.fillRect(gx + (float) i * cw, gy - 2.f, cw, 1.5f); }
        }
        // length marker
        g.setColour(accent.withAlpha(0.6f));
        g.fillRect(gx + (float) cfg.length * cw - 0.5f, gy, 1.f, gh);

        // info
        g.setFont(uiFont(10.5f));
        g.setColour(pal::dim);
        const juce::String txt = juce::String(cfg.length) + " " + rs::directionName(cfg.direction) + " " + rs::laneSpeedName(cfg.speed);
        g.drawText(txt, (int) (W - infoW - 2.f), (int) y, (int) infoW - 16, (int) rowH, juce::Justification::centredRight, true);
        if (pat.laneLock[(size_t) lane])
        {
            const float lx = W - 14.f, ly = y + rowH * 0.5f;
            g.setColour(pal::red);
            g.fillRoundedRectangle(lx - 4.f, ly - 1.f, 8.f, 6.f, 1.5f);
            juce::Path sh;
            sh.addArc(lx - 3.f, ly - 5.f, 6.f, 8.f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            g.strokePath(sh, juce::PathStrokeType(1.3f));
        }
    }
}

//==============================================================================
// NoteRoll
//==============================================================================
NoteRoll::NoteRoll(RiffStepProcessor& p) : proc(p)
{
    rebuild();
    startTimerHz(30);
}
NoteRoll::~NoteRoll() { stopTimer(); }

namespace {
double settingsSignature(const rs::Settings& s)
{
    uint32_t h = 0x1234u;
    auto mix = [&h](uint32_t v) { h = rs::hash32(h, v, 0x9e37u); };
    mix((uint32_t) s.rate); mix((uint32_t) s.feel); mix((uint32_t) juce::roundToInt(s.swing * 1000.f));
    mix((uint32_t) s.scale); mix((uint32_t) s.root); mix((uint32_t) (s.octaveOffset + 16)); mix((uint32_t) (s.transpose + 128));
    mix((uint32_t) juce::roundToInt(s.chance * 1000.f)); mix((uint32_t) juce::roundToInt(s.gate * 1000.f));
    mix((uint32_t) juce::roundToInt(s.humanizeVel * 1000.f)); mix((uint32_t) juce::roundToInt(s.humanizeTime * 1000.f));
    mix(s.seed); mix((uint32_t) s.ccANumber); mix((uint32_t) s.ccBNumber);
    mix((s.ccAOn ? 1u : 0u) | (s.ccBOn ? 2u : 0u)); mix((uint32_t) s.baseMidi);
    return (double) (h & 0x3fffffffu);
}
} // namespace

void NoteRoll::rebuild()
{
    const auto s = proc.buildSettings();
    const auto p = proc.getPattern();
    const double period = rs::patternPeriodBeats(s, p);
    span = std::ceil(juce::jlimit(4.0, 16.0, period));
    notes.clear();
    ccs.clear();
    rs::generateRange(s, p, 0.0, span, notes, ccs);
}

void NoteRoll::timerCallback()
{
    const int ver = proc.patternVersion.load();
    const double sig = settingsSignature(proc.buildSettings());
    const bool playing = proc.hostPlaying.load();
    const bool sigChanged = std::floor(lastSig) != sig;
    const bool wasPlaying = (lastSig - std::floor(lastSig)) > 0.25;
    if (ver != lastVersion || sigChanged)
    {
        lastVersion = ver;
        rebuild();
        lastSig = sig + (playing ? 0.5 : 0.0);
        repaint();
        return;
    }
    lastSig = sig + (playing ? 0.5 : 0.0);
    if (playing || wasPlaying) repaint();
}

void NoteRoll::paint(juce::Graphics& g)
{
    const auto s = proc.buildSettings();
    auto b = getLocalBounds().toFloat();
    g.setColour(pal::panel);
    g.fillRoundedRectangle(b, 6.f);

    const bool ccOn = s.ccAOn || s.ccBOn;
    const float gutter = 34.f, ccH = ccOn ? 30.f : 0.f;
    auto roll = juce::Rectangle<float>(b.getX() + gutter, b.getY() + 4.f, b.getWidth() - gutter - 4.f,
                                       b.getHeight() - 8.f - (ccOn ? ccH + 4.f : 0.f));
    if (roll.getWidth() < 10.f || roll.getHeight() < 10.f) return;

    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = juce::jmin(lo, n.note); hi = juce::jmax(hi, n.note); }
    if (notes.empty()) { lo = 57; hi = 69; }
    lo = juce::jmax(0, lo - 2);
    hi = juce::jmin(127, hi + 2);
    while (hi - lo < 11) { if (lo > 0) --lo; if (hi - lo < 11 && hi < 127) ++hi; }
    const int rows = hi - lo + 1;
    const float rh = roll.getHeight() / (float) rows;
    auto yOf = [&](int note) { return roll.getBottom() - (float) (note - lo + 1) * rh; };
    auto xOf = [&](double beat) { return roll.getX() + (float) (beat / span) * roll.getWidth(); };

    // rows
    g.setFont(uiFont(juce::jlimit(8.f, 10.f, rh + 1.f)));
    for (int n = lo; n <= hi; ++n)
    {
        const int pc = n % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const float y = yOf(n);
        g.setColour(black ? juce::Colours::black.withAlpha(0.28f) : juce::Colours::white.withAlpha(0.025f));
        g.fillRect(roll.getX(), y, roll.getWidth(), rh);
        if (pc == 0 || rh >= 11.f)
        {
            g.setColour(pc == 0 ? pal::text : pal::dim);
            g.drawText(juce::String(rs::noteName(pc)) + juce::String(n / 12 - 1), 2, (int) y, (int) gutter - 4, juce::jmax(8, (int) rh),
                       juce::Justification::centredRight, false);
        }
    }
    // beat / bar lines
    const int beats = (int) std::lround(span);
    for (int i = 0; i <= beats; ++i)
    {
        const bool bar = (i % 4) == 0;
        g.setColour(bar ? pal::line.brighter(0.7f) : pal::line.withAlpha(0.7f));
        g.fillRect(xOf((double) i) - 0.5f, roll.getY(), 1.f, roll.getHeight());
        if (ccOn) g.fillRect(xOf((double) i) - 0.5f, roll.getBottom() + 4.f, 1.f, ccH);
    }

    const bool playing = proc.hostPlaying.load();
    const double phead = playing ? std::fmod(proc.playBeat.load(), span) : -1.0;

    // slide connectors
    for (size_t i = 0; i + 1 < notes.size(); ++i)
    {
        if (! notes[i].slide) continue;
        const auto& a = notes[i];
        const auto& n = notes[i + 1];
        g.setColour(pal::violet.withAlpha(0.8f));
        const float ya = yOf(a.note) + rh * 0.5f, yb = yOf(n.note) + rh * 0.5f;
        g.drawLine(xOf(juce::jmin(a.start + a.length, span)), ya, xOf(n.start), yb, 1.6f);
    }
    // notes
    for (auto& n : notes)
    {
        const float x0 = xOf(n.start);
        const float x1 = xOf(juce::jmin(n.start + n.length, span));
        const auto col = pal::mint.interpolatedWith(pal::amber, juce::jlimit(0.f, 1.f, (float) n.velocity / 127.f));
        const bool hit = phead >= 0.0 && phead >= n.start && phead < n.start + n.length;
        auto r = juce::Rectangle<float>(x0, yOf(n.note) + 0.5f, juce::jmax(2.f, x1 - x0 - 0.5f), juce::jmax(2.f, rh - 1.f));
        juce::ColourGradient gr(col.brighter(hit ? 0.5f : 0.f), r.getX(), 0.f, col.darker(0.35f), r.getRight(), 0.f, false);
        g.setGradientFill(gr);
        g.fillRoundedRectangle(r, 2.f);
        if (hit) { g.setColour(juce::Colours::white.withAlpha(0.85f)); g.drawRoundedRectangle(r, 2.f, 1.2f); }
    }

    // CC strip
    if (ccOn)
    {
        auto strip = juce::Rectangle<float>(roll.getX(), roll.getBottom() + 4.f, roll.getWidth(), ccH);
        g.setColour(pal::bg.withAlpha(0.5f));
        g.fillRect(strip);
        g.setFont(uiFont(9.f));
        g.setColour(pal::dim);
        g.drawText("CC", 2, (int) strip.getY(), (int) gutter - 4, (int) ccH, juce::Justification::centredRight, false);
        for (int which = 0; which < 2; ++which)
        {
            if (! (which == 0 ? s.ccAOn : s.ccBOn)) continue;
            const int num = which == 0 ? s.ccANumber : s.ccBNumber;
            const auto col = laneColour(which == 0 ? rs::CcA : rs::CcB);
            juce::Path path;
            bool started = false;
            float lastY = 0.f;
            for (auto& c : ccs)
            {
                if (c.cc != num) continue;
                const float x = xOf(c.start), y = strip.getBottom() - (float) c.value / 127.f * (strip.getHeight() - 2.f) - 1.f;
                if (! started) { path.startNewSubPath(strip.getX(), y); started = true; }
                else path.lineTo(x, lastY);
                path.lineTo(x, y);
                lastY = y;
            }
            if (started) { path.lineTo(strip.getRight(), lastY); g.setColour(col); g.strokePath(path, juce::PathStrokeType(1.4f)); }
        }
    }

    // playhead
    if (phead >= 0.0)
    {
        const float x = xOf(phead);
        g.setColour(pal::mint);
        g.fillRect(x - 0.75f, roll.getY(), 1.5f, roll.getHeight() + (ccOn ? ccH + 4.f : 0.f));
    }
}

//==============================================================================
// DragMidiButton
//==============================================================================
void DragMidiButton::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    const bool over = isMouseOver();
    g.setColour(over ? pal::panelHi.brighter(0.2f) : pal::panelHi);
    g.fillRoundedRectangle(r, 6.f);
    g.setColour(over ? pal::amber : pal::line);
    g.drawRoundedRectangle(r, 6.f, 1.f);

    // clip glyph: small document with note head
    const float gh = juce::jmin(r.getHeight() - 8.f, 18.f);
    auto icon = juce::Rectangle<float>(r.getX() + 8.f, r.getCentreY() - gh * 0.5f, gh * 0.78f, gh);
    g.setColour(pal::amber);
    g.drawRoundedRectangle(icon, 2.f, 1.3f);
    g.fillEllipse(icon.getX() + icon.getWidth() * 0.18f, icon.getBottom() - gh * 0.38f, gh * 0.26f, gh * 0.2f);
    g.fillRect(icon.getX() + icon.getWidth() * 0.18f + gh * 0.22f, icon.getY() + gh * 0.22f, 1.4f, gh * 0.46f);
    g.fillRect(icon.getX() + icon.getWidth() * 0.18f + gh * 0.22f, icon.getY() + gh * 0.22f, gh * 0.22f, 1.6f);

    g.setColour(pal::text);
    g.setFont(uiFont(12.f, true));
    g.drawText("Drag MIDI", getLocalBounds().withTrimmedLeft((int) (icon.getRight() + 8.f - r.getX())), juce::Justification::centredLeft, false);
}

void DragMidiButton::mouseDrag(const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4) { dragging = false; return; }
    if (dragging) return;
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this);
    if (container == nullptr) return;
    dragging = true;
    const auto file = proc.createMidiExportFile();
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
}

} // namespace rsui
