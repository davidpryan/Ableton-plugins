#include "Widgets.h"
#include <map>

namespace tessera::ui
{

//==============================================================================
ParamCombo::ParamCombo (UiContext& c, PID p) : pid (p), ctx (c)
{
    const auto& s = spec (p);
    if (s.choices != nullptr) addItemList (*s.choices, 1);
    att = std::make_unique<ComboAttachment> (c.proc.getAPVTS(), s.id, *this);
    setTooltip (help::tooltipFor (p));
    setJustificationType (juce::Justification::centredLeft);
}

void ParamCombo::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (ctx.explain)
        {
            auto t = help::forParam (pid);
            const auto c = help::forChoice (pid, getSelectedItemIndex());
            if (c.isNotEmpty()) t << "\n\n" << getText() << ": " << c;
            ctx.explain (this, spec (pid).name, t);
        }
        return;
    }
    juce::ComboBox::mouseDown (e);
}

//==============================================================================
Pill::Pill (const juce::String& label, Style s, juce::Colour a) : juce::Button (label), style (s), accent (a)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (true);
}

void Pill::bind (UiContext& c, PID p)
{
    ctx = &c; pid = p;
    att = std::make_unique<ButtonAttachment> (c.proc.getAPVTS(), spec (p).id, *this);
    setTooltip (help::tooltipFor (p));
}

void Pill::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && ctx != nullptr && ctx->explain && pid != PID::Count)
    {
        ctx->explain (this, spec (pid).name, help::forParam (pid));
        return;
    }
    juce::Button::mouseDown (e);
}

