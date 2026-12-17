#include "PluginEditor.h"

using namespace lmui;
using Fnt = juce::Font;

static Fnt font (float h, bool bold = false) { return Fnt (juce::FontOptions (h, bold ? Fnt::bold : Fnt::plain)); }
static juce::String dbText (float db, int dp = 1) { return db <= -119.f ? juce::String ("-inf") : juce::String (db, dp); }

// ============================================================ look and feel
LmLookAndFeel::LmLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, panel2);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, line);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, teal.withAlpha (0.35f));
    setColour (juce::PopupMenu::headerTextColourId, amber);
    setColour (juce::TooltipWindow::backgroundColourId, panel2);
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, line);
    setColour (juce::Label::textColourId, text);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::TextEditor::backgroundColourId, panel2);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, bg);
    setColour (juce::TextButton::buttonColourId, panel2);
}

void LmLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    g.setColour (panel2); g.fillEllipse (c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f);
    juce::Path track; track.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, a0, a1, true);
    g.setColour (line); g.strokePath (track, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // arc starts at the zero position for bipolar-looking parameters (gain) else at the minimum
    juce::Path val; val.addCentredArc (c.x, c.y, r - 2.f, r - 2.f, 0.f, a0, ang, true);
    g.setColour (s.isEnabled() ? teal : dim); g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path p; p.addRoundedRectangle (-1.5f, -r * 0.68f, 3.f, r * 0.34f, 1.5f);
    g.setColour (text); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    if (s.hasKeyboardFocus (false)) { g.setColour (teal.withAlpha (0.5f)); g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.f); }
}

void LmLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (on ? teal.withAlpha (over ? 0.95f : 0.85f) : panel2.brighter (over ? 0.1f : 0.f));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? teal : line); g.drawRoundedRectangle (r, 5.f, 1.f);
    g.setColour (on ? bg : text); g.setFont (font (13.f, true));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, 1);
}

void LmLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
    g.setColour (panel2); g.fillRoundedRectangle (r, 5.f);
    g.setColour (line); g.drawRoundedRectangle (r, 5.f, 1.f);
    juce::Path arrow; const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.f, ay - 2.f, ax + 4.f, ay - 2.f, ax, ay + 3.f);
    g.setColour (box.isEnabled() ? dim : line); g.fillPath (arrow);
}

void LmLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    g.setColour (down || b.getToggleState() ? teal : c.brighter (over ? 0.12f : 0.f));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (line); g.drawRoundedRectangle (r, 5.f, 1.f);
}

// ============================================================ history view
static float dbToY (float db, juce::Rectangle<float> b, float range) { return b.getY() + juce::jlimit (0.f, 1.f, -db / range) * b.getHeight(); }

