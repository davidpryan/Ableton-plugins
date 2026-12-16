#include "Widgets.h"

namespace scui {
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
    g.drawText ("drag to a track", r.toNearestInt().withTrimmedTop (r.getHeight() * 0.55f), Justification::centred);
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
    const bool flats = sc::keyUsesFlats (key, scaleIdx);
    for (int pc = 0; pc < 12; ++pc)
    {
        const auto q = pos (pc);
        const bool inKey = sc::inScale (pc, key, scaleIdx);
        const bool isRoot = pc == key;
        g.setColour (isRoot ? pal::teal : (inKey ? pal::panelHi.brighter (0.25f) : pal::panel));
        g.fillEllipse (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f);
        g.setColour (isRoot ? pal::teal.brighter() : pal::line);
        g.drawEllipse (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f, 1.f);
        g.setColour (isRoot ? pal::bg : (inKey ? pal::text : pal::dim));
        g.setFont (uiFont (rr > 13.f ? 11.5f : 9.5f, true));
        g.drawText (sc::pcName (pc, flats), Rectangle<float> (q.x - rr, q.y - rr, rr * 2.f, rr * 2.f).toNearestInt(), Justification::centred);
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
void ChordCard::setState (const String& n, const String& r, const String& t, Colour c, bool sel, bool lock, bool play, bool emptySlot, const String& foot)
{
    if (n == name && r == roman && t == tag && c == tagColour && sel == selected && lock == locked && play == playing && emptySlot == empty && foot == footer) return;
    name = n; roman = r; tag = t; tagColour = c; selected = sel; locked = lock; playing = play; empty = emptySlot; footer = foot;
    repaint();
}

void ChordCard::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { if (onRight) onRight (e); return; }
    if (onDown) onDown (e);
}

void ChordCard::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (empty ? pal::bg : (over ? pal::panelHi.brighter (0.1f) : pal::panelHi));
    g.fillRoundedRectangle (r, 8.f);
    if (playing) { g.setColour (pal::pink.withAlpha (0.25f)); g.fillRoundedRectangle (r, 8.f); }
    g.setColour (selected ? pal::amber : (playing ? pal::pink : pal::line));
    g.drawRoundedRectangle (r, 8.f, selected || playing ? 2.f : 1.f);
    if (empty)
    {
        g.setColour (pal::dim.withAlpha (0.6f));
        g.setFont (uiFont (11.f));
        g.drawText ("empty", getLocalBounds(), Justification::centred);
        return;
    }
    g.setColour (tagColour);
    g.fillRoundedRectangle (r.getX() + 6.f, r.getY() + 6.f, 3.f, r.getHeight() - 12.f, 1.5f);
    auto inner = getLocalBounds().reduced (12, 5);
    g.setColour (pal::teal);
    g.setFont (uiFont (11.f, true));
    g.drawText (roman, inner.removeFromTop (14), Justification::centredLeft, true);
    g.setColour (pal::text);
    g.setFont (uiFont (jlimit (13.f, 22.f, (float) getWidth() * 0.27f), true));
    g.drawText (name, inner.removeFromTop (jmax (22, getHeight() / 3)), Justification::centredLeft, true);
    g.setColour (tagColour);
    g.setFont (uiFont (10.f, true));
    g.drawText (tag, inner.removeFromTop (13), Justification::centredLeft, true);
    if (footer.isNotEmpty())
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f));
        g.drawText (footer, inner, Justification::bottomLeft, true);
    }
    if (locked)
    {
        auto lk = Rectangle<float> (r.getRight() - 17.f, r.getY() + 6.f, 10.f, 8.f);
        g.setColour (pal::amber);
        g.fillRoundedRectangle (lk.translated (0.f, 4.f), 2.f);
        g.drawRoundedRectangle (lk.withHeight (9.f).translated (1.5f, -1.f).withWidth (7.f), 3.f, 1.4f);
    }
}

