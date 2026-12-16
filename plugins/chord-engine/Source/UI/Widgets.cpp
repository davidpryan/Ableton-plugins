#include "Widgets.h"

namespace ceui {
using namespace juce;

//==============================================================================
KeyboardView::KeyboardView (int firstNote, int numOctaves) : first (firstNote), octaves (numOctaves), whiteCount (numOctaves * 7 + 1)
{
    setRepaintsOnMouseActivity (false);
}

void KeyboardView::setActivity (uint64_t s0, uint64_t s1, uint64_t i0, uint64_t i1)
{
    if (s0 != sound[0] || s1 != sound[1] || i0 != input[0] || i1 != input[1])
    {
        sound[0] = s0; sound[1] = s1; input[0] = i0; input[1] = i1;
        repaint();
    }
}

Rectangle<float> KeyboardView::keyRect (int note) const
{
    const float ww = (float) getWidth() / (float) whiteCount;
    const int rel = note - first;
    const int oct = rel / 12, pc = rel % 12;
    static const int whiteIndex[12] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 };
    const int wi = oct * 7 + whiteIndex[pc];
    if (isBlack (note))
        return { ((float) wi + 1.f) * ww - ww * 0.3f, 0.f, ww * 0.6f, (float) getHeight() * 0.62f };
    return { (float) wi * ww, 0.f, ww, (float) getHeight() };
}

int KeyboardView::noteAt (Point<int> p) const
{
    const int last = first + octaves * 12;
    for (int n = first; n <= last; ++n) if (isBlack (n) && keyRect (n).contains (p.toFloat())) return n;
    for (int n = first; n <= last; ++n) if (! isBlack (n) && keyRect (n).contains (p.toFloat())) return n;
    return -1;
}

void KeyboardView::paint (Graphics& g)
{
    const int last = first + octaves * 12;
    auto lit = [&] (int n, const uint64_t* m) { return n >= 0 && n < 128 && ((m[n / 64] >> (n % 64)) & 1ull); };
    for (int pass = 0; pass < 2; ++pass)
        for (int n = first; n <= last; ++n)
        {
            if (isBlack (n) != (pass == 1)) continue;
            auto r = keyRect (n).reduced (0.5f);
            const bool black = pass == 1;
            Colour c = black ? Colour (0xff0d1218) : Colour (0xffdce6ee);
            if (n >= rangeLo && n <= rangeHi && rangeLo >= 0) c = black ? Colour (0xff17323a) : Colour (0xffbfe3e2);
            if (lit (n, sound)) c = pal::pink;
            if (lit (n, input)) c = pal::teal;
            if (n == hover) c = c.brighter (0.15f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 3.f);
            g.setColour (black ? pal::line : Colour (0xff8896a4));
            g.drawRoundedRectangle (r, 3.f, 1.f);
            if (n == selected)
            {
                g.setColour (pal::amber);
                g.drawRoundedRectangle (r.reduced (1.f), 3.f, 2.f);
            }
            if (mapped[(size_t) jlimit (0, 127, n)])
            {
                g.setColour (pal::amber);
                g.fillEllipse (r.getCentreX() - 3.f, r.getY() + 5.f, 6.f, 6.f);
            }
            if (labelFor)
            {
                const auto t = labelFor (n);
                if (t.isNotEmpty())
                {
                    g.setColour (black ? pal::text : Colour (0xff1a2330));
                    g.setFont (uiFont (black ? 8.5f : 10.f, true));
                    g.drawText (t, r.removeFromBottom (black ? r.getHeight() * 0.55f : 30.f).toNearestInt(), Justification::centredBottom, false);
                }
            }
            else if (showNoteNames && ! black && n % 12 == 0)
            {
                g.setColour (Colour (0xff4a5868));
                g.setFont (uiFont (10.f, true));
                g.drawText (MidiMessage::getMidiNoteName (n, true, true, 3), r.removeFromBottom (14.f).toNearestInt(), Justification::centred, false);
            }
        }
}

void KeyboardView::mouseDown (const MouseEvent& e)
{
    pressed = noteAt (e.getPosition());
    if (pressed >= 0 && onKey) onKey (pressed, true);
}
void KeyboardView::mouseDrag (const MouseEvent& e)
{
    const int n = noteAt (e.getPosition());
    if (n != pressed && n >= 0)
    {
        if (pressed >= 0 && onKey) onKey (pressed, false);
        pressed = n;
        if (onKey) onKey (pressed, true);
    }
}
void KeyboardView::mouseUp (const MouseEvent&)
{
    if (pressed >= 0 && onKey) onKey (pressed, false);
    pressed = -1;
}
void KeyboardView::mouseMove (const MouseEvent& e)
{
    const int n = noteAt (e.getPosition());
    if (n != hover) { hover = n; repaint(); }
}

