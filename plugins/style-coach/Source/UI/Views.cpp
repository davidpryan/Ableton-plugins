#include "Views.h"

namespace sc::ui
{
Colour severityColour (int s)
{
    switch (s)
    {
        case Tip::Critical:  return bad;
        case Tip::Important: return warn;
        case Tip::Minor:     return Colour (0xffe8d36a);
        default:             return good;
    }
}

juce::Font font (float size, bool bold)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

static Colour scoreColour (double v) { return v >= 80 ? good : v >= 55 ? warn : bad; }

//==============================================================================
LnF::LnF()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panel2);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, edge);
    setColour (juce::ComboBox::arrowColourId, dim);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, mixCol.withAlpha (0.3f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, dim);
    setColour (juce::TextButton::buttonColourId, panel2);
    setColour (juce::TextButton::buttonOnColourId, mixCol.withAlpha (0.35f));
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, mixCol);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, edge);
    setColour (juce::Slider::textBoxBackgroundColourId, bg);
    setColour (juce::Slider::trackColourId, mixCol);
    setColour (juce::Slider::backgroundColourId, panel2);
    setColour (juce::Slider::thumbColourId, text);
    setColour (juce::TooltipWindow::backgroundColourId, panel2);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, edge);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, edge);
    setColour (juce::TextEditor::backgroundColourId, bg);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, edge);
    setColour (juce::TextEditor::focusedOutlineColourId, mixCol.withAlpha (0.6f));
    setColour (juce::TextEditor::highlightColourId, mixCol.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, text);
    setColour (juce::ScrollBar::thumbColourId, edge);
}

void LnF::drawButtonBackground (juce::Graphics& g, juce::Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto base = b.findColour (on ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId);
    if (over) base = base.brighter (0.12f);
    if (down) base = base.brighter (0.2f);
    g.setColour (base);
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? mixCol.withAlpha (0.8f) : edge);
    g.drawRoundedRectangle (r, 5.f, 1.f);
}

void LnF::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.22f);
    g.setColour (b.getToggleState() ? mixCol : panel2.brighter (over ? 0.15f : 0.f));
    g.fillRoundedRectangle (box, 3.f);
    g.setColour (b.getToggleState() ? mixCol.brighter (0.3f) : edge);
    g.drawRoundedRectangle (box, 3.f, 1.f);
    if (b.getToggleState())
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + box.getWidth() * 0.22f, box.getCentreY());
        tick.lineTo (box.getX() + box.getWidth() * 0.43f, box.getBottom() - box.getHeight() * 0.25f);
        tick.lineTo (box.getRight() - box.getWidth() * 0.2f, box.getY() + box.getHeight() * 0.25f);
        g.setColour (bg);
        g.strokePath (tick, juce::PathStrokeType (1.8f));
    }
    g.setColour (text);
    g.setFont (font (13.f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (4), juce::Justification::centredLeft);
}

void LnF::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (box.hasKeyboardFocus (true) ? mixCol.withAlpha (0.6f) : edge);
    g.drawRoundedRectangle (r, 5.f, 1.f);
    juce::Path arrow;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (dim);
    g.fillPath (arrow);
}

void LnF::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (panel2);
    g.fillRoundedRectangle ((float) x, cy - 3, (float) w, 6, 3);
    const float zero = (float) x + (float) w * 0.5f;
    g.setColour (refCol.withAlpha (0.8f));
    g.fillRoundedRectangle (std::min (zero, pos), cy - 3, std::abs (pos - zero), 6, 3);
    g.setColour (text);
    g.fillEllipse (pos - 6, cy - 6, 12, 12);
}

//==============================================================================
void SpectrumView::setData (const Snapshot& m, const Target& t, const Snapshot* r, const juce::String& rn)
{
    mix = m; target = t; hasRef = r != nullptr && r->valid; refName = rn;
    if (hasRef) ref = *r;
    repaint();
}

float SpectrumView::xForBand (float band, juce::Rectangle<float> r) const
{
    return r.getX() + r.getWidth() * (band + 0.5f) / (float) kNumBands;
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    auto r = getLocalBounds().toFloat().reduced (40, 20);
    const int b = (int) std::floor ((e.position.x - r.getX()) / r.getWidth() * kNumBands);
    hover = (b >= 0 && b < kNumBands && mode != Broad) ? b : -1;
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    auto r = getLocalBounds().toFloat().reduced (40, 20);
    r.removeFromBottom (14);
    if (mode == Broad) paintBroad (g, r);
    else paintFine (g, r, mode == Difference);

    if (! mix.valid)
    {
        g.setColour (dim);
        g.setFont (font (14.f));
        g.drawText ("Play your track to see its spectrum", getLocalBounds().removeFromTop (40), juce::Justification::centred);
    }
}