void HistoryView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    auto plot = b.reduced (36.f, 10.f).withTrimmedRight (-24.f).withTrimmedBottom (4.f);
    const float range = 36.f;
    g.setFont (font (11.f));
    for (int db = 0; db >= -36; db -= 6)
    {
        const float y = dbToY ((float) db, plot, range);
        g.setColour (line.withAlpha (db == 0 ? 0.9f : 0.5f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (dim); g.drawText (juce::String (db), (int) b.getX() + 2, (int) y - 7, 30, 14, juce::Justification::centredRight);
    }
    const int cols = UiData::kCols, pos = proc.ui.histPos.load();
    const float cw = plot.getWidth() / (float) cols;
    juce::Path inP, outP, grP;
    inP.startNewSubPath (plot.getX(), plot.getBottom()); outP.startNewSubPath (plot.getX(), plot.getBottom()); grP.startNewSubPath (plot.getX(), plot.getY());
    for (int i = 0; i < cols; ++i)
    {
        const int idx = ((pos + i) % cols + cols) % cols;
        const float x = plot.getX() + (float) i * cw;
        inP.lineTo (x, dbToY (proc.ui.hIn[(size_t) idx].load(), plot, range));
        outP.lineTo (x, dbToY (proc.ui.hOut[(size_t) idx].load(), plot, range));
        grP.lineTo (x, plot.getY() + juce::jlimit (0.f, 1.f, -proc.ui.hGr[(size_t) idx].load() / range) * plot.getHeight());
    }
    inP.lineTo (plot.getRight(), plot.getBottom()); inP.closeSubPath();
    outP.lineTo (plot.getRight(), plot.getBottom()); outP.closeSubPath();
    grP.lineTo (plot.getRight(), plot.getY()); grP.closeSubPath();
    g.saveState(); g.reduceClipRegion (plot.toNearestInt());
    g.setColour (juce::Colour (0xff59626f).withAlpha (0.55f)); g.fillPath (inP);
    g.setColour (teal.withAlpha (0.55f)); g.fillPath (outP);
    g.setColour (red.withAlpha (0.75f)); g.fillPath (grP);
    const float cy = dbToY (proc.apvts.getRawParameterValue ("ceiling")->load(), plot, range);
    g.setColour (amber); const float dash[] = { 5.f, 4.f }; g.drawDashedLine (juce::Line<float> (plot.getX(), cy, plot.getRight(), cy), dash, 2, 1.2f);
    g.restoreState();
    g.setColour (amber); g.setFont (font (11.f, true));
    g.drawText ("Ceiling " + juce::String (proc.apvts.getRawParameterValue ("ceiling")->load(), 1) + " dBTP", (int) plot.getX() + 6, (int) cy - 15, 130, 13, juce::Justification::left);
    g.setColour (text); g.setFont (font (13.f, true));
    g.drawText ("GR " + dbText (proc.ui.grNow.load()) + " dB", (int) plot.getRight() - 120, (int) plot.getY() + 4, 116, 16, juce::Justification::right);
    g.setColour (dim); g.setFont (font (11.f));
    g.drawText ("input", (int) plot.getX() + 6, (int) plot.getBottom() - 16, 60, 13, juce::Justification::left);
    g.setColour (teal); g.drawText ("output", (int) plot.getX() + 52, (int) plot.getBottom() - 16, 60, 13, juce::Justification::left);
    g.setColour (red); g.drawText ("gain reduction", (int) plot.getX() + 106, (int) plot.getBottom() - 16, 100, 13, juce::Justification::left);
}

// ============================================================ level meters
void LevelMeterView::tick()
{
    const float in[2] = { proc.ui.inPeak[0].load(), proc.ui.inPeak[1].load() }, out[2] = { proc.ui.outPeak[0].load(), proc.ui.outPeak[1].load() };
    const float now[4] = { lm::linToDb (in[0]), lm::linToDb (in[1]), lm::linToDb (out[0]), lm::linToDb (out[1]) };
    for (int i = 0; i < 4; ++i)
    {
        lvl[i] = now[i] > lvl[i] ? now[i] : lvl[i] - 1.2f;
        lvl[i] = juce::jmax (lvl[i], -120.f);
        if (now[i] >= hold[i]) { hold[i] = now[i]; holdAge[i] = 0; }
        else if (++holdAge[i] > 60) hold[i] = juce::jmax (-120.f, hold[i] - 0.8f);
    }
    const float g = proc.ui.grNow.load();
    gr = g < gr ? g : gr + 0.8f; gr = juce::jmin (0.f, gr);
    grMaxHold = juce::jmin (grMaxHold, proc.ui.grMax.load());
    repaint();
}

void LevelMeterView::mouseDown (const juce::MouseEvent&)
{
    for (int i = 0; i < 4; ++i) hold[i] = -120.f;
    grMaxHold = 0.f; proc.resetMeters();
}

void LevelMeterView::bar (juce::Graphics& g, juce::Rectangle<float> r, float db, float hld) const
{
    g.setColour (bg); g.fillRoundedRectangle (r, 3.f);
    const float range = 48.f;
    const float h = juce::jlimit (0.f, 1.f, (db + range) / range) * r.getHeight();
    juce::ColourGradient grad (red, r.getX(), r.getY(), green, r.getX(), r.getBottom(), false);
    grad.addColour (0.12, amber); grad.addColour (0.3, green);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 3.f);
    const float hy = r.getBottom() - juce::jlimit (0.f, 1.f, (hld + range) / range) * r.getHeight();
    g.setColour (text); g.fillRect (r.getX(), hy, r.getWidth(), 2.f);
}

void LevelMeterView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    const float top = 44.f, bottom = b.getHeight() - 22.f;
    const float x0 = 38.f, bw = 22.f, gap = 6.f;
    g.setFont (font (11.f)); g.setColour (dim);
    for (int db : { 0, -6, -12, -18, -24, -36, -48 })
    {
        const float y = top + (1.f - (float) (db + 48) / 48.f) * (bottom - top);
        g.drawText (juce::String (db), 2, (int) y - 6, 30, 12, juce::Justification::centredRight);
        g.setColour (line.withAlpha (0.4f)); g.drawHorizontalLine ((int) y, x0 - 4.f, b.getWidth() - 8.f); g.setColour (dim);
    }
    const char* names[3] = { "IN", "GR", "OUT" };
    const float xs[3] = { x0, x0 + 2 * bw + gap + 22.f, x0 + 2 * bw + gap + 22.f + bw + 28.f };
    for (int k = 0; k < 3; ++k) { g.setColour (text); g.setFont (font (12.f, true)); g.drawText (names[k], (int) xs[k], 4, (int) (2 * bw + gap), 14, juce::Justification::centred); }
    // inputs
    for (int c = 0; c < 2; ++c)
    {
        bar (g, { xs[0] + (float) c * (bw + gap), top, bw, bottom - top }, lvl[c], hold[c]);
        g.setColour (hold[c] > -0.1f ? red : dim); g.setFont (font (10.f));
        g.drawText (dbText (hold[c]), (int) (xs[0] + (float) c * (bw + gap)) - 4, 22, (int) bw + 8, 12, juce::Justification::centred);
    }
    // gain reduction (hangs from the top)
    {
        juce::Rectangle<float> r (xs[1], top, bw, bottom - top);
        g.setColour (bg); g.fillRoundedRectangle (r, 3.f);
        const float h = juce::jlimit (0.f, 1.f, -gr / 24.f) * r.getHeight();
        g.setColour (red); g.fillRoundedRectangle (r.withHeight (h), 3.f);
        const float hy = r.getY() + juce::jlimit (0.f, 1.f, -grMaxHold / 24.f) * r.getHeight();
        g.setColour (text); g.fillRect (r.getX(), hy, r.getWidth(), 2.f);
        g.setColour (dim); g.setFont (font (10.f));
        g.drawText (dbText (grMaxHold), (int) xs[1] - 8, 22, (int) bw + 16, 12, juce::Justification::centred);
        g.drawText ("24", (int) xs[1] + (int) bw + 1, (int) bottom - 10, 14, 10, juce::Justification::left);
    }
    for (int c = 0; c < 2; ++c)
    {
        bar (g, { xs[2] + (float) c * (bw + gap), top, bw, bottom - top }, lvl[2 + c], hold[2 + c]);
        g.setColour (hold[2 + c] > proc.apvts.getRawParameterValue ("ceiling")->load() + 0.05f ? red : dim); g.setFont (font (10.f));
        g.drawText (dbText (hold[2 + c]), (int) (xs[2] + (float) c * (bw + gap)) - 4, 22, (int) bw + 8, 12, juce::Justification::centred);
    }
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("click to reset peaks", 0, (int) b.getHeight() - 16, (int) b.getWidth(), 12, juce::Justification::centred);
}