//==============================================================================
LaneEditor::LaneEditor (AudioProcessorValueTreeState& a, const String& idBase, int steps, Kind k, float mn, float mx, Colour c, const String& cap)
    : apvts (a), base (idBase), caption (cap), n (steps), kind (k), lo (mn), hi (mx), accent (c), activeLen (steps)
{
    cache.assign ((size_t) n, -9999.f);
}

Rectangle<float> LaneEditor::cell (int i) const
{
    auto area = getLocalBounds().toFloat().withTrimmedLeft (labelWidth);
    const float w = area.getWidth() / (float) n;
    return Rectangle<float> (area.getX() + w * (float) i, area.getY(), w, area.getHeight()).reduced (1.5f, 1.f);
}

float LaneEditor::get (int i) const
{
    if (auto* v = apvts.getRawParameterValue (base + String (i))) return v->load();
    return 0.f;
}
void LaneEditor::set (int i, float v)
{
    if (auto* p = apvts.getParameter (base + String (i)))
    {
        v = jlimit (lo, hi, v);
        if (kind == IntRange) v = (float) roundToInt (v);
        const float norm = p->convertTo0to1 (v);
        if (std::abs (norm - p->getValue()) < 1e-6f) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (norm); p->endChangeGesture();
    }
}

int LaneEditor::stepAt (Point<int> pt) const
{
    auto area = getLocalBounds().toFloat().withTrimmedLeft (labelWidth);
    if (pt.x < area.getX()) return -1;
    const float w = area.getWidth() / (float) n;
    return jlimit (0, n - 1, (int) ((pt.x - area.getX()) / w));
}

void LaneEditor::refresh()
{
    bool changed = false;
    for (int i = 0; i < n; ++i) { const float v = get (i); if (v != cache[(size_t) i]) { cache[(size_t) i] = v; changed = true; } }
    if (changed) repaint();
}

void LaneEditor::paint (Graphics& g)
{
    g.setColour (pal::dim);
    g.setFont (uiFont (10.f, true));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromLeft ((int) labelWidth - 4), Justification::centredLeft, true);
    for (int i = 0; i < n; ++i)
    {
        auto r = cell (i);
        const bool act = i < activeLen;
        const float alpha = act ? 1.f : 0.3f;
        g.setColour (pal::panelHi.withAlpha (alpha));
        g.fillRoundedRectangle (r, 3.f);
        const float v = get (i);
        g.setColour (accent.withAlpha (alpha));
        if (kind == Toggle)
        {
            if (v > 0.5f) g.fillRoundedRectangle (r.reduced (2.f), 2.f);
        }
        else if (kind == Value)
        {
            const float f = jlimit (0.f, 1.f, (v - lo) / (hi - lo));
            g.fillRoundedRectangle (r.withTop (r.getBottom() - jmax (2.f, r.getHeight() * f)).reduced (2.f, 0.f), 2.f);
        }
        else
        {
            const float f = jlimit (0.f, 1.f, (v - lo) / (hi - lo));
            if (lo < 0.f && hi > 0.f)
            {
                const float zero = r.getBottom() - r.getHeight() * ((0.f - lo) / (hi - lo));
                const float y = r.getBottom() - r.getHeight() * f;
                g.fillRoundedRectangle (Rectangle<float> (r.getX() + 2.f, jmin (y, zero), r.getWidth() - 4.f, jmax (2.f, std::abs (zero - y))), 2.f);
                g.setColour (pal::line); g.drawHorizontalLine ((int) zero, r.getX(), r.getRight());
            }
            else
                g.fillRoundedRectangle (r.withTop (r.getBottom() - jmax (2.f, r.getHeight() * f)).reduced (2.f, 0.f), 2.f);
        }
        if (kind != Toggle)
        {
            g.setColour (pal::text.withAlpha (0.85f * alpha));
            g.setFont (uiFont (9.5f, true));
            const String t = valueText ? valueText (v) : (kind == IntRange ? String ((int) v) : String (v, 2));
            g.drawText (t, r.toNearestInt(), Justification::centredTop, false);
        }
        if (i == playStep)
        {
            g.setColour (pal::text.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 3.f, 1.5f);
        }
    }
}

void LaneEditor::applyFromMouse (const MouseEvent& e, bool first)
{
    const int i = stepAt (e.getPosition());
    if (i < 0) return;
    if (kind == Toggle)
    {
        if (first) { paintValue = get (i) > 0.5f ? 0.f : 1.f; paintValueSet = true; }
        if (paintValueSet) set (i, paintValue);
        return;
    }
    auto r = cell (i);
    const float f = jlimit (0.f, 1.f, 1.f - (float) (e.position.y - r.getY()) / r.getHeight());
    set (i, lo + f * (hi - lo));
}