void SpectrumView::paintFine (juce::Graphics& g, juce::Rectangle<float> r, bool diff)
{
    const float lo = diff ? -15.f : -24.f, hi = diff ? 15.f : 21.f;
    auto yFor = [&] (double db) { return juce::jmap ((float) juce::jlimit ((double) lo, (double) hi, db), lo, hi, r.getBottom(), r.getY()); };

    g.setFont (font (11.f));
    for (float db = lo; db <= hi + 0.01f; db += diff ? 5.f : 6.f)
    {
        const float y = yFor (db);
        g.setColour (edge.withAlpha (std::abs (db) < 0.01f ? 0.9f : 0.45f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (r.getX() - 38, y - 7, 34, 14), juce::Justification::centredRight);
    }
    for (int b = 0; b < kNumBands; b += 3)
    {
        g.setColour (dim);
        g.drawText (bandLabel (b), juce::Rectangle<float> (xForBand ((float) b, r) - 20, r.getBottom() + 2, 40, 14), juce::Justification::centred);
    }

    // target range
    juce::Path band, line;
    for (int b = 0; b < kNumBands; ++b)
    {
        const float x = xForBand ((float) b, r);
        const double centre = diff ? 0.0 : target.curve[(size_t) b];
        const float y = yFor (centre + target.tol[(size_t) b]);
        if (b == 0) band.startNewSubPath (x, y); else band.lineTo (x, y);
        if (b == 0) line.startNewSubPath (x, yFor (centre)); else line.lineTo (x, yFor (centre));
    }
    for (int b = kNumBands - 1; b >= 0; --b)
    {
        const double centre = diff ? 0.0 : target.curve[(size_t) b];
        band.lineTo (xForBand ((float) b, r), yFor (centre - target.tol[(size_t) b]));
    }
    band.closeSubPath();
    g.setColour (targetCol.withAlpha (0.16f));
    g.fillPath (band);
    g.setColour (targetCol.withAlpha (0.7f));
    g.strokePath (line, juce::PathStrokeType (1.2f));

    if (! mix.valid) return;

    if (diff)
    {
        const float bw = r.getWidth() / (float) kNumBands * 0.7f;
        for (int b = 0; b < kNumBands; ++b)
        {
            const double d = mix.bands[(size_t) b] - target.curve[(size_t) b];
            const bool out = std::abs (d) > target.tol[(size_t) b];
            const float x = xForBand ((float) b, r), y0 = yFor (0), y1 = yFor (d);
            g.setColour ((out ? (std::abs (d) > target.tol[(size_t) b] + 3 ? bad : warn) : good).withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (x - bw * 0.5f, std::min (y0, y1), bw, std::max (1.f, std::abs (y1 - y0))));
        }
        if (hasRef)
        {
            juce::Path rp;
            for (int b = 0; b < kNumBands; ++b)
            {
                const float x = xForBand ((float) b, r), y = yFor (ref.bands[(size_t) b] - target.curve[(size_t) b]);
                if (b == 0) rp.startNewSubPath (x, y); else rp.lineTo (x, y);
            }
            g.setColour (refCol.withAlpha (0.8f));
            juce::Path dashed; const float dl[] = { 4.f, 3.f };
            juce::PathStrokeType (1.4f).createDashedStroke (dashed, rp, dl, 2);
            g.fillPath (dashed);
        }
    }
    else
    {
        if (hasRef)
        {
            juce::Path rp;
            for (int b = 0; b < kNumBands; ++b)
            {
                const float x = xForBand ((float) b, r), y = yFor (ref.bands[(size_t) b]);
                if (b == 0) rp.startNewSubPath (x, y); else rp.lineTo (x, y);
            }
            juce::Path dashed; const float dl[] = { 5.f, 3.f };
            juce::PathStrokeType (1.6f).createDashedStroke (dashed, rp, dl, 2);
            g.setColour (refCol.withAlpha (0.9f));
            g.fillPath (dashed);
        }
        juce::Path mp;
        for (int b = 0; b < kNumBands; ++b)
        {
            const float x = xForBand ((float) b, r), y = yFor (mix.bands[(size_t) b]);
            if (b == 0) mp.startNewSubPath (x, y); else mp.lineTo (x, y);
        }
        g.setColour (mixCol);
        g.strokePath (mp, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
        for (int b = 0; b < kNumBands; ++b)
        {
            const double d = mix.bands[(size_t) b] - target.curve[(size_t) b];
            if (std::abs (d) <= target.tol[(size_t) b]) continue;
            g.setColour (std::abs (d) > target.tol[(size_t) b] + 3 ? bad : warn);
            g.fillEllipse (xForBand ((float) b, r) - 3.5f, yFor (mix.bands[(size_t) b]) - 3.5f, 7, 7);
        }
    }

    // legend + hover readout
    auto leg = getLocalBounds().toFloat().reduced (48, 6).removeFromTop (14);
    g.setFont (font (11.f));
    auto item = [&] (Colour c, const juce::String& s)
    {
        g.setColour (c); g.fillRect (leg.removeFromLeft (12).withSizeKeepingCentre (12, 3));
        g.setColour (dim); g.drawText (s, leg.removeFromLeft (juce::GlyphArrangement::getStringWidth (font (11.f), s) + 16), juce::Justification::centredLeft);
    };
    item (mixCol, "Your mix");
    item (targetCol, juce::String (target.name));
    if (hasRef) item (refCol, refName.isEmpty() ? juce::String ("Reference") : refName);

    if (hover >= 0)
    {
        const double d = mix.bands[(size_t) hover] - target.curve[(size_t) hover];
        juce::String s = juce::String (bandLabel (hover)) + " Hz: " + (d >= 0 ? "+" : "") + juce::String (d, 1) + " dB vs target (ok within "
                       + juce::String (target.tol[(size_t) hover], 1) + ")";
        if (hasRef) s << ", ref " << (ref.bands[(size_t) hover] - target.curve[(size_t) hover] >= 0 ? "+" : "")
                      << juce::String (ref.bands[(size_t) hover] - target.curve[(size_t) hover], 1);
        g.setColour (text);
        g.drawText (s, getLocalBounds().toFloat().reduced (48, 6).removeFromTop (14), juce::Justification::centredRight);
        const float x = xForBand ((float) hover, r);
        g.setColour (text.withAlpha (0.15f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    }
}

void SpectrumView::paintBroad (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float colW = r.getWidth() / kNumBroad;
    const float lo = -9.f, hi = 9.f;
    auto yFor = [&] (double d) { return juce::jmap ((float) juce::jlimit ((double) lo, (double) hi, d), lo, hi, r.getBottom() - 40, r.getY() + 30); };
    static const char* ranges[] = { "under 150 Hz", "150 - 800 Hz", "800 Hz - 5 kHz", "over 5 kHz" };
    for (int gi = 0; gi < kNumBroad; ++gi)
    {
        auto c = juce::Rectangle<float> (r.getX() + colW * gi, r.getY(), colW, r.getHeight()).reduced (14, 0);
        g.setColour (panel2);
        g.fillRoundedRectangle (c, 6.f);
        g.setColour (text); g.setFont (font (15.f, true));
        g.drawText (broadName (gi), c.removeFromTop (24).translated (0, 4), juce::Justification::centred);
        g.setColour (dim); g.setFont (font (11.f));
        g.drawText (ranges[gi], c.removeFromTop (14).translated (0, 2), juce::Justification::centred);

        // target zone around 0
        const float zx = c.getCentreX() - 34;
        g.setColour (targetCol.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (zx, yFor (target.broadTol), 68, yFor (-target.broadTol) - yFor (target.broadTol)));
        g.setColour (targetCol.withAlpha (0.8f));
        g.drawHorizontalLine ((int) yFor (0), zx, zx + 68);

        if (mix.valid)
        {
            const double d = mix.broad[(size_t) gi] - target.broad[(size_t) gi];
            const bool ok = std::abs (d) <= target.broadTol;
            const auto col = ok ? good : (std::abs (d) > target.broadTol + 3 ? bad : warn);
            const float y0 = yFor (0), y1 = yFor (d);
            g.setColour (col.withAlpha (0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (c.getCentreX() - 14, std::min (y0, y1), 28, std::max (2.f, std::abs (y1 - y0))), 3.f);
            if (hasRef)
            {
                const float yr = yFor (ref.broad[(size_t) gi] - target.broad[(size_t) gi]);
                g.setColour (refCol);
                g.fillRect (juce::Rectangle<float> (c.getCentreX() - 30, yr - 1.5f, 60, 3));
            }
            g.setColour (col); g.setFont (font (20.f, true));
            auto bottom = juce::Rectangle<float> (c.getX(), r.getBottom() - 38, c.getWidth(), 22);
            g.drawText ((d >= 0 ? "+" : "") + juce::String (d, 1) + " dB", bottom, juce::Justification::centred);
            g.setColour (dim); g.setFont (font (11.f));
            const char* verdict = ok ? "on target" : (gi == 0 ? (d > 0 ? "heavy" : "thin") : gi == 1 ? (d > 0 ? "muddy" : "hollow")
                                                     : gi == 2 ? (d > 0 ? "harsh" : "dull") : (d > 0 ? "bright" : "dark"));
            g.drawText (verdict, bottom.translated (0, 20).withHeight (14), juce::Justification::centred);
        }
    }
}

//==============================================================================
void LoudnessView::setData (const Snapshot& s, const std::vector<float>& h, double gl, bool m, const Target& t)
{
    snap = s; hist = h; goal = gl; mastering = m; target = t;
    repaint();
}

void LoudnessView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    auto r = getLocalBounds().reduced (14);
    g.setColour (text); g.setFont (font (14.f, true));
    g.drawText ("Loudness and peaks", r.removeFromTop (20), juce::Justification::centredLeft);
    r.removeFromTop (6);

    auto fmt = [] (double v, int dec = 1) { return v <= -69.0 ? juce::String ("--") : juce::String (v, dec); };
    struct Cell { const char* label; juce::String value; const char* unit; Colour col; const char* hint; };
    const bool tpBad = mastering ? snap.truePeak > -1.0 : snap.samplePeak > -3.0;
    const bool plrBad = snap.plr > 0 && snap.plr < target.plrLo;
    std::vector<Cell> cells = {
        { "Integrated", fmt (snap.integrated), "LUFS", mastering && std::abs (snap.integrated - goal) > 2 && snap.integrated > -69 ? warn : mixCol,
          mastering ? "goal" : "mix: -18 to -14" },
        { "Short-term", fmt (snap.shortTerm), "LUFS", text, "last 3 s" },
        { "Momentary", fmt (snap.momentary), "LUFS", text, "last 0.4 s" },
        { "True peak", fmt (snap.truePeak), "dBTP", tpBad ? bad : good, mastering ? "keep at -1 or lower" : "mix headroom" },
        { "PLR (punch)", snap.integrated > -69 ? juce::String (snap.plr, 1) : juce::String ("--"), "dB", plrBad ? warn : text, "" },
        { "Loudness range", juce::String (snap.lra, 1), "LU", text, "section-to-section" },
    };
    auto grid = r.removeFromTop (128);
    const int cw = grid.getWidth() / 3;
    for (int i = 0; i < (int) cells.size(); ++i)
    {
        auto c = juce::Rectangle<int> (grid.getX() + (i % 3) * cw, grid.getY() + (i / 3) * 64, cw, 64).reduced (4);
        g.setColour (panel2); g.fillRoundedRectangle (c.toFloat(), 6.f);
        auto cc = c.reduced (8, 4);
        g.setColour (dim); g.setFont (font (11.f));
        g.drawText (cells[(size_t) i].label, cc.removeFromTop (14), juce::Justification::centredLeft);
        g.setColour (cells[(size_t) i].col); g.setFont (font (22.f, true));
        auto vr = cc.removeFromTop (26);
        g.drawText (cells[(size_t) i].value, vr, juce::Justification::centredLeft);
        g.setColour (dim); g.setFont (font (11.f));
        g.drawText (cells[(size_t) i].unit, vr, juce::Justification::centredRight);
        juce::String hint = cells[(size_t) i].hint;
        if (i == 0 && mastering) hint = "goal " + juce::String (juce::roundToInt (goal)) + " LUFS";
        if (i == 4) hint = "style: " + juce::String (juce::roundToInt (target.plrLo)) + "-" + juce::String (juce::roundToInt (target.plrHi)) + " dB";
        g.drawText (hint, cc.removeFromTop (12), juce::Justification::centredLeft);
    }

    r.removeFromTop (8);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("Short-term loudness, last 30 s", r.removeFromTop (14), juce::Justification::centredLeft);
    auto gr = r.toFloat().reduced (0, 4);
    g.setColour (panel2); g.fillRoundedRectangle (gr, 6.f);
    gr = gr.reduced (30, 8);
    const float lo = -36, hi = -3;
    auto yFor = [&] (double v) { return juce::jmap ((float) juce::jlimit ((double) lo, (double) hi, v), lo, hi, gr.getBottom(), gr.getY()); };
    for (float v = -33; v <= -6; v += 6)
    {
        g.setColour (edge.withAlpha (0.5f)); g.drawHorizontalLine ((int) yFor (v), gr.getX(), gr.getRight());
        g.setColour (dim); g.drawText (juce::String ((int) v), juce::Rectangle<float> (gr.getX() - 28, yFor (v) - 6, 24, 12), juce::Justification::centredRight);
    }
    if (mastering)
    {
        g.setColour (targetCol.withAlpha (0.8f));
        const float y = yFor (goal);
        const float dl[] = { 4.f, 3.f };
        g.drawDashedLine (juce::Line<float> (gr.getX(), y, gr.getRight(), y), dl, 2, 1.2f);
    }
    if (hist.size() > 1)
    {
        juce::Path p; bool started = false;
        const size_t n = hist.size();
        for (size_t i = 0; i < n; ++i)
        {
            const float x = gr.getRight() - gr.getWidth() * (float) (n - 1 - i) / 299.f;
            if (hist[i] < -69.f) { started = false; continue; }
            const float y = yFor (hist[i]);
            if (! started) { p.startNewSubPath (x, y); started = true; } else p.lineTo (x, y);
        }
        g.setColour (mixCol);
        g.strokePath (p, juce::PathStrokeType (1.8f));
    }
}

//==============================================================================
void WidthView::setData (const Snapshot& s, const Target& t, const Snapshot* r)
{
    snap = s; target = t; hasRef = r != nullptr && r->valid; if (hasRef) ref = *r;
    repaint();
}

void WidthView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    auto r = getLocalBounds().reduced (14);
    g.setColour (text); g.setFont (font (14.f, true));
    g.drawText ("Stereo width", r.removeFromTop (20), juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("share of energy in the sides: 0% mono, 50% very wide, over 50% phase trouble", r.removeFromTop (16), juce::Justification::centredLeft);
    r.removeFromTop (6);

    auto bar = [&] (const juce::String& label, double v, double tLo, double tHi, double refV)
    {
        auto row = r.removeFromTop (40);
        g.setColour (text); g.setFont (font (12.f));
        g.drawText (label, row.removeFromLeft (110), juce::Justification::centredLeft);
        auto val = row.removeFromRight (56);
        auto track = row.toFloat().withSizeKeepingCentre ((float) row.getWidth(), 12.f);
        g.setColour (panel2); g.fillRoundedRectangle (track, 4.f);
        auto xFor = [&] (double p) { return track.getX() + track.getWidth() * (float) juce::jlimit (0.0, 1.0, p / 70.0); };
        g.setColour (targetCol.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (xFor (tLo), track.getY() - 3, std::max (2.f, xFor (tHi) - xFor (tLo)), track.getHeight() + 6));
        if (snap.valid)
        {
            const bool ok = v >= tLo - 3 && v <= tHi + 3;
            g.setColour ((ok ? mixCol : warn).withAlpha (0.9f));
            g.fillRoundedRectangle (track.withWidth (std::max (3.f, xFor (v) - track.getX())), 4.f);
            g.setColour (ok ? text : warn); g.setFont (font (13.f, true));
            g.drawText (juce::String (juce::roundToInt (v)) + "%", val, juce::Justification::centredRight);
        }
        if (refV >= 0)
        {
            g.setColour (refCol);
            g.fillRect (juce::Rectangle<float> (xFor (refV) - 1.5f, track.getY() - 5, 3, track.getHeight() + 10));
        }
    };
    bar ("Overall", snap.widthAll, target.widthLo, target.widthHi, hasRef ? ref.widthAll : -1);
    bar ("Lows < 150 Hz", snap.width[0], 0, target.lowWidthMax, hasRef ? ref.width[0] : -1);
    bar ("Mids", snap.width[1], target.widthLo, target.widthHi + 5, hasRef ? ref.width[1] : -1);
    bar ("Highs > 4 kHz", snap.width[2], target.widthLo, target.widthHi + 10, hasRef ? ref.width[2] : -1);

    r.removeFromTop (10);
    auto corr = [&] (const juce::String& label, double v)
    {
        auto row = r.removeFromTop (36);
        g.setColour (text); g.setFont (font (12.f));
        g.drawText (label, row.removeFromLeft (110), juce::Justification::centredLeft);
        auto val = row.removeFromRight (56);
        auto track = row.toFloat().withSizeKeepingCentre ((float) row.getWidth(), 10.f);
        g.setColour (panel2); g.fillRoundedRectangle (track, 4.f);
        g.setColour (bad.withAlpha (0.25f)); g.fillRect (track.withWidth (track.getWidth() * 0.5f));
        g.setColour (edge); g.drawVerticalLine ((int) track.getCentreX(), track.getY() - 4, track.getBottom() + 4);
        if (snap.valid)
        {
            const float x = track.getX() + track.getWidth() * (float) (0.5 + 0.5 * juce::jlimit (-1.0, 1.0, v));
            g.setColour (v < 0 ? bad : v < 0.3 ? warn : good);
            g.fillEllipse (x - 6, track.getCentreY() - 6, 12, 12);
            g.setFont (font (13.f, true));
            g.drawText (juce::String (v, 2), val, juce::Justification::centredRight);
        }
    };
    corr ("Correlation", snap.correlation);
    corr ("Low-end corr.", snap.lowCorrelation);

    r.removeFromTop (8);
    g.setColour (dim); g.setFont (font (11.f));
    juce::String extra = "Clips: " + juce::String (juce::roundToInt (snap.clipsPerMinute)) + "/min   DC offset: " + juce::String (snap.dcOffset * 100.0, 2) + "%";
    if (hasRef) extra << "   Amber marks: reference";
    g.drawText (extra, r.removeFromTop (16), juce::Justification::centredLeft);
}

//==============================================================================
void ScoreView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    const double vals[] = { scores.tone, scores.loudness, scores.dynamics, scores.width };
    const char* names[] = { "Tone", "Loudness", "Dynamics", "Width" };
    auto top = r.removeFromTop (34);
    g.setColour (text); g.setFont (font (14.f, true));
    g.drawText ("Match", top.removeFromLeft (80), juce::Justification::centredLeft);
    if (isValid)
    {
        const double o = scores.overall();
        g.setColour (scoreColour (o)); g.setFont (font (26.f, true));
        g.drawText (juce::String ((int) std::round (o)), top, juce::Justification::centredRight);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto row = r.removeFromTop (20);
        g.setColour (dim); g.setFont (font (12.f));
        g.drawText (names[i], row.removeFromLeft (70), juce::Justification::centredLeft);
        auto val = row.removeFromRight (34);
        auto track = row.toFloat().withSizeKeepingCentre ((float) row.getWidth(), 7.f);
        g.setColour (panel2); g.fillRoundedRectangle (track, 3.f);
        if (isValid)
        {
            g.setColour (scoreColour (vals[i]));
            g.fillRoundedRectangle (track.withWidth (track.getWidth() * (float) (vals[i] / 100.0)), 3.f);
            g.setColour (text); g.setFont (font (12.f, true));
            g.drawText (juce::String ((int) std::round (vals[i])), val, juce::Justification::centredRight);
        }
    }
}

//==============================================================================
void TipsList::setTips (const std::vector<Tip>& tips, int width)
{
    cards.clear();
    const float w = (float) width - 28.f;
    float total = 4;
    for (auto& t : tips)
    {
        Card c; c.tip = t;
        juce::AttributedString title;
        title.append (juce::String (severityName (t.severity)).toUpperCase() + "  " + juce::String (t.area).toUpperCase() + "\n", font (10.f, true), severityColour (t.severity));
        title.append (juce::String (t.title), font (13.5f, true), text);
        c.title.createLayout (title, w);
        juce::AttributedString body;
        body.append (juce::String (t.why) + "\n", font (12.f), dim);
        if (! t.how.empty())
        {
            body.append ("What to do: ", font (12.f, true), mixCol);
            body.append (juce::String (t.how), font (12.f), text);
        }
        c.body.createLayout (body, w);
        c.height = c.title.getHeight() + c.body.getHeight() + 22.f;
        total += c.height + 6.f;
        cards.push_back (std::move (c));
    }
    setSize (width, (int) std::ceil (total));
    repaint();
}

void TipsList::paint (juce::Graphics& g)
{
    float y = 2;
    for (auto& c : cards)
    {
        auto r = juce::Rectangle<float> (2, y, (float) getWidth() - 4, c.height);
        g.setColour (panel2); g.fillRoundedRectangle (r, 6.f);
        g.setColour (severityColour (c.tip.severity)); g.fillRoundedRectangle (r.withWidth (4), 2.f);
        c.title.draw (g, juce::Rectangle<float> (r.getX() + 12, r.getY() + 7, r.getWidth() - 20, c.title.getHeight()));
        c.body.draw (g, juce::Rectangle<float> (r.getX() + 12, r.getY() + 12 + c.title.getHeight(), r.getWidth() - 20, c.body.getHeight()));
        y += c.height + 6;
    }
}

//==============================================================================
double WaveformView::secAt (float x) const
{
    if (track == nullptr) return 0;
    auto r = getLocalBounds().toFloat().reduced (6);
    return juce::jlimit (0.0, track->lengthSeconds(), (double) ((x - r.getX()) / r.getWidth()) * track->lengthSeconds());
}

void WaveformView::paint (juce::Graphics& g)
{
    g.setColour (panel2);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
    auto r = getLocalBounds().toFloat().reduced (6);
    if (track == nullptr || track->thumbMax.empty())
    {
        g.setColour (dim); g.setFont (font (13.f));
        g.drawText ("Load a reference track (WAV, AIFF, FLAC, MP3, OGG" + juce::String (
                                                                                        #if JUCE_MAC
                                                                                         ", M4A"
                                                                                        #else
                                                                                         ""
                                                                                        #endif
                                                                                        ) + ")", r, juce::Justification::centred);
        return;
    }
    const double len = track->lengthSeconds();
    auto xFor = [&] (double s) { return r.getX() + r.getWidth() * (float) (s / len); };
    if (! region.isEmpty() && (region.getStart() > 0.01 || region.getEnd() < len - 0.01))
    {
        g.setColour (refCol.withAlpha (0.14f));
        g.fillRect (juce::Rectangle<float> (xFor (region.getStart()), r.getY(), xFor (region.getEnd()) - xFor (region.getStart()), r.getHeight()));
        g.setColour (refCol.withAlpha (0.8f));
        g.drawVerticalLine ((int) xFor (region.getStart()), r.getY(), r.getBottom());
        g.drawVerticalLine ((int) xFor (region.getEnd()), r.getY(), r.getBottom());
    }
    const int cols = (int) track->thumbMax.size();
    const float mid = r.getCentreY(), h = r.getHeight() * 0.48f;
    g.setColour (refCol.withAlpha (0.75f));
    for (int px = 0; px < (int) r.getWidth(); ++px)
    {
        const int a = px * cols / (int) r.getWidth(), b = std::max (a + 1, (px + 1) * cols / (int) r.getWidth());
        float lo = 0, hi = 0;
        for (int c = a; c < b && c < cols; ++c) { lo = std::min (lo, track->thumbMin[(size_t) c]); hi = std::max (hi, track->thumbMax[(size_t) c]); }
        g.drawVerticalLine ((int) r.getX() + px, mid - hi * h, mid - lo * h + 1);
    }
    g.setColour (playing ? juce::Colours::white : dim);
    g.drawVerticalLine ((int) xFor (playhead), r.getY(), r.getBottom());
    g.setColour (dim); g.setFont (font (11.f));
    auto t = [] (double s) { return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2); };
    g.drawText (t (playhead) + " / " + t (len), r.removeFromBottom (14), juce::Justification::bottomRight);
}

void WaveformView::mouseDown (const juce::MouseEvent& e) { dragStart = secAt (e.position.x); dragging = false; }

void WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (track == nullptr || e.getDistanceFromDragStart() < 4) return;
    dragging = true;
    const double s = secAt (e.position.x);
    region = { std::min (dragStart, s), std::max (dragStart, s) };
    repaint();
}

void WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (track == nullptr) return;
    if (dragging)
    {
        dragging = false;
        if (region.getLength() > 1.0 && onRegion) onRegion (region.getStart(), region.getEnd());
    }
    else if (onSeek) onSeek (secAt (e.position.x));
}