// ============================================================ mix check panels
void PanelsView::paint (juce::Graphics& g)
{
    const auto m = proc.measurements();
    const auto& tg = lm::targets()[(size_t) proc.targetIndex()];
    const auto ps = lm::evaluateMix (m, proc.targetLufs(), proc.targetTp(), proc.targetMaxLra(), tg.maxLra > 0.f);
    const float gap = 8.f, w = (getWidth() - 4.f * gap) / 5.f;
    for (int i = 0; i < 5; ++i)
    {
        auto r = juce::Rectangle<float> ((float) i * (w + gap), 0.f, w, (float) getHeight());
        const auto& p = ps[(size_t) i];
        const auto col = statusColour (p.status);
        g.setColour (panel); g.fillRoundedRectangle (r, 8.f);
        g.setColour (col); g.fillRoundedRectangle (r.withHeight (4.f).reduced (6.f, 0.f), 2.f);
        auto in = r.reduced (12.f, 10.f);
        g.setColour (text); g.setFont (font (14.f, true));
        g.drawText (p.title, in.removeFromTop (18.f).toNearestInt(), juce::Justification::left);
        const char* label = p.status == lm::Status::Pass ? "PASS" : p.status == lm::Status::Warn ? "CHECK" : p.status == lm::Status::Fail ? "FIX" : "WAITING";
        g.setColour (col); g.setFont (font (11.f, true));
        g.drawText (label, r.toNearestInt().reduced (12, 10).removeFromTop (18), juce::Justification::right);
        g.setColour (text); g.setFont (font (21.f, true));
        g.drawText (p.value.empty() ? juce::String ("--") : juce::String (p.value), in.removeFromTop (30.f).toNearestInt(), juce::Justification::left);
        g.setColour (dim); g.setFont (font (11.5f));
        g.drawFittedText (p.detail, in.removeFromTop (30.f).toNearestInt(), juce::Justification::topLeft, 2, 1.f);
        g.setColour (text.withAlpha (0.88f)); g.setFont (font (12.f));
        g.drawFittedText (p.tip, in.toNearestInt(), juce::Justification::topLeft, 7, 1.f);
    }
}

// ============================================================ loudness history
void LoudHistoryView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    auto plot = b.reduced (34.f, 22.f).withTrimmedTop (-4.f);
    const float lo = -50.f, hi = 0.f;
    auto yOf = [&] (float db) { return plot.getBottom() - juce::jlimit (0.f, 1.f, (db - lo) / (hi - lo)) * plot.getHeight(); };
    g.setFont (font (10.f));
    for (int db = 0; db >= -50; db -= 10)
    {
        g.setColour (line.withAlpha (0.5f)); g.drawHorizontalLine ((int) yOf ((float) db), plot.getX(), plot.getRight());
        g.setColour (dim); g.drawText (juce::String (db), 0, (int) yOf ((float) db) - 6, 30, 12, juce::Justification::centredRight);
    }
    static const int mins[4] = { 1, 5, 15, 60 };
    const int total = proc.ui.loudPos.load(), want = mins[minutesIdx] * 60;
    const int have = juce::jmin (total, UiData::kLoudCols);
    const int cols = juce::jmin (want, have);
    const float cw = plot.getWidth() / (float) want;
    // target line
    const float tgt = proc.targetLufs();
    g.setColour (amber); const float dash[] = { 5.f, 4.f }; g.drawDashedLine (juce::Line<float> (plot.getX(), yOf (tgt), plot.getRight(), yOf (tgt)), dash, 2, 1.2f);
    g.setFont (font (10.f, true)); g.drawText ("target " + juce::String (tgt, 1), (int) plot.getRight() - 90, (int) yOf (tgt) - 13, 88, 12, juce::Justification::right);
    if (cols > 1)
    {
        juce::Path mom, sh; bool momStarted = false, shStarted = false;
        for (int i = 0; i < cols; ++i)
        {
            const int idx = ((total - cols + i) % UiData::kLoudCols + UiData::kLoudCols) % UiData::kLoudCols;
            const float x = plot.getRight() - (float) (cols - i) * cw;
            const float m = proc.ui.lMom[(size_t) idx].load(), s = proc.ui.lShort[(size_t) idx].load();
            if (m > -119.f) { if (! momStarted) { mom.startNewSubPath (x, yOf (m)); momStarted = true; } else mom.lineTo (x, yOf (m)); }
            if (s > -119.f) { if (! shStarted) { sh.startNewSubPath (x, yOf (s)); shStarted = true; } else sh.lineTo (x, yOf (s)); }
            const float tp = proc.ui.lTp[(size_t) idx].load();
            if (tp > proc.targetTp()) { g.setColour (red); g.fillEllipse (x - 1.5f, yOf (tp) - 1.5f, 3.f, 3.f); }
        }
        g.setColour (dim.brighter (0.2f)); g.strokePath (mom, juce::PathStrokeType (1.f));
        g.setColour (teal); g.strokePath (sh, juce::PathStrokeType (2.f));
    }
    g.setColour (text); g.setFont (font (12.f, true));
    g.drawText ("Loudness history  (" + juce::String (mins[minutesIdx]) + " min, click to change)", 10, 3, 330, 16, juce::Justification::left);
    g.setFont (font (10.f)); g.setColour (dim); g.drawText ("momentary", (int) plot.getX() + 4, (int) plot.getBottom() + 3, 70, 12, juce::Justification::left);
    g.setColour (teal); g.drawText ("short-term", (int) plot.getX() + 74, (int) plot.getBottom() + 3, 70, 12, juce::Justification::left);
    g.setColour (red); g.drawText ("peaks over limit", (int) plot.getX() + 146, (int) plot.getBottom() + 3, 100, 12, juce::Justification::left);
}

