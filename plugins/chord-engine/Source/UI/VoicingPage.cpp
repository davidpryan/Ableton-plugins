#include "VoicingPage.h"

namespace ceui {
using namespace juce;

//==============================================================================
void VoiceLeadView::set (std::vector<Column> cols, int sel, int act)
{
    bool same = sel == selected && act == active && cols.size() == columns.size();
    if (same) for (size_t i = 0; i < cols.size(); ++i)
        if (cols[i].notes != columns[i].notes || cols[i].name != columns[i].name) { same = false; break; }
    if (same) return;
    columns = std::move (cols); selected = sel; active = act; repaint();
}

Rectangle<float> VoiceLeadView::plotArea() const { return getLocalBounds().toFloat().withTrimmedBottom (40.f).withTrimmedTop (4.f).reduced (6.f, 4.f); }

void VoiceLeadView::mouseDown (const MouseEvent& e)
{
    if (columns.empty()) return;
    const auto area = getLocalBounds().toFloat().reduced (6.f, 0.f);
    const float cw = area.getWidth() / (float) columns.size();
    const int i = jlimit (0, (int) columns.size() - 1, (int) ((e.position.x - area.getX()) / cw));
    if (onSelect) onSelect (i);
}

void VoiceLeadView::paint (Graphics& g)
{
    g.setColour (pal::bg.withAlpha (0.6f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
    if (columns.empty()) return;

    int lo = 127, hi = 0;
    for (auto& c : columns) for (int n : c.notes) { lo = jmin (lo, n); hi = jmax (hi, n); }
    if (hi < lo) return;
    lo = (lo / 12) * 12; hi = ((hi + 12) / 12) * 12;
    const auto plot = plotArea();
    auto yFor = [&] (int note) { return plot.getBottom() - (float) (note - lo) / (float) jmax (1, hi - lo) * plot.getHeight(); };
    const auto area = getLocalBounds().toFloat().reduced (6.f, 0.f);
    const float cw = area.getWidth() / (float) columns.size();
    auto xFor = [&] (size_t col) { return area.getX() + ((float) col + 0.5f) * cw; };

    // octave grid
    g.setFont (uiFont (9.f));
    for (int n = lo; n <= hi; n += 12)
    {
        const float y = yFor (n);
        g.setColour (pal::line.withAlpha (0.55f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (pal::dim); g.drawText ("C" + String (n / 12 - 2), (int) plot.getX() + 2, (int) y - 11, 24, 10, Justification::left);
    }
    // selected / active column highlight
    for (size_t i = 0; i < columns.size(); ++i)
    {
        const bool sel = (int) i == selected, act = (int) i == active;
        if (sel || act)
        {
            g.setColour ((act ? pal::teal : pal::pink).withAlpha (act ? 0.10f : 0.08f));
            g.fillRoundedRectangle (area.getX() + (float) i * cw + 2.f, 2.f, cw - 4.f, (float) getHeight() - 4.f, 6.f);
        }
    }
    // voice lines + notes
    for (size_t i = 0; i < columns.size(); ++i)
    {
        if (i > 0)
        {
            const auto rep = ce::analyzeVoiceLeading (columns[i - 1].notes, columns[i].notes);
            for (auto& v : rep.voices)
            {
                if (v.from < 0) continue;
                const int d = std::abs (v.to - v.from);
                g.setColour (d == 0 ? pal::dim.withAlpha (0.8f) : d <= 2 ? pal::teal : d <= 5 ? pal::amber : pal::pink);
                g.drawLine (xFor (i - 1), yFor (v.from), xFor (i), yFor (v.to), d == 0 ? 1.2f : 2.2f);
            }
            String txt = "move " + String (rep.totalMotion) + "  held " + String (rep.commonTones);
            const bool bad = rep.parallelFifths || rep.parallelOctaves;
            if (rep.parallelFifths) txt << "  || 5ths";
            if (rep.parallelOctaves) txt << "  || 8ves";
            g.setFont (uiFont (9.5f, bad));
            g.setColour (bad ? pal::pink : pal::dim);
            g.drawText (txt, Rectangle<float> (area.getX() + ((float) i - 0.5f) * cw, (float) getHeight() - 15.f, cw, 12.f).toNearestInt(), Justification::centred);
        }
    }
    for (size_t i = 0; i < columns.size(); ++i)
    {
        const bool sel = (int) i == selected;
        for (size_t k = 0; k < columns[i].notes.size(); ++k)
        {
            const float x = xFor (i), y = yFor (columns[i].notes[k]);
            g.setColour (sel ? pal::pink : pal::teal);
            g.fillEllipse (x - 4.5f, y - 4.5f, 9.f, 9.f);
            g.setColour (pal::bg); g.drawEllipse (x - 4.5f, y - 4.5f, 9.f, 9.f, 1.f);
        }
        g.setColour (pal::text); g.setFont (uiFont (13.f, true));
        g.drawText (columns[i].name, Rectangle<float> (area.getX() + (float) i * cw, (float) getHeight() - 38.f, cw, 16.f).toNearestInt(), Justification::centred);
        g.setColour (pal::dim); g.setFont (uiFont (10.f));
        g.drawText (columns[i].roman, Rectangle<float> (area.getX() + (float) i * cw, (float) getHeight() - 27.f, cw, 12.f).toNearestInt(), Justification::centred);
    }
}

//==============================================================================
VoicingPage::VoicingPage (Ctx& c)
    : Page (c),
      mode (c.apvts, ids::voiceMode, { "Off", "Gospel", "Future bass" }, 3),
      voiceLead (c.apvts, ids::voiceLead, "Smooth voice leading")
{
    for (auto* x : std::initializer_list<Component*> { &secMode, &secReharm, &secView, &secSubs }) addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &mode, &voiceLead, &blurb }) secMode.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &subtleBtn, &mediumBtn, &wildBtn, &reharmNote }) secReharm.addAndMakeVisible (*x);
    secView.addAndMakeVisible (view);
    secSubs.addAndMakeVisible (subsNote);

    for (auto* l : { &blurb, &reharmNote, &subsNote })
    {
        l->setFont (uiFont (11.f)); l->setColour (Label::textColourId, pal::dim);
        l->setMinimumHorizontalScale (1.f); l->setJustificationType (Justification::topLeft); l->setInterceptsMouseClicks (false, false);
    }
    reharmNote.setText ("Swaps chords for related ones (tritone subs, relative minors, secondary dominants...). Locked and Auto chords stay put. Ctrl/Cmd-Z undoes.", dontSendNotification);

    struct Amt { TextButton* b; float amount; };
    for (auto a : { Amt { &subtleBtn, 0.25f }, Amt { &mediumBtn, 0.5f }, Amt { &wildBtn, 1.f } })
        a.b->onClick = [this, amt = a.amount]
        {
            const int n = ctx.proc.reharmonizeProgression (amt);
            reharmNote.setText (n > 0 ? String (n) + (n == 1 ? " chord" : " chords") + " reharmonized. Click again for a new take."
                                      : "Nothing changed (try Medium or Wild, or unlock chords / set them to a fixed type).", dontSendNotification);
        };
    view.onSelect = [this] (int slot) { selected = slot; lastSig = {}; refresh (true); };

    secMode.layout = [this] (Rectangle<int> r)
    {
        mode.setBounds (r.removeFromTop (28).removeFromLeft (300)); r.removeFromTop (4);
        voiceLead.setBounds (r.removeFromTop (22).removeFromLeft (200));
        blurb.setBounds (r);
    };
    secReharm.layout = [this] (Rectangle<int> r)
    {
        auto row = r.removeFromTop (28);
        const int w = 92;
        subtleBtn.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6);
        mediumBtn.setBounds (row.removeFromLeft (w)); row.removeFromLeft (6);
        wildBtn.setBounds (row.removeFromLeft (w));
        r.removeFromTop (4);
        reharmNote.setBounds (r);
    };
    secView.layout = [this] (Rectangle<int> r) { view.setBounds (r); };
    secSubs.layout = [this] (Rectangle<int> r)
    {
        subsNote.setBounds (r.removeFromTop (14)); r.removeFromTop (4);
        const int cols = 3, rows = 3, gap = 6;
        const int bw = (r.getWidth() - gap * (cols - 1)) / cols, bh = jmin (28, (r.getHeight() - gap * (rows - 1)) / rows);
        for (size_t i = 0; i < optionBtns.size(); ++i)
            optionBtns[i]->setBounds (r.getX() + (int) (i % cols) * (bw + gap), r.getY() + (int) (i / cols) * (bh + gap), bw, bh);
    };
    for (int i = 0; i < 9; ++i)
    {
        auto b = std::make_unique<TextButton>();
        b->onClick = [this, i] { applyOption (i); };
        secSubs.addChildComponent (*b);
        optionBtns.push_back (std::move (b));
    }
}