void Pill::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    const bool en = isEnabled();
    const float a = en ? 1.0f : 0.4f;

    if (style == Style::Power)
    {
        const float d = juce::jmin (r.getWidth(), r.getHeight());
        auto c = juce::Rectangle<float> (d, d).withCentre (r.getCentre()).reduced (1.0f);
        g.setColour ((on ? accent.withAlpha (0.22f) : col::field).withMultipliedAlpha (a));
        g.fillEllipse (c);
        g.setColour ((on ? accent : (over ? col::edgeHi : col::edge)).withMultipliedAlpha (a));
        g.drawEllipse (c, 1.3f);
        juce::Path p;
        const auto ctr = c.getCentre();
        const float rad = c.getWidth() * 0.25f;
        p.addCentredArc (ctr.x, ctr.y, rad, rad, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        p.startNewSubPath (ctr.x, ctr.y - rad - 1.0f);
        p.lineTo (ctr.x, ctr.y - 1.0f);
        g.setColour ((on ? accent : col::textDim).withMultipliedAlpha (a));
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (style == Style::Led)
    {
        const float d = 8.0f;
        auto led = juce::Rectangle<float> (r.getX() + 3.0f, r.getCentreY() - d * 0.5f, d, d);
        if (on) { g.setColour (accent.withAlpha (0.25f * a)); g.fillEllipse (led.expanded (3.0f)); }
        g.setColour ((on ? accent : col::edgeHi).withMultipliedAlpha (a));
        g.fillEllipse (led);
        g.setColour ((on ? col::text : col::textDim).withMultipliedAlpha (a));
        g.setFont (uiFont (11.5f));
        g.drawText (getButtonText(), r.withTrimmedLeft (d + 9.0f), juce::Justification::centredLeft, true);
        if (hasKeyboardFocus (false)) { g.setColour (col::accent); g.drawRoundedRectangle (r, 4.0f, 1.0f); }
    }
    else
    {
        g.setColour ((on ? accent.withAlpha (0.28f) : (over ? col::panelHi : col::field)).withMultipliedAlpha (a));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour ((on ? accent : (hasKeyboardFocus (false) ? col::accent : col::edge)).withMultipliedAlpha (a));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour ((on ? juce::Colours::white : col::textDim).withMultipliedAlpha (a));
        if (down) g.setOpacity (0.8f);
        g.setFont (uiFont (11.5f, on));
        g.drawText (getButtonText(), r, juce::Justification::centred, true);
    }
}

//==============================================================================
static juce::Image makeChipImage (const juce::String& text, juce::Colour c, float scale, int w, int h)
{
    juce::Image img (juce::Image::ARGB, juce::roundToInt ((float) w * scale), juce::roundToInt ((float) h * scale), true);
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (scale));
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (2.0f);
    g.setColour (c.withAlpha (0.35f));
    g.fillRoundedRectangle (r.expanded (1.5f), 8.0f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.setFont (uiFont (12.0f, true));
    g.drawText (text, r, juce::Justification::centred);
    return img;
}

SourceChip::SourceChip (UiContext& c, ModSource s, const juce::String& t)
    : source (s), ctx (c), text (t.isEmpty() ? modSourceShortName (s) : t)
{
    setTooltip (modSourceName (s) + ": " + help::forModSource (s) + " Drag onto a knob to modulate it.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SourceChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto c = modSourceColour (source);
    g.setColour (selected ? c.withAlpha (0.9f) : (over ? c.withAlpha (0.28f) : c.withAlpha (0.14f)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (selected ? c : c.withAlpha (0.55f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    // grip dots to hint at dragging
    g.setColour (selected ? juce::Colours::black.withAlpha (0.5f) : c.withAlpha (0.8f));
    for (int i = 0; i < 3; ++i) g.fillEllipse (r.getX() + 5.0f, r.getCentreY() - 4.0f + (float) i * 3.5f, 1.8f, 1.8f);
    g.setColour (selected ? juce::Colours::black.withAlpha (0.9f) : col::text);
    g.setFont (uiFont (11.0f, true));
    g.drawText (text, r.withTrimmedLeft (8.0f), juce::Justification::centred, true);
}

void SourceChip::mouseDown (const juce::MouseEvent&) { dragging = false; }

void SourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5) return;
    if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragging = true;
        ctx.dragSource = (int) source;
        const float scale = (float) juce::Component::getApproximateScaleFactorForComponent (this)
                            * juce::Desktop::getInstance().getGlobalScaleFactor();
        const auto img = makeChipImage (modSourceShortName (source), modSourceColour (source), scale, 64, 26);
        dnd->startDragging ("modsrc:" + juce::String ((int) source), this, juce::ScaledImage (img, (double) scale));
    }
}

void SourceChip::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging && e.getDistanceFromDragStart() < 5 && onClick) onClick();
    dragging = false;
}

//==============================================================================
void addDestinationMenu (juce::PopupMenu& m, int firstId, int currentDest)
{
    std::vector<juce::String> order;
    std::map<juce::String, juce::PopupMenu> groups;
    for (const auto& s : paramSpecs())
    {
        if (! isModulatable (s.pid)) continue;
        const juce::String g (s.group);
        if (groups.find (g) == groups.end()) order.push_back (g);
        auto& sub = groups[g];
        sub.addItem (firstId + idx (s.pid), juce::String (s.name), true, currentDest == idx (s.pid));
    }
    for (auto& g : order)
        m.addSubMenu (g, groups[g]);
}

juce::String destinationName (int dest)
{
    return dest >= 0 && dest < kNumParams ? juce::String (spec ((PID) dest).name) : juce::String ("(none)");
}

//==============================================================================
ModKnob::ModKnob (UiContext& c, PID p, const juce::String& l)
    : Animated (c.hub, *this), ctx (c), pid (p), label (l)
{
    const auto& s = spec (p);
    if (label.isEmpty()) label = juce::String (s.name);
    modulatable = isModulatable (p);

    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setPopupMenuEnabled (false);
    setMouseDragSensitivity (180);
    setWantsKeyboardFocus (true);
    att = std::make_unique<SliderAttachment> (c.proc.getAPVTS(), s.id, *this);
    setDoubleClickReturnValue (true, s.defaultValue);
    bipolarKnob = getMinimum() < 0.0 && getMaximum() > 0.0;
    setTooltip (help::tooltipFor (p));
    reloadRoutes();
}

ModKnob::~ModKnob() = default;

juce::Rectangle<float> ModKnob::knobArea() const
{
    const float d = juce::jmin ((float) getWidth(), (float) getHeight() - 13.0f);
    return juce::Rectangle<float> (d, d).withCentre ({ (float) getWidth() * 0.5f, d * 0.5f + 0.5f });
}

bool ModKnob::hitRing (juce::Point<float> p) const
{
    const auto a = knobArea();
    return p.getDistanceFrom (a.getCentre()) >= a.getWidth() * 0.5f * 0.62f;
}

void ModKnob::reloadRoutes()
{
    auto& mm = ctx.proc.getModMatrix();
    seenVersion = mm.version.load();
    routes.clear();
    if (! modulatable) return;
    for (int slot : mm.findSlotsForDest (pid))
    {
        const auto s = mm.getSlot (slot);
        routes.push_back ({ slot, s.source, s.amount, s.bipolar, s.enabled });
    }
    bool found = false;
    for (auto& r : routes) if (r.slot == selectedSlot) found = true;
    if (! found) selectedSlot = routes.empty() ? -1 : routes.back().slot;
    repaint();
}

void ModKnob::setRouteAmount (int slot, float amount)
{
    auto& mm = ctx.proc.getModMatrix();
    auto s = mm.getSlot (slot);
    s.amount = juce::jlimit (-1.0f, 1.0f, amount);
    mm.setSlot (slot, s);
    reloadRoutes();
}

static void armLimits (float& lo, float& hi) { lo = juce::jlimit (0.0f, 1.0f, lo); hi = juce::jlimit (0.0f, 1.0f, hi); }

float ModKnob::modCentre (const Route& r, float base, float& lo, float& hi) const
{
    const bool bip = r.bipolar || modSourceIsBipolarByNature (r.src);
    const float a = r.amount;
    if (bip) { lo = base - std::abs (a); hi = base + std::abs (a); }
    else { lo = juce::jmin (base, base + a); hi = juce::jmax (base, base + a); }
    armLimits (lo, hi);
    return base;
}

void ModKnob::paint (juce::Graphics& g)
{
    const auto area = knobArea();
    const auto ctr = area.getCentre();
    const float R = area.getWidth() * 0.5f;
    const float r = R - 2.5f;
    const bool en = isEnabled() && ! dimmed;
    const float alpha = en ? 1.0f : 0.38f;
    const float norm = (float) valueToProportionOfLength (getValue());
    const float ang = startAngle + norm * (endAngle - startAngle);

    auto arc = [&] (float rad, float p0, float p1, juce::Colour c, float thick)
    {
        if (p1 < p0) std::swap (p0, p1);
        if (p1 - p0 < 0.002f) return;
        juce::Path p;
        p.addCentredArc (ctr.x, ctr.y, rad, rad, 0.0f, startAngle + p0 * (endAngle - startAngle), startAngle + p1 * (endAngle - startAngle), true);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    // drop-target glow while a mod source is being dragged
    if (ctx.dragSource >= 0 && modulatable)
    {
        const auto sc = modSourceColour ((ModSource) ctx.dragSource);
        const float pulse = 0.5f + 0.5f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.012f);
        g.setColour (sc.withAlpha (dropHover ? 0.35f : 0.10f + 0.10f * pulse));
        g.fillEllipse (area.expanded (3.0f));
        g.setColour (sc.withAlpha (dropHover ? 1.0f : 0.5f + 0.4f * pulse));
        g.drawEllipse (area.expanded (3.0f), dropHover ? 2.5f : 1.5f);
    }

    // track + value
    arc (r, 0.0f, 1.0f, juce::Colour (0xff0b0e12), 3.4f);
    arc (r, 0.0f, 1.0f, col::edge.withAlpha (0.8f), 1.2f);
    const float zeroP = bipolarKnob ? (float) valueToProportionOfLength (0.0) : 0.0f;
    const auto vc = (accent.withMultipliedAlpha (alpha));
    arc (r, bipolarKnob ? zeroP : 0.0f, norm, vc, 3.2f);

    // cap
    const float capR = r - 7.5f;
    g.setColour (juce::Colour (0xff0e1216));
    g.fillEllipse (ctr.x - capR - 1.0f, ctr.y - capR, capR * 2.0f + 2.0f, capR * 2.0f + 2.0f);
    juce::ColourGradient gr (col::panelHi.brighter (0.15f), ctr.x, ctr.y - capR, col::panel.darker (0.2f), ctr.x, ctr.y + capR, false);
    g.setGradientFill (gr);
    g.fillEllipse (ctr.x - capR, ctr.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (col::edgeHi.withAlpha (hovering ? 1.0f : 0.7f));
    g.drawEllipse (ctr.x - capR, ctr.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
    {
        const float ax = std::sin (ang), ay = -std::cos (ang);
        g.setColour ((en ? col::text : col::textDim).withAlpha (alpha));
        g.drawLine (ctr.x + ax * capR * 0.25f, ctr.y + ay * capR * 0.25f, ctr.x + ax * (capR - 1.5f), ctr.y + ay * (capR - 1.5f), 2.0f);
    }

    // modulation rings and live dot
    if (! routes.empty())
    {
        int j = 0;
        for (const auto& rt : routes)
        {
            float lo, hi;
            modCentre (rt, norm, lo, hi);
            const auto c = modSourceColour (rt.src);
            const bool sel = rt.slot == selectedSlot;
            arc (r - 5.0f - 2.6f * (float) juce::jmin (j, 3), lo, hi, c.withAlpha (! rt.enabled ? 0.25f : (sel ? 1.0f : 0.7f)), sel ? 2.4f : 1.8f);
            ++j;
        }
        const float mn = ctx.modNorm (pid);
        const float da = startAngle + juce::jlimit (0.0f, 1.0f, mn) * (endAngle - startAngle);
        const auto top = modSourceColour (routes.back().src);
        const float dx = ctr.x + std::sin (da) * r, dy = ctr.y - std::cos (da) * r;
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (dx - 3.4f, dy - 3.4f, 6.8f, 6.8f);
        g.setColour (top.brighter (0.4f));
        g.fillEllipse (dx - 2.4f, dy - 2.4f, 4.8f, 4.8f);
    }

    if (flash > 0)
    {
        const float k = (float) flash / 10.0f;
        g.setColour (accent.withAlpha (k * 0.8f));
        g.drawEllipse (area.expanded ((1.0f - k) * 10.0f), 2.0f);
    }

    if (hasKeyboardFocus (false))
    {
        g.setColour (col::accent.withAlpha (0.7f));
        g.drawEllipse (area.expanded (1.0f), 1.0f);
    }

    // label strip
    auto strip = juce::Rectangle<int> (0, getHeight() - 13, getWidth(), 13);
    chipRects.clear();
    const bool showValue = (isMouseButtonDown() || (hovering && routes.empty())) && ! modEditing;
    if (hovering && ! routes.empty() && ! isMouseButtonDown())
    {
        int total = 0;
        std::vector<int> widths;
        for (auto& rt : routes) { const int w = textWidth (uiFont (10.0f, true), modSourceShortName (rt.src)) + 8; widths.push_back (w); total += w + 2; }
        int x = juce::jmax (0, (getWidth() - total) / 2);
        for (size_t i = 0; i < routes.size(); ++i)
        {
            const auto c = modSourceColour (routes[i].src);
            auto cr = juce::Rectangle<int> (x, strip.getY() + 1, widths[(size_t) i], 11);
            g.setColour (routes[i].slot == selectedSlot ? c : c.withAlpha (0.35f));
            g.fillRoundedRectangle (cr.toFloat(), 4.0f);
            g.setColour (routes[i].slot == selectedSlot ? juce::Colours::black : col::text);
            g.setFont (uiFont (10.0f, true));
            g.drawText (modSourceShortName (routes[i].src), cr, juce::Justification::centred);
            chipRects.push_back ({ cr, routes[i].slot });
            x += widths[(size_t) i] + 2;
        }
    }
    else
    {
        g.setColour (showValue ? col::accent : (en ? col::textDim : col::textFaint));
        g.setFont (uiFont (showValue ? 11.5f : 11.0f, showValue));
        g.drawText (showValue ? ctx.paramText (pid) : label, strip, juce::Justification::centred, true);
    }
}

void ModKnob::valueChanged()
{
    juce::Slider::valueChanged();
    if (isMouseButtonDown() && ! modEditing && ctx.showValueBubble) ctx.showValueBubble (ctx.paramText (pid), this);
}

void ModKnob::mouseEnter (const juce::MouseEvent& e) { hovering = true; juce::Slider::mouseEnter (e); repaint(); }
void ModKnob::mouseExit (const juce::MouseEvent& e)  { hovering = false; juce::Slider::mouseExit (e); repaint(); }
void ModKnob::mouseMove (const juce::MouseEvent& e)  { juce::Slider::mouseMove (e); }

void ModKnob::mouseDown (const juce::MouseEvent& e)
{
    modEditing = false; baseActive = false;
    if (e.mods.isPopupMenu()) { showMenu(); return; }
    for (auto& cr : chipRects)
        if (cr.first.contains (e.getPosition())) { selectedSlot = cr.second; repaint(); modEditing = false; return; }

    const bool ring = ! routes.empty() && hitRing (e.position) && e.position.y < (float) getHeight() - 13.0f;
    if (modulatable && ! routes.empty() && selectedSlot >= 0 && (e.mods.isAltDown() || ring))
    {
        modEditing = true;
        for (auto& r : routes) if (r.slot == selectedSlot) modStartAmount = r.amount;
        return;
    }
    setMouseDragSensitivity ((e.mods.isCtrlDown() || e.mods.isCommandDown()) ? 1100 : 180);
    baseActive = true;
    juce::Slider::mouseDown (e);
}

void ModKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (modEditing)
    {
        const float a = juce::jlimit (-1.0f, 1.0f, modStartAmount - (float) e.getDistanceFromDragStartY() / (e.mods.isCtrlDown() || e.mods.isCommandDown() ? 600.0f : 150.0f));
        setRouteAmount (selectedSlot, a);
        if (ctx.showValueBubble)
            for (auto& r : routes)
                if (r.slot == selectedSlot)
                    ctx.showValueBubble (modSourceShortName (r.src) + "  " + juce::String (juce::roundToInt (a * 100.0f)) + "%", this);
        return;
    }
    if (! baseActive) return;
    setMouseDragSensitivity ((e.mods.isCtrlDown() || e.mods.isCommandDown()) ? 1100 : 180);
    juce::Slider::mouseDrag (e);
}

void ModKnob::mouseUp (const juce::MouseEvent& e)
{
    if (ctx.hideValueBubble) ctx.hideValueBubble();
    if (modEditing) { modEditing = false; repaint(); return; }
    if (! baseActive) return;
    baseActive = false;
    juce::Slider::mouseUp (e);
}

void ModKnob::showMenu()
{
    juce::PopupMenu m;
    if (modulatable)
    {
        if (! routes.empty())
        {
            m.addSectionHeader ("Modulation");
            int i = 0;
            for (auto& rt : routes)
            {
                juce::PopupMenu sub;
                sub.addItem (100 + i * 10 + 0, "Edit amount (Alt-drag)", true, rt.slot == selectedSlot);
                sub.addItem (100 + i * 10 + 1, "Bipolar", true, rt.bipolar);
                sub.addItem (100 + i * 10 + 2, "Enabled", true, rt.enabled);
                sub.addItem (100 + i * 10 + 3, "Remove");
                m.addSubMenu (modSourceName (rt.src) + "   " + juce::String (juce::roundToInt (rt.amount * 100.0f)) + "%", sub);
                ++i;
            }
            m.addItem (90, "Remove all modulation");
            m.addSeparator();
        }
        else
        {
            m.addSectionHeader ("Drag a source tab here to modulate");
        }
    }
    m.addItem (1, "Reset to default");
    m.addItem (2, "Explain this control");

    juce::Component::SafePointer<ModKnob> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self] (int result)
    {
        if (self == nullptr || result == 0) return;
        auto& k = *self;
        auto& mm = k.ctx.proc.getModMatrix();
        if (result == 1) { k.ctx.setPlainGesture (k.pid, spec (k.pid).defaultValue); return; }
        if (result == 2) { if (k.ctx.explain) k.ctx.explain (&k, spec (k.pid).name, help::forParam (k.pid)); return; }
        if (result == 90) { mm.removeRoutesFor (k.pid, ModSource::None); k.reloadRoutes(); return; }
        if (result >= 100)
        {
            const int i = (result - 100) / 10, act = (result - 100) % 10;
            if (i >= (int) k.routes.size()) return;
            const auto rt = k.routes[(size_t) i];
            auto s = mm.getSlot (rt.slot);
            if (act == 0) k.selectedSlot = rt.slot;
            else if (act == 1) { s.bipolar = ! s.bipolar; mm.setSlot (rt.slot, s); }
            else if (act == 2) { s.enabled = ! s.enabled; mm.setSlot (rt.slot, s); }
            else if (act == 3) { mm.removeRoutesFor (k.pid, rt.src); }
            k.reloadRoutes();
        }
    });
}

bool ModKnob::isInterestedInDragSource (const SourceDetails& d)
{
    ModSource s;
    return modulatable && parseModSourceDrag (d.description, s);
}

void ModKnob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    ModSource s;
    if (! parseModSourceDrag (d.description, s)) return;
    const int slot = ctx.proc.getModMatrix().addRoute (s, pid, 0.25f, modSourceIsBipolarByNature (s) ? true : false);
    if (slot >= 0) selectedSlot = slot;
    flash = 10;
    reloadRoutes();
}

void ModKnob::tick()
{
    if (ctx.proc.getModMatrix().version.load() != seenVersion) reloadRoutes();
    bool need = false;
    if (! routes.empty())
    {
        const float mn = ctx.modNorm (pid);
        if (std::abs (mn - lastMod) > 0.0015f) { lastMod = mn; need = true; }
    }
    if (ctx.dragSource >= 0 && modulatable) need = true;
    if (flash > 0) { --flash; need = true; }
    if (need) repaint();
}

} // namespace tessera::ui