// ============================================================ goniometer + correlation
void GonioView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    g.setColour (text); g.setFont (font (12.f, true)); g.drawText ("Stereo field", 10, 3, 120, 16, juce::Justification::left);
    auto area = b.reduced (10.f).withTrimmedTop (14.f).withTrimmedBottom (34.f);
    const float rad = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    g.setColour (line); g.drawEllipse (c.x - rad, c.y - rad, 2 * rad, 2 * rad, 1.f);
    g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 0.7f); g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 0.7f);
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("L", (int) (c.x - rad) - 2, (int) (c.y - rad) - 2, 12, 12, juce::Justification::left);
    g.drawText ("R", (int) (c.x + rad) - 10, (int) (c.y - rad) - 2, 12, 12, juce::Justification::right);
    const int pos = proc.ui.gonioPos.load(), K = lm::StereoMeter::kGonio;
    for (int i = 0; i < K; ++i)
    {
        const int idx = ((pos - 1 - i) % K + K) % K;
        const float m = proc.ui.gonio[(size_t) (2 * idx)].load(), s = proc.ui.gonio[(size_t) (2 * idx + 1)].load();
        const float px = c.x + juce::jlimit (-1.f, 1.f, s) * rad * 0.95f, py = c.y - juce::jlimit (-1.f, 1.f, m) * rad * 0.95f;
        g.setColour (teal.withAlpha (juce::jmax (0.05f, 0.8f * (1.f - (float) i / (float) K))));
        g.fillRect (px - 1.f, py - 1.f, 2.f, 2.f);
    }
    // correlation bar
    auto cb = juce::Rectangle<float> (b.getX() + 14.f, b.getBottom() - 26.f, b.getWidth() - 28.f, 8.f);
    g.setColour (bg); g.fillRoundedRectangle (cb, 4.f);
    g.setColour (red.withAlpha (0.6f)); g.fillRect (cb.withWidth (cb.getWidth() * 0.5f).withTrimmedRight (cb.getWidth() * 0.25f).translated (0.f, 0.f).withTrimmedLeft (0.f));
    const float corr = proc.ui.corr.load();
    const float nx = cb.getX() + (corr * 0.5f + 0.5f) * cb.getWidth();
    g.setColour (text); g.fillRect (nx - 1.5f, cb.getY() - 3.f, 3.f, cb.getHeight() + 6.f);
    g.setColour (dim); g.setFont (font (10.f));
    g.drawText ("-1", (int) cb.getX() - 4, (int) cb.getBottom() + 2, 20, 11, juce::Justification::left);
    g.drawText ("+1", (int) cb.getRight() - 16, (int) cb.getBottom() + 2, 20, 11, juce::Justification::right);
    g.setColour (text); g.drawText ("corr " + juce::String (corr, 2) + "   width " + juce::String (juce::roundToInt (proc.ui.width.load())) + "%", (int) cb.getX() + 16, (int) cb.getBottom() + 2, (int) cb.getWidth() - 32, 11, juce::Justification::centred);
}