void VoicingPage::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (122);
    secMode.setBounds (top.removeFromLeft (370)); top.removeFromLeft (8);
    secReharm.setBounds (top);
    r.removeFromTop (8);
    secSubs.setBounds (r.removeFromBottom (136));
    r.removeFromBottom (8);
    secView.setBounds (r);
}

void VoicingPage::applyOption (int i)
{
    if (i < 0 || i >= (int) options.size()) return;
    const auto s = ctx.proc.buildSettings();
    const auto& o = options[(size_t) i];
    ctx.proc.setProgSlot (selected, o.rootOffset, o.type, s.prog[(size_t) selected].beats);
    lastSig = {};
}

void VoicingPage::rebuildOptions()
{
    const auto s = ctx.proc.buildSettings();
    selected = jlimit (0, jmax (0, s.progLen - 1), selected);
    const auto& sl = s.prog[(size_t) selected];
    int type = sl.type;
    if (type < 0)
    {
        // "Auto" slot: reharmonize from the chord the scale gives
        const auto cs = ce::chordScale (s.scale);
        int deg = -1; for (int d = 0; d < 7; ++d) if (cs[(size_t) d] == sl.rootOffset % 12) deg = d;
        auto iv = deg >= 0 ? ce::diatonicIntervals (s.scale, deg, s.chordKind) : std::vector<int> { 0, 4, 7 };
        const auto id = ce::identifyIntervals (iv, (s.keyRoot + sl.rootOffset) % 12);
        type = id.found ? id.type : 0;
    }
    const int next = selected + 1 < s.progLen ? s.prog[(size_t) selected + 1].rootOffset : s.prog[0].rootOffset;
    options = ce::reharmonize (sl.rootOffset, type, s.progLen > 1 ? next : -1, ce::scaleIsMinorish (s.scale));
    const bool fl = ce::keyUsesFlats (s.keyRoot, s.scale);
    for (size_t i = 0; i < optionBtns.size(); ++i)
    {
        auto& b = *optionBtns[i];
        if (i < options.size())
        {
            const auto& o = options[i];
            const String chord = String (ce::pcName ((s.keyRoot + o.rootOffset) % 12, fl)) + ce::chordType (o.type).symbol;
            b.setButtonText (chord + "  " + String (o.name));
            b.setTooltip (String (o.name) + ": replace chord " + String (selected + 1) + " with " + chord);
            b.setVisible (true);
        }
        else b.setVisible (false);
    }
    const String curName = String (ce::pcName ((s.keyRoot + sl.rootOffset) % 12, fl)) + ce::chordType (type).symbol;
    subsNote.setText ("Chord " + String (selected + 1) + " is " + curName + ". Click a substitution to apply it (undoable). Click a column above to pick another chord.",
                      dontSendNotification);
}