void LaneEditor::mouseDown (const MouseEvent& e)
{
    if (e.mods.isShiftDown() || e.mods.isRightButtonDown())
    {
        const int i = stepAt (e.getPosition());
        if (i >= 0)
            if (auto* p = apvts.getParameter (base + String (i)))
            { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
        return;
    }
    applyFromMouse (e, true);
}
void LaneEditor::mouseDrag (const MouseEvent& e) { if (! e.mods.isShiftDown() && ! e.mods.isRightButtonDown()) applyFromMouse (e, false); }

//==============================================================================
void DragPad::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = makeFile();
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void DragPad::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.f);
    ColourGradient grad (pal::pink.withAlpha (over ? 0.45f : 0.3f), r.getX(), r.getY(),
                         pal::teal.withAlpha (over ? 0.4f : 0.22f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 9.f);
    g.setColour (pal::pink.withAlpha (0.9f));
    const float dashes[] = { 6.f, 4.f };
    Path outline; outline.addRoundedRectangle (r.reduced (1.f), 9.f);
    Path dashed;
    PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
    g.fillPath (dashed);
    g.setColour (pal::text);
    g.setFont (uiFont (14.f, true));
    g.drawText (label, r.toNearestInt().withTrimmedBottom (14), Justification::centred);
    g.setColour (pal::text.withAlpha (0.65f));
    g.setFont (uiFont (10.5f));
    g.drawText ("drag onto a MIDI track", r.toNearestInt().withTrimmedTop (r.getHeight() * 0.55f), Justification::centred);
}

//==============================================================================
void CircleOfFifths::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (4.f);
    const float d = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float rr = jmin (15.f, d * 0.1f), R = d * 0.5f - rr - 2.f;
    g.setColour (pal::line);
    g.drawEllipse (c.x - R, c.y - R, R * 2.f, R * 2.f, 1.f);
    auto pos = [&] (int pc) {
        const int idx = (pc * 7) % 12;                       // position on the circle (fifths)
        const float a = MathConstants<float>::twoPi * (float) idx / 12.f - MathConstants<float>::halfPi;
        return Point<float> (c.x + R * std::cos (a), c.y + R * std::sin (a));
    };
    // progression path
    if (roots.size() > 1)
    {
        Path p;
        for (size_t i = 0; i < roots.size(); ++i)
        {
            const auto q = pos ((key + roots[i]) % 12);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (pal::pink.withAlpha (0.45f));
        g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved));
    }
    const bool flats = ce::keyUsesFlats (key, scaleIdx);
    for (int pc = 0; pc < 12; ++pc)
    {
        const auto q = pos (pc);
        const bool inKey = ce::inScale (pc, key, scaleIdx);
        const bool isRoot = pc == key;
        g.setColour (isRoot ? pal::teal : (inKey ? pal::panelHi.brighter (0.25f) : pal::panel));
        g.fillEllipse (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f);
        g.setColour (isRoot ? pal::teal.brighter() : pal::line);
        g.drawEllipse (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f, 1.f);
        g.setColour (isRoot ? pal::bg : (inKey ? pal::text : pal::dim));
        g.setFont (uiFont (rr > 13.f ? 11.5f : 9.5f, true));
        g.drawText (ce::pcName (pc, flats), Rectangle<float> (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f).toNearestInt(), Justification::centred);
    }
    for (size_t i = 0; i < roots.size(); ++i)
    {
        const auto q = pos ((key + roots[i]) % 12);
        const bool act = (int) i == active;
        g.setColour (act ? pal::pink : pal::pink.withAlpha (0.8f));
        g.fillEllipse (q.x + rr * 0.35f, q.y - rr * 1.15f, 13.f, 13.f);
        g.setColour (pal::bg);
        g.setFont (uiFont (9.f, true));
        g.drawText (String ((int) i + 1), Rectangle<float> (q.x + rr * 0.35f, q.y - rr * 1.15f, 13.f, 13.f).toNearestInt(), Justification::centred);
    }
}

//==============================================================================
void ChordDisplay::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (r, 10.f);
    g.setColour (on ? pal::pink.withAlpha (0.7f) : pal::line);
    g.drawRoundedRectangle (r, 10.f, 1.f);
    g.setColour (n.isEmpty() ? pal::dim : pal::text);
    g.setFont (uiFont (40.f, true));
    g.drawText (n.isEmpty() ? String ("--") : n, getLocalBounds().withTrimmedBottom (28), Justification::centred, true);
    g.setColour (pal::teal);
    g.setFont (uiFont (14.f, true));
    g.drawText (r.isEmpty() ? String() : this->r, getLocalBounds().withTrimmedTop (getHeight() - 42).withTrimmedBottom (20), Justification::centred);
    g.setColour (pal::dim);
    g.setFont (uiFont (11.5f));
    g.drawText (nt, getLocalBounds().withTrimmedTop (getHeight() - 22), Justification::centred, true);
}

} // namespace ceui