// ============================================================ spectrum
void SpectrumView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    auto plot = b.reduced (30.f, 22.f).withTrimmedTop (-4.f);
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const float fmin = 20.f, fmax = juce::jmin (20000.f, (float) sr * 0.5f);
    const float lo = -90.f, hi = 6.f;
    auto xOf = [&] (float f) { return plot.getX() + std::log (f / fmin) / std::log (fmax / fmin) * plot.getWidth(); };
    auto yOf = [&] (float db) { return plot.getBottom() - juce::jlimit (0.f, 1.f, (db - lo) / (hi - lo)) * plot.getHeight(); };
    g.setFont (font (10.f));
    for (int db = 0; db >= -80; db -= 20) { g.setColour (line.withAlpha (0.5f)); g.drawHorizontalLine ((int) yOf ((float) db), plot.getX(), plot.getRight()); g.setColour (dim); g.drawText (juce::String (db), 0, (int) yOf ((float) db) - 6, 26, 12, juce::Justification::centredRight); }
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        if (f > fmax) continue;
        g.setColour (line.withAlpha (0.5f)); g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.f ? juce::String ((int) (f / 1000.f)) + "k" : juce::String ((int) f), (int) xOf (f) - 14, (int) plot.getBottom() + 3, 28, 12, juce::Justification::centred);
    }
    const float binHz = (float) sr / (float) lm::Spectrum::kFft;
    auto level = [&] (const std::array<std::atomic<float>, UiData::kSpec>& a, int px)
    {
        const float f0 = fmin * std::pow (fmax / fmin, (float) px / plot.getWidth()), f1 = fmin * std::pow (fmax / fmin, (float) (px + 1) / plot.getWidth());
        const int k0 = juce::jlimit (1, UiData::kSpec - 1, (int) std::floor (f0 / binHz)), k1 = juce::jlimit (k0, UiData::kSpec - 1, (int) std::ceil (f1 / binHz));
        float m = -120.f; for (int k = k0; k <= k1; ++k) m = juce::jmax (m, a[(size_t) k].load());
        const float fc = std::sqrt (f0 * f1);
        return m + (tilt ? 4.5f * std::log2 (fc / 1000.f) : 0.f);
    };
    juce::Path fill, peak;
    const int w = (int) plot.getWidth();
    fill.startNewSubPath (plot.getX(), plot.getBottom());
    for (int px = 0; px < w; ++px)
    {
        const float x = plot.getX() + (float) px;
        fill.lineTo (x, yOf (level (proc.ui.spec, px)));
        const float yp = yOf (level (proc.ui.specPeak, px));
        if (px == 0) peak.startNewSubPath (x, yp); else peak.lineTo (x, yp);
    }
    fill.lineTo (plot.getRight(), plot.getBottom()); fill.closeSubPath();
    g.setColour (teal.withAlpha (0.35f)); g.fillPath (fill);
    g.setColour (amber.withAlpha (0.7f)); g.strokePath (peak, juce::PathStrokeType (1.f));
    g.setColour (text); g.setFont (font (12.f, true));
    g.drawText (juce::String ("Spectrum  (click: ") + (tilt ? "+4.5 dB/oct tilt on)" : "tilt off)"), 10, 3, 280, 16, juce::Justification::left);
}

// ============================================================ loudness strip
void LoudStrip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panel); g.fillRoundedRectangle (b, 8.f);
    const auto& u = proc.ui;
    const float tgt = proc.targetLufs(), tpLim = proc.targetTp();
    struct Cell { const char* name; juce::String val; juce::Colour col; };
    const float integ = u.integrated.load(), tp = u.truePeak.load();
    auto loudCol = [&] (float v) { if (v <= -119.f) return dim; const float d = std::fabs (v - tgt); return d <= 1.f ? green : d <= 3.f ? amber : text; };
    const Cell cells[6] = {
        { "MOMENTARY", dbText (u.momentary.load()), text },
        { "SHORT-TERM", dbText (u.shortTerm.load()), loudCol (u.shortTerm.load()) },
        { "INTEGRATED", dbText (integ), loudCol (integ) },
        { "LOUDNESS RANGE", u.lra.load() > 0.01f ? juce::String (u.lra.load(), 1) + " LU" : juce::String ("--"), text },
        { "TRUE PEAK", dbText (tp) + " dBTP", tp > tpLim + 0.05f ? red : tp > -119.f ? green : dim },
        { "PLR", u.plr.load() > 0.f ? juce::String (u.plr.load(), 1) + " LU" : juce::String ("--"), text } };
    const float cw = (b.getWidth() - 250.f) / 6.f;
    for (int i = 0; i < 6; ++i)
    {
        auto r = juce::Rectangle<float> (10.f + (float) i * cw, 4.f, cw, b.getHeight() - 8.f);
        g.setColour (dim); g.setFont (font (10.f)); g.drawText (cells[i].name, r.removeFromTop (13.f).toNearestInt(), juce::Justification::left);
        g.setColour (cells[i].col); g.setFont (font (20.f, true)); g.drawText (cells[i].val, r.toNearestInt(), juce::Justification::left);
    }
    const auto& t = lm::targets()[(size_t) proc.targetIndex()];
    g.setColour (dim); g.setFont (font (11.f));
    g.drawFittedText ("Target: " + juce::String (t.name) + "\n" + juce::String (tgt, 1) + " LUFS, " + juce::String (tpLim, 1) + " dBTP", juce::Rectangle<int> ((int) b.getWidth() - 236, 6, 226, 36), juce::Justification::centredRight, 2);
}