void WaveformView::mouseDoubleClick (const juce::MouseEvent&)
{
    if (track != nullptr && onRegion) onRegion (0, 0);
}

//==============================================================================
namespace
{
juce::String clockStr (double sec)
{
    const int s = juce::roundToInt (std::max (0.0, sec));
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}
}

void EnergyView::setData (const ArrangementReport& r, const GenreTemplate* t)
{
    rep = r;
    hasTpl = t != nullptr;
    if (t != nullptr) tpl = *t;
    repaint();
}

void EnergyView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    auto r = getLocalBounds().reduced (14);
    g.setColour (text); g.setFont (font (14.f, true));
    auto head = r.removeFromTop (20);
    g.drawText ("Arrangement energy", head, juce::Justification::centredLeft);
    if (rep.valid && rep.match >= 0 && hasTpl)
    {
        g.setColour (rep.match >= 70 ? good : rep.match >= 50 ? warn : bad);
        g.drawText (juce::String (juce::roundToInt (rep.match)) + "% like the " + juce::String (tpl.name) + " template", head, juce::Justification::centredRight);
    }
    r.removeFromTop (6);

    auto area = r.toFloat();
    auto plot = area.withTrimmedLeft (26).withTrimmedBottom (20).withTrimmedTop (4);
    g.setColour (panel2); g.fillRoundedRectangle (plot.expanded (4.f), 6.f);

    if (rep.curve.empty())
    {
        g.setColour (dim); g.setFont (font (13.f));
        g.drawFittedText ("Play your song from the start. The map fills in as it plays (one point per second) and shows where the song builds, drops and rests.",
                          plot.reduced (30).toNearestInt(), juce::Justification::centred, 4);
        return;
    }

    const double total = std::max (1.0, rep.seconds);
    auto xFor = [&] (double sec) { return plot.getX() + (float) (sec / total) * plot.getWidth(); };
    auto yFor = [&] (double e) { return plot.getBottom() - (float) juce::jlimit (0.0, 100.0, e) / 100.f * plot.getHeight(); };

    // sections
    static const Colour lv[3] = { Colour (0xff3b7bd6), Colour (0xffb9a3ff), Colour (0xffff8c5a) };
    if (rep.valid)
        for (auto& s : rep.sections)
        {
            auto sr = juce::Rectangle<float> (xFor (s.start), plot.getY(), xFor (s.end) - xFor (s.start), plot.getHeight());
            g.setColour (lv[s.level].withAlpha (0.10f)); g.fillRect (sr);
            g.setColour (lv[s.level].withAlpha (0.55f)); g.setFont (font (10.5f, true));
            if (sr.getWidth() > 42) g.drawText (juce::String (s.label).toUpperCase(), sr.withHeight (14.f).translated (0, 2), juce::Justification::centred);
            g.setColour (edge); g.drawVerticalLine ((int) sr.getX(), plot.getY(), plot.getBottom());
        }

    for (float e = 0; e <= 100; e += 25)
    {
        g.setColour (edge.withAlpha (0.5f)); g.drawHorizontalLine ((int) yFor (e), plot.getX(), plot.getRight());
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (juce::String ((int) e), juce::Rectangle<float> (plot.getX() - 28, yFor (e) - 6, 22, 12), juce::Justification::centredRight);
    }
    // time axis
    const double step = total > 600 ? 120 : total > 240 ? 60 : total > 90 ? 30 : 10;
    for (double t = 0; t <= total; t += step)
    {
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (clockStr (t), juce::Rectangle<float> (xFor (t) - 20, plot.getBottom() + 4, 40, 12), juce::Justification::centred);
    }

    // template ghost
    if (hasTpl)
    {
        juce::Path tp;
        for (int i = 0; i <= 200; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / 200.f, y = yFor (tpl.at ((double) i / 200.0));
            if (i == 0) tp.startNewSubPath (x, y); else tp.lineTo (x, y);
        }
        g.setColour (targetCol.withAlpha (0.8f));
        const float dl[] = { 5.f, 4.f };
        juce::Path dashed;
        juce::PathStrokeType (1.6f).createDashedStroke (dashed, tp, dl, 2);
        g.fillPath (dashed);
        // template section names along the top
        double all = 0, run = 0;
        for (auto& p : tpl.parts) all += p.length;
        g.setFont (font (9.5f)); g.setColour (targetCol.withAlpha (0.85f));
        for (auto& p : tpl.parts)
        {
            const float x0 = plot.getX() + plot.getWidth() * (float) (run / all), w = plot.getWidth() * (float) (p.length / all);
            run += p.length;
            if (w > 40) g.drawText (p.label, juce::Rectangle<float> (x0, plot.getBottom() - 14.f, w, 12.f), juce::Justification::centred);
        }
    }

    // your curve
    juce::Path line, fill;
    const double hop = rep.seconds / (double) rep.curve.size();
    for (size_t i = 0; i < rep.curve.size(); ++i)
    {
        const float x = xFor (((double) i + 0.5) * hop), y = yFor (rep.curve[i]);
        if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getBottom()); fill.lineTo (x, y); }
        else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (xFor (rep.seconds), plot.getBottom()); fill.closeSubPath();
    g.setColour (mixCol.withAlpha (0.16f)); g.fillPath (fill);
    g.setColour (mixCol); g.strokePath (line, juce::PathStrokeType (2.f, juce::PathStrokeType::curved));

    // peak marker
    if (rep.valid)
    {
        g.setColour (refCol);
        const float px = xFor (rep.peakTime);
        g.fillEllipse (px - 3.5f, yFor (rep.curve[std::min (rep.curve.size() - 1, (size_t) (rep.peakTime / hop))]) - 3.5f, 7.f, 7.f);
    }

    // hover
    if (hoverX >= plot.getX() && hoverX <= plot.getRight())
    {
        const double sec = (hoverX - plot.getX()) / plot.getWidth() * total;
        const size_t idx = std::min (rep.curve.size() - 1, (size_t) (sec / hop));
        g.setColour (text.withAlpha (0.6f)); g.drawVerticalLine ((int) hoverX, plot.getY(), plot.getBottom());
        juce::String msg = clockStr (sec) + "   energy " + juce::String (juce::roundToInt (rep.curve[idx]));
        if (hasTpl) msg << "   template " << juce::String (juce::roundToInt (tpl.at (sec / total))) << " (" << juce::String (tpl.partAt (sec / total)) << ")";
        auto box = juce::Rectangle<float> (230.f + (hasTpl ? 130.f : 0.f), 20.f).withPosition (std::min (hoverX + 8.f, plot.getRight() - 230.f - (hasTpl ? 130.f : 0.f)), plot.getY() + 14.f);
        g.setColour (bg.withAlpha (0.92f)); g.fillRoundedRectangle (box, 4.f);
        g.setColour (text); g.setFont (font (11.5f)); g.drawText (msg, box.reduced (6, 0), juce::Justification::centredLeft);
    }
    if (! rep.valid)
    {
        g.setColour (warn); g.setFont (font (12.f));
        g.drawText ("Keep playing: sections and tips need about 20 seconds.", plot.withHeight (20.f).translated (0, 4), juce::Justification::centred);
    }
}