void VoicingPage::refresh (bool)
{
    const auto s = ctx.proc.buildSettings();
    blurb.setText (ce::voiceModeBlurb (s.voiceMode), dontSendNotification);

    String sig; sig << s.progLen << ":" << s.keyRoot << ":" << s.scale << ":" << s.chordKind << ":" << s.voiceMode << ":" << (int) s.voiceLead << ":" << s.octave << ":" << s.chordOct << ":" << s.spread << ":" << s.inversion << ":" << selected;
    for (int i = 0; i < s.progLen; ++i) sig << "|" << s.prog[(size_t) i].rootOffset << "," << s.prog[(size_t) i].type << "," << s.prog[(size_t) i].inversion;
    if (sig != lastSig)
    {
        lastSig = sig;
        rebuildOptions();
    }
    // columns come from the editor-synced preview engine so the view always matches what would play
    const auto voiced = ctx.preview.voicedProgression();
    std::vector<VoiceLeadView::Column> cols;
    const bool fl = ce::keyUsesFlats (s.keyRoot, s.scale);
    for (size_t i = 0; i < voiced.size(); ++i)
    {
        VoiceLeadView::Column c; c.notes = voiced[i];
        c.name = String (ce::chordNameFromNotes (voiced[i], fl));
        const auto& sl = s.prog[i];
        if (sl.type >= 0) c.roman = String (ce::romanNumeral ((s.keyRoot + sl.rootOffset) % 12, sl.type, s.keyRoot));
        cols.push_back (std::move (c));
    }
    view.set (std::move (cols), selected, ctx.proc.engine.activeSlot.load());
}

} // namespace ceui