// ============================================================ editor
LimiterMetersEditor::LimiterMetersEditor (LimiterMetersProcessor& p)
    : AudioProcessorEditor (&p), proc (p), history (p), levels (p), panels (p), loudHist (p), gonio (p), spectrum (p), strip (p)
{
    setLookAndFeel (&laf);
    setSize (1040, 650);
    setResizable (false, false);

    addAndMakeVisible (history); addAndMakeVisible (levels);
    addAndMakeVisible (panels); addAndMakeVisible (loudHist); addAndMakeVisible (gonio); addAndMakeVisible (spectrum);
    addAndMakeVisible (strip);
    pageComps[0] = { &history, &levels };
    pageComps[1] = { &panels, &loudHist, &gonio, &spectrum };

    addKnob ("gain", "Gain", "Input gain into the limiter. Push it up to make the track louder; the limiter holds the Ceiling.", 0);
    addKnob ("ceiling", "Ceiling", "Maximum output level in dBTP (true peak). -1 dB is a safe choice for streaming.", 0);
    addKnob ("lookahead", "Lookahead", "How far ahead the limiter listens. Longer is smoother and cleaner, shorter keeps transients crisper. Latency stays constant.", 0);
    addKnob ("attack", "Attack", "How much of the lookahead window is used to fade the gain down. 100% = smoothest, 0% = fastest and hardest.", 0);
    addKnob ("release", "Release", "How quickly the gain recovers after a peak. With Auto Release on this is the base time of a program-dependent release.", 0);
    addKnob ("linkt", "Link Transients", "How strongly both channels share gain reduction on peaks. 100% keeps the stereo image stable, lower values limit each side on its own for more loudness.", 0);
    addKnob ("linkr", "Link Release", "How strongly both channels share the release. 100% = identical release on both sides.", 0);
    addKnob ("customlufs", "Custom LUFS", "Integrated loudness used when the target is set to Custom.", 1);
    addKnob ("customtp", "Custom Peak", "True-peak limit used when the target is set to Custom.", 1);

    addCombo (style, styleA, "style", "Limiting algorithm. Each style changes the attack shape, release curve and amount of peak rounding.", 0);
    addCombo (oversample, osA, "oversample", "Oversampling of the peak detector (up to 32x). Higher settings find inter-sample peaks more precisely and cost more CPU.", 0);
    addToggle (truePeak, tpA, "truepeak", "True Peak Limiting: detects inter-sample peaks (at least 4x oversampling) so the output never exceeds the Ceiling after D/A conversion or MP3/AAC encoding.", 0);
    addToggle (autoRel, arA, "autorelease", "Program-dependent release: fast on short peaks, slow on sustained loud sections, so pumping is reduced.", 0);
    addToggle (midSide, msA, "midside", "Limit the mid and side signals separately. Lets you push loudness without the stereo image collapsing. A safety limiter still guarantees the Ceiling.", 0);
    addCombo (dither, ditherA, "dither", "Word length to dither to. Use when your final export is 16 or 24 bit. Leave Off while mixing.", 0);
    addCombo (shaping, shapingA, "dithershape", "Noise shaping moves the dither noise toward frequencies where the ear is less sensitive.", 0);
    addToggle (unity, unA, "unity", "Unity Gain: removes the loudness added by Gain so you can judge the limiter's sound without loudness bias.", 0);
    addToggle (delta, dlA, "delta", "Delta: listen to only what the limiter removes. Helps you hear pumping and distortion.", 0);
    addToggle (limiterOn, loA, "limiter", "Turn the limiting off and keep the meters running (a pure mix-check meter).", 0);
    addToggle (bypass, byA, "bypass", "Bypass the plug-in. The latency is kept, so the track stays in time.", 2);
    addCombo (source, sourceA, "source", "Which signal the loudness, stereo and spectrum meters read: the limited Output or the unprocessed Input.", 0);
    addCombo (target, targetA, "target", "Loudness and peak targets for the mix-check panels: streaming services, broadcast standards, or your own values.", 1);

    for (auto* c : std::initializer_list<juce::Label*> { &styleBlurb, &msNote, &ditherNote, &listenNote, &targetNote })
    {
        c->setFont (font (12.f)); c->setColour (juce::Label::textColourId, dim); c->setJustificationType (juce::Justification::topLeft);
        c->setMinimumHorizontalScale (1.f); addAndMakeVisible (*c);
    }
    pageComps[0].push_back (&styleBlurb); pageComps[0].push_back (&msNote); pageComps[0].push_back (&ditherNote); pageComps[0].push_back (&listenNote);
    pageComps[1].push_back (&targetNote);
    msNote.setText ("Limits mid and side separately, so loudness can go up without squeezing the stereo image. A guard limiter still holds the Ceiling.", juce::dontSendNotification);
    ditherNote.setText ("Dither only when you export to a lower bit depth. Noise shaping moves the noise away from the ear's most sensitive range.", juce::dontSendNotification);
    listenNote.setText ("Unity removes the Gain boost so you compare sound, not loudness. Delta lets you hear only what is removed. Limiter Off leaves just the meters.", juce::dontSendNotification);

    for (auto* b : std::initializer_list<juce::TextButton*> { &tabLimiter, &tabMix })
    {
        b->setClickingTogglesState (true); b->setRadioGroupId (77); addAndMakeVisible (*b);
        b->setColour (juce::TextButton::buttonOnColourId, teal);
    }
    tabLimiter.setToggleState (true, juce::dontSendNotification);
    tabLimiter.onClick = [this] { showPage (0); };
    tabMix.onClick = [this] { showPage (1); };
    tabLimiter.setTooltip ("Limiter: gain, ceiling, style and level history.");
    tabMix.setTooltip ("Mix Check: pass/fail panels for true peak, loudness, dynamics, stereo field and low-end mono, with fix-it tips.");

    applyTarget.setTooltip ("Set the Ceiling to the target true peak and nudge the Gain so the measured integrated loudness lands on the target. Play the whole track first.");
    applyTarget.onClick = [this] { proc.applyTarget(); };
    resetMeters.setTooltip ("Clear integrated loudness, loudness range, true peak and the stereo statistics. Start playback from the beginning afterwards.");
    resetMeters.onClick = [this] { proc.resetMeters(); };
    addAndMakeVisible (applyTarget); addAndMakeVisible (resetMeters);
    pageComps[1].push_back (&applyTarget);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    addAndMakeVisible (abBtn); addAndMakeVisible (copyBtn); addAndMakeVisible (undoBtn); addAndMakeVisible (redoBtn);
    presetBox.setTooltip ("Factory and user presets");
    prev.setTooltip ("Previous preset"); next.setTooltip ("Next preset"); save.setTooltip ("Save the current settings as a user preset");
    abBtn.setTooltip ("A/B compare: switch between two sets of settings"); copyBtn.setTooltip ("Copy the current settings to the other slot");
    undoBtn.setTooltip ("Undo the last parameter change"); redoBtn.setTooltip ("Redo");
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    save.onClick = [this] { savePresetDialog(); };
    abBtn.onClick = [this] { proc.toggleAB(); };
    copyBtn.onClick = [this] { proc.copyToOther(); };
    undoBtn.onClick = [this] { proc.undo.undo(); };
    redoBtn.onClick = [this] { proc.undo.redo(); };
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.applyFactory (id - 1);
        else { auto u = proc.listUserPresets(); if (id - 1000 < u.size()) proc.loadUserPreset (u[id - 1000]); }
    };
    refreshPresetMenu();
    resized();
    showPage (0);
    startTimerHz (30);
}