//==============================================================================
Colour RollView::partColour (int part)
{
    switch (part) { case sc::PartChords: return pal::teal; case sc::PartMelody: return pal::pink; case sc::PartBass: return pal::amber; default: return pal::violet; }
}

void RollView::set (std::shared_ptr<const std::vector<sc::Note>> n, double s, double l, double p)
{
    if (n == data && approximatelyEqual (s, start) && approximatelyEqual (l, len) && approximatelyEqual (p, play)) return;
    data = std::move (n); start = s; len = jmax (1.0, l); play = p;
    repaint();
}

void RollView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (pal::bg.brighter (0.03f));
    g.fillRoundedRectangle (r, 8.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.f, 1.f);
    const float labelW = 54.f;
    auto area = r.reduced (4.f, 4.f);
    const float laneH = area.getHeight() / 4.f;
    const float x0 = area.getX() + labelW, w = area.getWidth() - labelW;
    const auto xOf = [&] (double beat) { return x0 + (float) ((beat - start) / len) * w; };
    static const int order[] = { sc::PartMelody, sc::PartChords, sc::PartBass, sc::PartDrums };
    for (int li = 0; li < 4; ++li)
    {
        const int part = order[li];
        auto lane = Rectangle<float> (area.getX(), area.getY() + laneH * (float) li, area.getWidth(), laneH).reduced (0.f, 1.f);
        g.setColour (pal::panel.withAlpha (li % 2 ? 0.5f : 0.8f));
        g.fillRect (lane.withLeft (x0));
        g.setColour (partColour (part).withAlpha (0.9f));
        g.setFont (uiFont (10.f, true));
        g.drawText (String (sc::partName (part)).toUpperCase(), lane.withWidth (labelW).toNearestInt(), Justification::centredLeft, false);
        if (! data) continue;
        int lo = 127, hi = 0;
        if (part != sc::PartDrums)
            for (auto& n : *data) if (n.part == part && n.start >= start && n.start < start + len) { lo = jmin (lo, n.pitch); hi = jmax (hi, n.pitch); }
        const float span = (float) jmax (6, hi - lo + 1);
        for (auto& n : *data)
        {
            if (n.part != part || n.start < start || n.start >= start + len) continue;
            float yy, hh;
            if (part == sc::PartDrums)
            {
                const int row = n.pitch == sc::gm::kick ? 3 : (n.pitch == sc::gm::snare || n.pitch == sc::gm::clap || n.pitch == sc::gm::rim) ? 2 : (n.pitch == sc::gm::hatClosed || n.pitch == sc::gm::hatOpen) ? 1 : 0;
                hh = lane.getHeight() / 4.f;
                yy = lane.getY() + hh * (float) (3 - row) + 0.5f;
                hh -= 1.f;
            }
            else
            {
                hh = jmax (2.f, lane.getHeight() / span - 0.5f);
                yy = lane.getBottom() - 2.f - (float) (n.pitch - lo + 1) / span * (lane.getHeight() - 4.f);
            }
            const float xa = xOf (n.start), xb = jmax (xa + 2.f, xOf (n.start + n.len) - 0.5f);
            g.setColour (partColour (part).withAlpha (0.35f + 0.6f * (float) n.vel / 127.f));
            g.fillRoundedRectangle (xa, yy, part == sc::PartDrums ? jmin (xb - xa, 6.f) : xb - xa, hh, 1.5f);
        }
    }
    // beat and bar lines
    for (double b = std::ceil (start); b < start + len; b += 1.0)
    {
        const bool bar = std::fmod (b, 4.0) < 1e-6;
        g.setColour (bar ? pal::text.withAlpha (0.22f) : pal::text.withAlpha (0.06f));
        g.drawVerticalLine ((int) xOf (b), area.getY(), area.getBottom());
        if (bar && len > 8) { g.setColour (pal::dim); g.setFont (uiFont (9.f)); g.drawText (String ((int) ((b - start) / 4.0) + 1), (int) xOf (b) + 2, (int) area.getY(), 18, 10, Justification::centredLeft); }
    }
    if (play >= start && play < start + len)
    {
        g.setColour (pal::text);
        g.drawVerticalLine ((int) xOf (play), area.getY(), area.getBottom());
    }
}