//==============================================================================
void AlertsView::setData (const AlertEngine& a, double n, bool hasAudio)
{
    st = a.states(); now = n; audio = hasAudio;
    repaint();
}

int AlertsView::rowAt (int y) const
{
    const int top = 58, rowH = 32;
    const int i = (y - top) / rowH;
    return (y >= top && i >= 0 && i < kNumAlerts) ? i : -1;
}

void AlertsView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    auto r = getLocalBounds().reduced (14);
    g.setColour (text); g.setFont (font (14.f, true));
    auto head = r.removeFromTop (20);
    g.drawText ("Mix-mistake alerts", head, juce::Justification::centredLeft);
    int active = 0, seen = 0;
    for (auto& a : st) { active += a.active ? 1 : 0; seen += (a.count > 0 && ! a.active) ? 1 : 0; }
    g.setFont (font (12.f));
    g.setColour (active > 0 ? bad : (seen > 0 ? warn : good));
    g.drawText (! audio ? "Waiting for audio" : active > 0 ? juce::String (active) + " active now" : seen > 0 ? "None now, " + juce::String (seen) + " seen earlier" : "All clear so far",
                head, juce::Justification::centredRight);
    r.removeFromTop (4);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("Checked every second while audio plays. Hover a row for why it matters and how to fix it in Live. Reset clears the history.", r.removeFromTop (28), juce::Justification::centredLeft);

    const int rowH = 32;
    int y = 58;
    for (int k = 0; k < kNumAlerts; ++k, y += rowH)
    {
        const auto& a = st[(size_t) k];
        const auto& info = alertInfo (k);
        auto row = juce::Rectangle<int> (14, y, getWidth() - 28, rowH - 3);
        g.setColour (k == hover ? panel2.brighter (0.1f) : panel2);
        g.fillRoundedRectangle (row.toFloat(), 5.f);
        const Colour c = a.active ? severityColour (info.severity) : (a.count > 0 ? warn.withAlpha (0.8f) : good.withAlpha (0.7f));
        g.setColour (c);
        g.fillEllipse ((float) row.getX() + 10.f, (float) row.getCentreY() - 5.f, 10.f, 10.f);
        auto tr = row.reduced (30, 0);
        g.setColour (a.active || a.count > 0 ? text : dim); g.setFont (font (13.f, a.active));
        g.drawText (info.name, tr.removeFromLeft (230), juce::Justification::centredLeft);
        g.setFont (font (12.f));
        g.setColour (a.active ? c : dim);
        juce::String s;
        if (a.count == 0) s = audio ? "OK" : "";
        else
        {
            s = a.active ? "ACTIVE  " : "";
            s << juce::String (a.detail);
            s << "   (" << a.count << (a.count == 1 ? " time" : " times") << ", last at " << clockStr (a.lastTime) << ")";
        }
        g.drawText (s, tr, juce::Justification::centredLeft);
    }

    if (hover >= 0)
    {
        const auto& info = alertInfo (hover);
        auto box = juce::Rectangle<int> (14, y + 4, getWidth() - 28, getHeight() - y - 14);
        if (box.getHeight() > 30)
        {
            g.setColour (bg.withAlpha (0.6f)); g.fillRoundedRectangle (box.toFloat(), 6.f);
            juce::AttributedString as;
            as.append (juce::String (info.name) + "\n", font (13.f, true), severityColour (info.severity));
            as.append (juce::String (info.why) + "\n", font (12.f), dim);
            as.append ("What to do: ", font (12.f, true), mixCol);
            as.append (juce::String (info.how), font (12.f), text);
            as.draw (g, box.reduced (10, 6).toFloat());
        }
    }
}
}
