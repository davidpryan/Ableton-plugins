#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff10151c), panel (0xff18202b), panel2 (0xff202a38), accent (0xff2ec4b6), good (0xff3ddc84), bad (0xffff5c5c),
                   dim (0xff8b98a8), text (0xffe8eef5), amber (0xffffb347);

juce::Font F (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

juce::Colour statusColour (int s)
{
    switch (s) { case lp::Ok: return good; case lp::Warn: return amber; case lp::Bad: return bad; default: return dim.withAlpha (0.5f); }
}
juce::Colour scoreColour (double s) { return s >= 85 ? good : s >= 65 ? amber : bad; }

float textWidth (const juce::Font& f, const juce::String& t)
{
    juce::GlyphArrangement ga; ga.addLineOfText (f, t, 0.f, 0.f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}
}

// ======================================================================================================
// Melody: a small piano roll. Notes are shaded by how well they carry a stress; the selected line's syllables sit under their notes.
class MelodyView : public juce::Component
{
public:
    explicit MelodyView (PadProcessor& pr) : p (pr) {}

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
        const auto& a = p.analysis();
        auto area = getLocalBounds().reduced (10, 8).toFloat();
        if (a.notes.empty())
        {
            g.setColour (dim); g.setFont (F (14.f));
            g.drawFittedText (p.capturing() ? "Listening... play the melody, or let the clip play once."
                                            : "No melody yet. Press Capture melody and play your tune (or play a MIDI clip once), or pick a preset.",
                              area.toNearestInt(), juce::Justification::centred, 3);
            return;
        }
        const double t0 = a.notes.front().start;
        double t1 = t0; int lo = 127, hi = 0;
        for (auto& n : a.notes) { t1 = std::max (t1, n.start + n.len); lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
        const double span = std::max (1.0, t1 - t0);
        const float labelH = 16.f;
        area.removeFromBottom (labelH);
        const float x0 = area.getX(), w = area.getWidth(), ph = area.getHeight();
        auto X = [&] (double t) { return x0 + (float) ((t - t0) / span) * w; };
        const int range = std::max (7, hi - lo + 1);
        auto Y = [&] (int pitch) { return area.getY() + ph - ((float) (pitch - lo) + 1.f) / (float) range * ph; };
        const float nh = std::min (12.f, ph / (float) range);

        // bar lines
        const int bpb = p.beatsPerBar();
        g.setColour (panel2);
        for (double b = std::floor (t0 / bpb) * bpb; b <= t1; b += bpb) if (b >= t0) g.drawVerticalLine ((int) X (b), area.getY(), area.getBottom());

        const int sel = p.selectedLine;
        const lp::LineReport* rep = (sel >= 0 && sel < (int) a.reports.size()) ? &a.reports[(size_t) sel] : nullptr;
        for (size_t pi = 0; pi < a.phrases.size(); ++pi)
        {
            const auto& ph1 = a.phrases[pi];
            const bool isSel = rep && rep->phrase == (int) pi;
            if (isSel) { g.setColour (accent.withAlpha (0.08f)); g.fillRect (juce::Rectangle<float> (X (ph1.start) - 2.f, area.getY(), X (ph1.end) - X (ph1.start) + 4.f, area.getHeight() + labelH)); }
            const auto strengths = lp::noteStrengths (a.notes, ph1, p.beatsPerBar());
            for (int k = 0; k < ph1.count; ++k)
            {
                const auto& n = a.notes[(size_t) (ph1.first + k)];
                const float xs = X (n.start), xe = std::max (xs + 3.f, X (n.start + n.len) - 1.f);
                const float s = (float) strengths[(size_t) k];
                g.setColour (dim.interpolatedWith (accent, juce::jlimit (0.f, 1.f, s)).withAlpha (isSel ? 1.f : 0.65f));
                g.fillRoundedRectangle (xs, Y (n.pitch), xe - xs, nh, 2.f);
            }
            g.setColour (dim); g.setFont (F (10.f));
            g.drawText ("L" + juce::String ((int) pi + 1), (int) X (ph1.start), (int) area.getY() - 2, 24, 10, juce::Justification::left);
        }
        if (rep)
        {
            g.setFont (F (11.f));
            float lastEnd = -1000.f;
            for (auto& s : rep->syl)
            {
                if (s.note < 0) continue;
                const auto& n = a.notes[(size_t) s.note];
                const float xs = X (n.start);
                const juce::String t (s.text);
                const float tw = textWidth (g.getCurrentFont(), t) + 2.f;
                if (xs < lastEnd) continue;
                g.setColour (statusColour (s.status).withAlpha (1.f));
                g.drawText (t, (int) xs - 1, (int) area.getBottom() + 2, (int) tw + 2, (int) labelH - 2, juce::Justification::left);
                lastEnd = xs + tw;
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto& a = p.analysis();
        if (a.notes.empty()) return;
        const double t0 = a.notes.front().start;
        double t1 = t0; for (auto& n : a.notes) t1 = std::max (t1, n.start + n.len);
        const double t = t0 + (e.position.x - 10.f) / (getWidth() - 20.f) * std::max (1.0, t1 - t0);
        for (size_t i = 0; i < a.phrases.size(); ++i)
            if (t <= a.phrases[i].end + 0.01 && (i + 1 >= a.phrases.size() || t < a.phrases[i + 1].start - 0.01 || true))
            {
                if (i < a.lines.size()) { p.selectedLine = (int) i; p.refreshRhymes(); }
                break;
            }
    }
private:
    PadProcessor& p;
};

// ======================================================================================================
// Fit: one row per lyric line, a chip per syllable.
class FitView : public juce::Component
{
public:
    explicit FitView (PadProcessor& pr) : p (pr) {}

    static constexpr int RowH = 30;
    int scroll = 0;

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
        const auto& a = p.analysis();
        if (a.lines.empty())
        {
            g.setColour (dim); g.setFont (F (14.f));
            g.drawFittedText ("Type or paste lyrics on the left. Each line is matched to a melody phrase in order.", getLocalBounds().reduced (12), juce::Justification::centred, 2);
            return;
        }
        g.saveState(); g.reduceClipRegion (getLocalBounds().reduced (0, 2));
        for (size_t i = 0; i < a.reports.size(); ++i)
        {
            const auto& r = a.reports[i];
            const int y = (int) i * RowH + 4 - scroll;
            if (y + RowH < 0 || y > getHeight()) continue;
            if ((int) i == p.selectedLine) { g.setColour (accent.withAlpha (0.12f)); g.fillRoundedRectangle (4.f, (float) y, (float) getWidth() - 8.f, (float) RowH - 2.f, 5.f); }
            g.setColour (dim); g.setFont (F (12.f, true));
            g.drawText (juce::String (r.rhymeLabel), 10, y, 26, RowH - 2, juce::Justification::centredLeft);
            // chips
            const int left = 38, right = getWidth() - 112;
            const int count = std::max (1, (int) r.syl.size());
            const float cw = juce::jlimit (16.f, 62.f, (float) (right - left) / (float) count);
            g.setFont (F (cw < 28.f ? 10.f : 12.f));
            for (size_t k = 0; k < r.syl.size(); ++k)
            {
                const auto& s = r.syl[k];
                const juce::Rectangle<float> c ((float) left + (float) k * cw, (float) y + 3.f, cw - 2.f, (float) RowH - 8.f);
                const auto col = statusColour (s.status);
                g.setColour (col.withAlpha (s.status == lp::NoNote ? 0.15f : 0.28f)); g.fillRoundedRectangle (c, 4.f);
                g.setColour (col); g.drawRoundedRectangle (c, 4.f, s.stress == '1' ? 1.6f : 0.8f);
                g.setColour (text);
                g.drawFittedText (juce::String (s.text), c.toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
            g.setColour (r.phrase < 0 ? dim : scoreColour (r.score)); g.setFont (F (13.f, true));
            g.drawText (r.phrase < 0 ? juce::String ("no melody") : juce::String (juce::roundToInt (r.score)), getWidth() - 108, y, 42, RowH - 2, juce::Justification::centredRight);
            g.setColour (dim); g.setFont (F (10.f));
            g.drawText (juce::String (r.syllables) + " syl / " + juce::String (r.notes), getWidth() - 60, y, 54, RowH - 2, juce::Justification::centredLeft);
        }
        g.restoreState();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = (e.y - 4 + scroll) / RowH;
        if (i >= 0 && i < (int) p.analysis().lines.size()) { p.selectedLine = i; p.refreshRhymes(); if (onSelect) onSelect (i); }
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int total = (int) p.analysis().lines.size() * RowH + 8;
        scroll = juce::jlimit (0, std::max (0, total - getHeight()), scroll - (int) (w.deltaY * 120.f));
        repaint();
    }
    std::function<void (int)> onSelect;
private:
    PadProcessor& p;
};

// ======================================================================================================
// Rhymes for the selected line's last word (or the typed word), ranked by how well they sing on that phrase.
class RhymeView : public juce::Component
{
public:
    explicit RhymeView (PadProcessor& pr) : p (pr) {}

    void paint (juce::Graphics& g) override
    {
        g.setColour (panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
        chips.clear();
        g.setFont (F (13.f)); g.setColour (dim);
        if (p.rhymeTarget.isEmpty())
        {
            g.drawFittedText ("Click a line, or type a word above, to see rhymes.", getLocalBounds().reduced (12), juce::Justification::centred, 2);
            return;
        }
        if (p.rhymes.empty())
        {
            g.drawFittedText ("No rhymes found for \"" + p.rhymeTarget + "\" in the built-in list. Try \"Everything\" in Rhymes.", getLocalBounds().reduced (12), juce::Justification::centred, 2);
            return;
        }
        int x = 10, y = 8; const int H = 26;
        g.setFont (F (13.f));
        for (size_t i = 0; i < p.rhymes.size(); ++i)
        {
            const auto& h = p.rhymes[i];
            const juce::String t (h.word);
            const int w = (int) textWidth (g.getCurrentFont(), t) + 38;
            if (x + w > getWidth() - 8) { x = 10; y += H + 4; }
            if (y + H > getHeight()) break;
            const juce::Rectangle<int> r (x, y, w, H);
            const auto col = h.kind == 0 ? good : h.kind == 1 ? amber : dim;
            g.setColour (col.withAlpha (0.18f)); g.fillRoundedRectangle (r.toFloat(), 5.f);
            g.setColour (col); g.drawRoundedRectangle (r.toFloat(), 5.f, 1.f);
            g.setColour (text); g.drawText (t, r.getX() + 8, r.getY(), r.getWidth() - 30, H, juce::Justification::centredLeft);
            g.setColour (dim); g.setFont (F (10.f));
            g.drawText (juce::String (h.syl), r.getRight() - 24, r.getY(), 10, H, juce::Justification::centred);
            if (h.lineFit >= 0) { g.setColour (scoreColour (h.lineFit)); g.fillEllipse ((float) r.getRight() - 12.f, (float) r.getCentreY() - 3.f, 6.f, 6.f); }
            g.setFont (F (13.f));
            chips.push_back ({ r, (int) i });
            x += w + 5;
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (auto& c : chips) if (c.r.contains (e.getPosition())) { p.useRhyme (juce::String (p.rhymes[(size_t) c.idx].word)); return; }
    }
private:
    struct Chip { juce::Rectangle<int> r; int idx; };
    std::vector<Chip> chips;
    PadProcessor& p;
};

// ======================================================================================================
PadEditor::PadEditor (PadProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    melodyView = std::make_unique<MelodyView> (proc); fitView = std::make_unique<FitView> (proc); rhymeView = std::make_unique<RhymeView> (proc);
    for (auto* c : std::initializer_list<juce::Component*> { melodyView.get(), fitView.get(), rhymeView.get() }) addAndMakeVisible (*c);
    fitView->onSelect = [this] (int line)
    {
        // move the caret to the start of that line so typing continues there
        const auto& a = proc.analysis();
        if (line < 0 || line >= (int) a.lines.size()) return;
        const auto rows = juce::StringArray::fromLines (lyricBox.getText());
        int pos = 0; for (int r = 0; r < a.lines[(size_t) line].sourceLine && r < rows.size(); ++r) pos += rows[r].length() + 1;
        lyricBox.setCaretPosition (pos); lastCaretLine = a.lines[(size_t) line].sourceLine;
    };

    lyricBox.setMultiLine (true, true); lyricBox.setReturnKeyStartsNewLine (true); lyricBox.setTabKeyUsedAsCharacter (false);
    lyricBox.setScrollbarsShown (true); lyricBox.setFont (F (16.f));
    lyricBox.setColour (juce::TextEditor::backgroundColourId, panel); lyricBox.setColour (juce::TextEditor::textColourId, text);
    lyricBox.setColour (juce::TextEditor::outlineColourId, panel2); lyricBox.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    lyricBox.setColour (juce::CaretComponent::caretColourId, accent);
    lyricBox.setTextToShowWhenEmpty ("Write lyrics here, one line per melody phrase.\nHyphens mark syllables: beau-ti-ful.\nCapitals mark stress: won-DER-ing.", dim);
    lyricBox.onTextChange = [this] { if (! internalEdit) proc.setLyrics (lyricBox.getText()); };
    addAndMakeVisible (lyricBox);

    queryBox.setColour (juce::TextEditor::backgroundColourId, panel); queryBox.setColour (juce::TextEditor::textColourId, text);
    queryBox.setColour (juce::TextEditor::outlineColourId, panel2); queryBox.setFont (F (14.f));
    queryBox.setTextToShowWhenEmpty ("last word of line", dim);
    queryBox.onTextChange = [this] { proc.rhymeQuery = queryBox.getText(); proc.refreshRhymes(); };
    addAndMakeVisible (queryBox);

    captureBtn.setClickingTogglesState (true);
    captureBtn.setColour (juce::TextButton::buttonOnColourId, bad.darker (0.2f));
    captureBtn.setTooltip ("Listens to incoming MIDI. With the host playing, one pass of a looped clip is captured; otherwise it records live.");
    buttonAtts.push_back (std::make_unique<BA> (proc.apvts, "capture", captureBtn));
    clearBtn.onClick = [this] { proc.clearMelody(); };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    for (auto* b : { &captureBtn, &clearBtn, &prev, &next }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (*b); }

    auto& presets = lp::factoryPresets();
    for (size_t i = 0; i < presets.size(); ++i) presetBox.addItem (juce::String (presets[i].category) + "  |  " + presets[i].name, (int) i + 1);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyFactory (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    auto fillCombo = [this] (juce::ComboBox& box, const char* id)
    {
        if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) box.addItemList (pc->choices, 1);
        comboAtts.push_back (std::make_unique<CA> (proc.apvts, id, box)); addAndMakeVisible (box);
    };
    fillCombo (gridBox, "grid"); fillCombo (rhymeBox, "rhyme");
    buttonAtts.push_back (std::make_unique<BA> (proc.apvts, "rank", rankBtn)); rankBtn.setWantsKeyboardFocus (false); addAndMakeVisible (rankBtn);
    for (auto* s : { &bpbSlider, &gapSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 20);
        s->setColour (juce::Slider::trackColourId, accent); s->setColour (juce::Slider::thumbColourId, text); s->setWantsKeyboardFocus (false);
        addAndMakeVisible (*s);
    }
    sliderAtts.push_back (std::make_unique<SA> (proc.apvts, "bpb", bpbSlider));
    sliderAtts.push_back (std::make_unique<SA> (proc.apvts, "gap", gapSlider));
    for (auto* l : { &bpbLabel, &gapLabel, &gridLabel, &rhymeLabel, &queryLabel }) { l->setColour (juce::Label::textColourId, dim); l->setFont (F (13.f)); addAndMakeVisible (*l); }

    setSize (900, 640);
    pullLyrics (false);
    startTimerHz (20);
}

PadEditor::~PadEditor() { stopTimer(); }

void PadEditor::pullLyrics (bool keepCaret)
{
    const int caret = lyricBox.getCaretPosition();
    internalEdit = true;
    lyricBox.setText (proc.lyrics(), false);
    internalEdit = false;
    if (keepCaret) lyricBox.setCaretPosition (juce::jmin (caret, lyricBox.getText().length()));
    lastChange = proc.changeCounter.load();
}

int PadEditor::caretLine() const
{
    const auto t = lyricBox.getText();
    const int pos = juce::jlimit (0, t.length(), lyricBox.getCaretPosition());
    int line = 0; for (int i = 0; i < pos; ++i) if (t[i] == '\n') ++line;
    return line;
}

void PadEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
}

void PadEditor::timerCallback()
{
    proc.syncCapture();
    if (lastChange != proc.changeCounter.load()) pullLyrics (true);
    if (proc.currentPreset != lastPreset) { lastPreset = proc.currentPreset; presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification); }

    // settings that change the analysis
    const int bpb = proc.beatsPerBar(), rm = proc.rhymeMode(); const float gap = (float) proc.phraseGap(); const bool rank = proc.rankByFit();
    if (bpb != lastBpb || rm != lastRhyme || gap != lastGap || rank != lastRank) { lastBpb = bpb; lastRhyme = rm; lastGap = gap; lastRank = rank; proc.markDirty(); }

    // follow the caret
    if (lyricBox.hasKeyboardFocus (true))
    {
        const int cl = caretLine();
        if (cl != lastCaretLine)
        {
            lastCaretLine = cl;
            const auto& a = proc.analysis();
            int idx = -1;
            for (int i = 0; i < (int) a.lines.size(); ++i) if (a.lines[(size_t) i].sourceLine <= cl) idx = i;
            if (idx >= 0 && idx != proc.selectedLine) { proc.selectedLine = idx; proc.refreshRhymes(); }
        }
    }
    proc.analysis();
    clearBtn.setEnabled (! proc.melody().empty());
    captureBtn.setButtonText (proc.capturing() ? "Listening..." : "Capture melody");
    repaint();
}

void PadEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (text); g.setFont (F (22.f, true)); g.drawText ("Lyric Pad", 16, 6, 200, 32, juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (F (11.f)); g.drawText ("rhymes | syllables | stress against your melody", 16, 30, 320, 14, juce::Justification::centredLeft);

    const auto& a = proc.analysis();
    // overall score under the lyrics
    const juce::Rectangle<int> box (16, 556, 296, 60);
    g.setColour (panel); g.fillRoundedRectangle (box.toFloat(), 8.f);
    g.setColour (dim); g.setFont (F (12.f)); g.drawText ("Melody fit", box.getX() + 12, box.getY() + 6, 100, 16, juce::Justification::centredLeft);
    if (a.notes.empty() || a.lines.empty())
    {
        g.setFont (F (13.f)); g.drawFittedText (a.notes.empty() ? "Add a melody to see the fit." : "Add lyrics to see the fit.", box.reduced (12, 22), juce::Justification::centredLeft, 2);
    }
    else
    {
        g.setColour (scoreColour (a.score)); g.setFont (F (28.f, true));
        g.drawText (juce::String (juce::roundToInt (a.score)), box.getX() + 12, box.getY() + 22, 60, 34, juce::Justification::centredLeft);
        int syl = 0, notes = 0, bad = 0;
        for (auto& r : a.reports) { syl += r.syllables; notes += r.notes; for (auto& s : r.syl) if (s.status == lp::Bad) ++bad; }
        g.setColour (dim); g.setFont (F (12.f));
        g.drawFittedText (juce::String ((int) a.lines.size()) + " lines, " + juce::String ((int) a.phrases.size()) + " phrases\n" + juce::String (syl) + " syllables / " + juce::String (notes)
                          + " notes\n" + juce::String (bad) + " stress clashes", box.getX() + 84, box.getY() + 20, box.getWidth() - 92, 38, juce::Justification::centredLeft, 3);
    }
    // selected line issues
    const int sel = proc.selectedLine;
    juce::String msg = "Click a line, or put the cursor in the lyrics, to see its issues and rhymes.";
    if (sel >= 0 && sel < (int) a.reports.size())
    {
        const auto& r = a.reports[(size_t) sel];
        msg = r.issues.empty() ? (r.phrase < 0 ? juce::String ("This line has no melody phrase.") : juce::String ("Line ") + juce::String (sel + 1) + ": syllables and stress fit the melody.")
                               : juce::String ("Line ") + juce::String (sel + 1) + ": " + juce::String (r.issues.front());
    }
    g.setColour (dim); g.setFont (F (13.f));
    g.drawFittedText (msg, 326, 618, 558, 18, juce::Justification::centredLeft, 1);
}

void PadEditor::resized()
{
    presetBox.setBounds (400, 8, 400, 28); prev.setBounds (806, 8, 36, 28); next.setBounds (846, 8, 38, 28);
    const int y = 48;
    captureBtn.setBounds (16, y, 130, 28); clearBtn.setBounds (152, y, 110, 28);
    bpbLabel.setBounds (276, y, 64, 28); bpbSlider.setBounds (338, y, 130, 28);
    gapLabel.setBounds (476, y, 70, 28); gapSlider.setBounds (546, y, 140, 28);
    gridLabel.setBounds (700, y, 60, 28); gridBox.setBounds (762, y, 122, 28);

    lyricBox.setBounds (16, 88, 296, 460);
    melodyView->setBounds (326, 88, 558, 140);
    fitView->setBounds (326, 236, 558, 196);
    rhymeLabel.setBounds (326, 440, 54, 26); rhymeBox.setBounds (380, 440, 150, 26); rankBtn.setBounds (538, 440, 110, 26);
    queryLabel.setBounds (656, 440, 100, 26); queryBox.setBounds (756, 440, 128, 26);
    rhymeView->setBounds (326, 472, 558, 140);
}