//==============================================================================
int SuggestionList::rowAt (Point<int> p) const
{
    const int top = header.isNotEmpty() ? 24 : 0;
    if (p.y < top || rows.empty()) return -1;
    const int rh = jmax (30, (getHeight() - top) / jmax (1, (int) rows.size()));
    const int i = (p.y - top) / rh;
    return i >= 0 && i < (int) rows.size() ? i : -1;
}
void SuggestionList::mouseMove (const MouseEvent& e) { const int i = rowAt (e.getPosition()); if (i != hover) { hover = i; repaint(); } }
void SuggestionList::mouseDown (const MouseEvent& e)
{
    pressed = rowAt (e.getPosition());
    if (pressed >= 0 && onAudition) onAudition (rows[(size_t) pressed], true);
}
void SuggestionList::mouseUp (const MouseEvent& e)
{
    if (pressed < 0) return;
    const int i = rowAt (e.getPosition());
    if (onAudition) onAudition (rows[(size_t) pressed], false);
    if (i == pressed && onPick) onPick (rows[(size_t) pressed]);
    pressed = -1;
}

void SuggestionList::paint (Graphics& g)
{
    auto b = getLocalBounds();
    if (header.isNotEmpty())
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (11.f, true));
        g.drawText (header, b.removeFromTop (22), Justification::centredLeft, true);
        b.removeFromTop (2);
    }
    if (rows.empty())
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (12.f));
        g.drawFittedText ("Pick a chord to see where it can go next.", b, Justification::centred, 2);
        return;
    }
    const int rh = jmax (30, b.getHeight() / (int) rows.size());
    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto row = b.removeFromTop (rh).reduced (0, 2);
        const bool hot = (int) i == hover;
        g.setColour (hot ? pal::panelHi.brighter (0.12f) : pal::panelHi);
        g.fillRoundedRectangle (row.toFloat(), 7.f);
        g.setColour (hot ? pal::teal : pal::line);
        g.drawRoundedRectangle (row.toFloat().reduced (0.5f), 7.f, 1.f);
        auto left = row.reduced (8, 3).removeFromLeft (62);
        g.setColour (pal::text);
        g.setFont (uiFont (17.f, true));
        g.drawText (rows[i].name, left.removeFromTop (22), Justification::centredLeft, true);
        g.setColour (pal::teal);
        g.setFont (uiFont (10.5f, true));
        g.drawText (rows[i].roman, left, Justification::centredLeft, true);
        g.setColour (pal::text.withAlpha (0.8f));
        g.setFont (uiFont (10.5f));
        g.drawFittedText (rows[i].reason, row.reduced (8, 3).withTrimmedLeft (66), Justification::centredLeft, 3, 0.9f);
    }
}

//==============================================================================
void TextPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (r, 8.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r, 8.f, 1.f);
    auto inner = getLocalBounds().reduced (12, 8);
    if (title.isNotEmpty())
    {
        g.setColour (accentColour);
        g.fillRoundedRectangle ((float) inner.getX() - 6.f, (float) inner.getY() + 2.f, 3.f, 12.f, 1.5f);
        g.setColour (pal::text);
        g.setFont (uiFont (13.5f, true));
        g.drawText (title, inner.removeFromTop (18), Justification::centredLeft, true);
        inner.removeFromTop (4);
    }
    AttributedString a;
    a.setJustification (Justification::topLeft);
    a.append (text, uiFont (fontSize), pal::text.withAlpha (0.88f));
    TextLayout tl;
    tl.createLayout (a, (float) inner.getWidth());
    tl.draw (g, inner.toFloat());
}

} // namespace scui