LimiterMetersEditor::Knob& LimiterMetersEditor::addKnob (const juce::String& id, const juce::String& title, const juce::String& tip, int pg)
{
    auto k = std::make_unique<Knob>();
    auto* param = proc.apvts.getParameter (id);
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    k->s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->s.setTooltip (title + ": " + tip);
    k->s.setDoubleClickReturnValue (true, 0.0);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    if (param != nullptr) k->s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    k->name.setText (title, juce::dontSendNotification); k->name.setJustificationType (juce::Justification::centred); k->name.setFont (font (12.f, true));
    k->value.setJustificationType (juce::Justification::centred); k->value.setFont (font (12.f)); k->value.setColour (juce::Label::textColourId, teal);
    addAndMakeVisible (k->s); addAndMakeVisible (k->name); addAndMakeVisible (k->value);
    pageComps[pg].push_back (&k->s); pageComps[pg].push_back (&k->name); pageComps[pg].push_back (&k->value);
    knobs.emplace_back (id, std::move (k));
    return *knobs.back().second;
}

void LimiterMetersEditor::addCombo (juce::ComboBox& c, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& a, const juce::String& id, const juce::String& tip, int pg)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c.addItemList (prm->choices, 1);
    a = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c);
    c.setTooltip (tip);
    addAndMakeVisible (c);
    if (pg < 2) pageComps[pg].push_back (&c);
}

void LimiterMetersEditor::addToggle (juce::ToggleButton& t, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& a, const juce::String& id, const juce::String& tip, int pg)
{
    a = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t);
    t.setTooltip (tip);
    addAndMakeVisible (t);
    if (pg < 2) pageComps[pg].push_back (&t);
}

LimiterMetersEditor::Knob* LimiterMetersEditor::find (const juce::String& id)
{
    for (auto& k : knobs) if (k.first == id) return k.second.get();
    return nullptr;
}

void LimiterMetersEditor::place (const juce::String& id, int x, int y)
{
    if (auto* k = find (id))
    {
        k->name.setBounds (x, y, 88, 14);
        k->s.setBounds (x + 9, y + 14, 70, 70);
        k->value.setBounds (x, y + 84, 88, 14);
    }
}

void LimiterMetersEditor::showPage (int pg)
{
    page = pg;
    for (int i = 0; i < 2; ++i) for (auto* c : pageComps[i]) c->setVisible (i == pg);
    tabLimiter.setToggleState (pg == 0, juce::dontSendNotification);
    tabMix.setToggleState (pg == 1, juce::dontSendNotification);
    repaint();
}

void LimiterMetersEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = lmpresets::factoryPresets();
    juce::String cat;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (cat != all[(size_t) i].category) { cat = all[(size_t) i].category; presetBox.addSectionHeading (cat); }
        presetBox.addItem (all[(size_t) i].name, i + 1);
    }
    auto user = proc.listUserPresets();
    if (user.size() > 0) { presetBox.addSectionHeading ("User"); for (int i = 0; i < user.size(); ++i) presetBox.addItem (user[i], 1000 + i); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void LimiterMetersEditor::stepPreset (int d)
{
    const int n = (int) lmpresets::factoryPresets().size();
    proc.applyFactory (((proc.currentPreset + d) % n + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void LimiterMetersEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name for the new user preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName == "Init" ? juce::String() : proc.currentPresetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<LimiterMetersEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            if (safe->proc.saveUserPreset (w->getTextEditorContents ("name"))) { safe->refreshPresetMenu(); }
        }
    }), true);
}

void LimiterMetersEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (panel); g.fillRect (0, 0, getWidth(), 52);
    g.setColour (text); g.setFont (font (18.f, true)); g.drawText ("LIMITER AND METERS", 14, 6, 230, 22, juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f)); g.drawText ("true-peak limiter + loudness and mix-check meters", 14, 28, 260, 14, juce::Justification::left);
    auto group = [&] (juce::Rectangle<int> r, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (dim); g.setFont (font (10.5f, true)); g.drawText (juce::String (title).toUpperCase(), r.getX() + 10, r.getY() + 4, r.getWidth() - 20, 12, juce::Justification::left);
    };
    if (page == 0)
    {
        group ({ 12, 312, 470, 124 }, "Dynamics");
        group ({ 490, 312, 190, 124 }, "Channel link");
        group ({ 688, 312, 340, 124 }, "Algorithm");
        group ({ 12, 444, 250, 150 }, "Stereo");
        group ({ 270, 444, 300, 150 }, "Dither (export bit depth)");
        group ({ 578, 444, 450, 150 }, "Listen and meters");
    }
    else
    {
        group ({ 12, 440, 1016, 154 }, "Target and tools");
        // quick reference of every target; the selected one is highlighted
        const auto& all = lm::targets();
        g.setFont (font (12.f));
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const int col = i / 6, row = i % 6;
            const juce::Rectangle<int> r (580 + col * 225, 462 + row * 21, 215, 19);
            if (i == proc.targetIndex()) { g.setColour (teal.withAlpha (0.25f)); g.fillRoundedRectangle (r.toFloat(), 4.f); }
            g.setColour (i == proc.targetIndex() ? text : dim);
            g.drawText (all[(size_t) i].name, r.withTrimmedLeft (6), juce::Justification::left);
            g.drawText (i == (int) all.size() - 1 ? juce::String ("your values") : juce::String (all[(size_t) i].lufs, 0) + " / " + juce::String (all[(size_t) i].tp, 1), r.withTrimmedRight (6), juce::Justification::right);
        }
        g.setColour (dim); g.setFont (font (10.f)); g.drawText ("LUFS / dBTP", 580, 446, 100, 12, juce::Justification::left);
    }
}

void LimiterMetersEditor::resized()
{
    prev.setBounds (262, 12, 26, 28); presetBox.setBounds (292, 12, 230, 28); next.setBounds (526, 12, 26, 28); save.setBounds (556, 12, 52, 28);
    abBtn.setBounds (620, 12, 30, 28); copyBtn.setBounds (654, 12, 44, 28); undoBtn.setBounds (706, 12, 48, 28); redoBtn.setBounds (758, 12, 48, 28);
    tabLimiter.setBounds (822, 12, 70, 28); tabMix.setBounds (894, 12, 82, 28); bypass.setBounds (984, 12, 48, 28);
    strip.setBounds (12, 600, 1016 - 220, 44);
    resetMeters.setBounds (1028 - 206, 606, 100, 32); applyTarget.setBounds (1028 - 100, 606, 100, 32);

    // limiter page
    history.setBounds (12, 60, 738, 244); levels.setBounds (758, 60, 270, 244);
    const int ky = 330;
    place ("gain", 20, ky); place ("ceiling", 110, ky); place ("lookahead", 200, ky); place ("attack", 290, ky); place ("release", 380, ky);
    place ("linkt", 498, ky); place ("linkr", 590, ky);
    style.setBounds (698, 334, 150, 26); oversample.setBounds (858, 334, 110, 26);
    styleBlurb.setBounds (698, 366, 322, 36);
    truePeak.setBounds (698, 404, 100, 24); autoRel.setBounds (806, 404, 110, 24);
    midSide.setBounds (24, 470, 100, 26); msNote.setBounds (24, 502, 228, 80);
    dither.setBounds (282, 470, 110, 26); shaping.setBounds (400, 470, 120, 26); ditherNote.setBounds (282, 502, 280, 80);
    unity.setBounds (590, 470, 100, 26); delta.setBounds (698, 470, 80, 26); limiterOn.setBounds (786, 470, 100, 26); source.setBounds (900, 470, 118, 26);
    listenNote.setBounds (590, 502, 430, 80);

    // mix check page
    panels.setBounds (12, 60, 1016, 196);
    loudHist.setBounds (12, 264, 480, 168); gonio.setBounds (500, 264, 180, 168); spectrum.setBounds (688, 264, 340, 168);
    target.setBounds (24, 476, 220, 28); targetNote.setBounds (24, 510, 330, 70);
    place ("customlufs", 380, 462); place ("customtp", 480, 462);
}

void LimiterMetersEditor::timerCallback()
{
    levels.tick();
    for (auto& k : knobs)
        if (auto* prm = proc.apvts.getParameter (k.first)) k.second->value.setText (prm->getText (prm->getValue(), 0), juce::dontSendNotification);
    const int si = juce::jlimit (0, 7, style.getSelectedItemIndex());
    styleBlurb.setText (lm::styles()[(size_t) si].blurb, juce::dontSendNotification);
    const auto& t = lm::targets()[(size_t) proc.targetIndex()];
    targetNote.setText (juce::String (t.name) + ": " + t.note + ".\nPress Apply target after playing the whole track to match it.", juce::dontSendNotification);
    const bool custom = proc.targetIndex() == (int) lm::targets().size() - 1;
    for (auto& k : knobs) if (k.first.startsWith ("custom")) k.second->s.setEnabled (custom);
    abBtn.setButtonText (proc.activeSlot() == 0 ? "A" : "B");
    abBtn.setColour (juce::TextButton::buttonColourId, proc.activeSlot() == 0 ? panel2 : amber);
    // follow factory, user, saved and restored (Live set) preset names
    if (proc.currentPreset != lastPreset || proc.currentPresetName != lastPresetName)
    {
        lastPreset = proc.currentPreset; lastPresetName = proc.currentPresetName;
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    }
    if (page == 0) { history.repaint(); }
    else { panels.repaint(); loudHist.repaint(); gonio.repaint(); spectrum.repaint(); }
    strip.repaint();
}
