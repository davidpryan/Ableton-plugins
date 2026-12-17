#include "PluginEditor.h"

namespace
{
const juce::Colour bg { 0xff111318 }, panelC { 0xff1a1e25 }, line { 0xff313946 }, text { 0xffe6e9ef }, dim { 0xff8a93a3 },
                   accent { 0xff5ec8f2 }, warm { 0xffffb347 }, roomC { 0xff9d8cff }, green { 0xff56d68a }, red { 0xffff5d5d };
juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }
constexpr double kPlotSr = 48000.0;
float freqX (double f, juce::Rectangle<float> r) { return r.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * r.getWidth(); }
float dbY (double db, juce::Rectangle<float> r, float range) { return r.getCentreY() - (float) juce::jlimit (-1.0, 1.0, db / range) * r.getHeight() * 0.5f; }
}

HeadphoneRoomEditor::HeadphoneRoomEditor (HeadphoneRoomProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (960, 600);
    auto& a = proc.apvts;
    mode.addItemList ({ "Spatial: Off", "Spatial: Crossfeed", "Spatial: Speaker Room" }, 1);
    for (auto& pr : hr::profiles()) phone.addItem (pr.name, phone.getNumItems() + 1);
    for (int i = 0; i < hr::kNumTargets; ++i) target.addItem (juce::String ("Target: ") + hr::targetName (i), i + 1);
    for (auto& r : hr::rooms()) room.addItem (r.name, room.getNumItems() + 1);
    modeA = std::make_unique<CA> (a, "mode", mode);
    phoneA = std::make_unique<CA> (a, "phone", phone);
    targetA = std::make_unique<CA> (a, "target", target);
    roomA = std::make_unique<CA> (a, "room", room);
    headroomA = std::make_unique<BA> (a, "headroom", headroom);
    monoA = std::make_unique<BA> (a, "mono", mono);
    swapA = std::make_unique<BA> (a, "swap", swap);
    bypassA = std::make_unique<BA> (a, "bypass", bypass);
    setupKnob (amount, "amount", "Correction");
    setupKnob (bass, "bass", "Bass");
    setupKnob (presence, "presence", "Presence");
    setupKnob (air, "air", "Air");
    setupKnob (angle, "angle", "Angle");
    setupKnob (distance, "distance", "Distance");
    setupKnob (mix, "mix", "Room mix");
    setupKnob (xfeed, "xfeed", "Amount");
    setupKnob (xcut, "xcut", "Cutoff");
    setupKnob (output, "output", "Output");
    output.slider.setSliderStyle (juce::Slider::LinearHorizontal);
    output.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 18);
    output.slider.setColour (juce::Slider::trackColourId, accent);
    output.slider.setColour (juce::Slider::backgroundColourId, line);
    for (auto* c : std::initializer_list<juce::Component*> { &mode, &phone, &target, &room, &headroom, &mono, &swap, &bypass })
        addAndMakeVisible (*c);
    for (auto* t : { &headroom, &mono, &swap, &bypass })
        t->setColour (juce::ToggleButton::textColourId, text), t->setColour (juce::ToggleButton::tickColourId, accent);
    startTimerHz (30);
}

HeadphoneRoomEditor::~HeadphoneRoomEditor() { stopTimer(); }

void HeadphoneRoomEditor::setupKnob (Knob& k, const char* paramId, const juce::String& label)
{
    k.label = label;
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, line);
    k.slider.setColour (juce::Slider::thumbColourId, text);
    k.slider.setColour (juce::Slider::textBoxTextColourId, text);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    addAndMakeVisible (k.slider);
}

void HeadphoneRoomEditor::timerCallback()
{
    const int m = (int) proc.settings().mode;
    if (m != lastMode)
    {
        lastMode = m;
        for (auto* c : std::initializer_list<juce::Component*> { &room, &angle.slider, &distance.slider, &mix.slider }) c->setAlpha (m == 2 ? 1.f : 0.45f);
        for (auto* c : { &xfeed.slider, &xcut.slider }) c->setAlpha (m == 1 ? 1.f : 0.45f);
    }
    repaint();
}

void HeadphoneRoomEditor::resized()
{
    auto r = getLocalBounds().reduced (12, 10);
    auto top = r.removeFromTop (30);
    mode.setBounds (top.removeFromRight (210));
    r.removeFromTop (10);
    bottomArea = r.removeFromBottom (92);
    r.removeFromBottom (10);

    corrArea = r.removeFromLeft (r.getWidth() / 2 - 5);
    r.removeFromLeft (10);
    {
        auto c = corrArea.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (10);
        auto row = c.removeFromTop (26);
        phone.setBounds (row.removeFromLeft (row.getWidth() * 58 / 100)); row.removeFromLeft (8);
        target.setBounds (row);
        c.removeFromTop (8);
        auto knobs = c.removeFromBottom (96);
        c.removeFromBottom (6);
        curveArea = c;
        const int kw = knobs.getWidth() / 4;
        for (auto* k : { &amount, &bass, &presence, &air }) k->slider.setBounds (knobs.removeFromLeft (kw).withTrimmedTop (16).reduced (6, 0));
    }

    roomArea = r.removeFromTop (r.getHeight() - 150);
    r.removeFromTop (10);
    xfArea = r;
    {
        auto c = roomArea.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (10);
        auto side = c.removeFromRight (222);
        c.removeFromRight (8);
        diagramArea = c;
        room.setBounds (side.removeFromTop (26));
        side.removeFromTop (6);
        roomInfo = side.removeFromTop (54);
        auto knobs = side.removeFromBottom (std::min (side.getHeight(), 104));
        const int kw = knobs.getWidth() / 3;
        for (auto* k : { &angle, &distance, &mix }) k->slider.setBounds (knobs.removeFromLeft (kw).withTrimmedTop (16).reduced (2, 0));
    }
    {
        auto c = xfArea.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (8);
        auto knobs = c.removeFromRight (190);
        xfDiagram = c.withTrimmedRight (8);
        const int kw = knobs.getWidth() / 2;
        for (auto* k : { &xfeed, &xcut }) k->slider.setBounds (knobs.removeFromLeft (kw).withTrimmedTop (16).reduced (4, 0));
    }
    {
        auto c = bottomArea.reduced (14, 8).withTrimmedTop (18);
        output.slider.setBounds (c.removeFromLeft (200).withSizeKeepingCentre (200, 24).withTrimmedLeft (52));
        c.removeFromLeft (16);
        meterArea = c.removeFromLeft (220).withSizeKeepingCentre (220, 40);
        c.removeFromLeft (20);
        auto t = c.withSizeKeepingCentre (c.getWidth(), 26);
        for (auto* b : { &headroom, &mono, &swap, &bypass }) b->setBounds (t.removeFromLeft (b == &headroom ? 130 : 96));
    }
}

void HeadphoneRoomEditor::panel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, bool active) const
{
    g.setColour (panelC); g.fillRoundedRectangle (r.toFloat(), 6.f);
    g.setColour (active ? line : line.withAlpha (0.5f)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.f, 1.f);
    g.setColour (active ? dim : dim.withAlpha (0.5f)); g.setFont (font (11.f, true));
    g.drawText (title.toUpperCase(), r.getX() + 12, r.getY() + 6, r.getWidth() - 24, 16, juce::Justification::left);
}

void HeadphoneRoomEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const auto s = proc.settings();
    g.setColour (text); g.setFont (font (21.f, true));
    g.drawText ("Headphone Room", 14, 10, 200, 30, juce::Justification::left);
    g.setColour (dim); g.setFont (font (12.f));
    g.drawText ("mix on headphones like you would on speakers", 186, 15, 300, 20, juce::Justification::left);
    // monitoring-only reminder
    {
        auto b = juce::Rectangle<int> (getWidth() - 12 - 210 - 12 - 250, 12, 250, 26).toFloat();
        g.setColour (warm.withAlpha (0.14f)); g.fillRoundedRectangle (b, 5.f);
        g.setColour (warm); g.setFont (font (11.5f, true));
        g.drawText ("Monitoring only: bypass before bouncing", b.toNearestInt(), juce::Justification::centred);
    }

    panel (g, corrArea, "Headphone correction");
    drawCurve (g, curveArea, s);
    for (auto* k : { &amount, &bass, &presence, &air })
    {
        g.setColour (dim); g.setFont (font (11.f, true));
        g.drawText (k->label, k->slider.getBounds().withY (k->slider.getY() - 16).withHeight (14), juce::Justification::centred);
    }

    panel (g, roomArea, "Virtual speaker room", s.mode == hr::Mode::Room);
    drawRoom (g, diagramArea, s);
    for (auto* k : { &angle, &distance, &mix })
    {
        g.setColour (s.mode == hr::Mode::Room ? dim : dim.withAlpha (0.5f)); g.setFont (font (11.f, true));
        g.drawText (k->label, k->slider.getBounds().withY (k->slider.getY() - 16).withHeight (14), juce::Justification::centred);
    }
    {
        const auto geo = hr::makeGeometry (s.room.room, s.room.angleDeg, s.room.distance);
        const double itdMs = hr::woodworthItd (s.room.angleDeg * hr::kPi / 180.0) * 1000.0;
        g.setColour (s.mode == hr::Mode::Room ? dim : dim.withAlpha (0.5f)); g.setFont (font (11.5f));
        auto ri = roomInfo;
        g.drawText (juce::String (geo.room.width, 1) + " x " + juce::String (geo.room.depth, 1) + " x " + juce::String (geo.room.height, 1)
                        + " m, RT60 " + juce::String (geo.room.rt60, 2) + " s", ri.removeFromTop (17), juce::Justification::left);
        g.drawText ("Interaural delay " + juce::String (itdMs, 2) + " ms", ri.removeFromTop (17), juce::Justification::left);
        g.drawText ("Speakers at " + juce::String (geo.distance, 2) + " m" + (geo.distance < s.room.distance - 0.01f ? " (room limit)" : ""),
                    ri.removeFromTop (17), juce::Justification::left);
    }

    panel (g, xfArea, "Crossfeed", s.mode == hr::Mode::Crossfeed);
    drawCrossfeed (g, xfDiagram, s);
    for (auto* k : { &xfeed, &xcut })
    {
        g.setColour (s.mode == hr::Mode::Crossfeed ? dim : dim.withAlpha (0.5f)); g.setFont (font (11.f, true));
        g.drawText (k->label, k->slider.getBounds().withY (k->slider.getY() - 16).withHeight (14), juce::Justification::centred);
    }

    panel (g, bottomArea, "Output");
    g.setColour (dim); g.setFont (font (11.f, true));
    g.drawText (output.label, output.slider.getX() - 52, output.slider.getY(), 48, output.slider.getHeight(), juce::Justification::left);
    auto m = meterArea;
    drawMeter (g, m.removeFromTop (16), proc.ui.peakL.load());
    m.removeFromTop (8);
    drawMeter (g, m.removeFromTop (16), proc.ui.peakR.load());
    g.setColour (dim); g.setFont (font (11.f));
    const float hdb = proc.ui.headroomDb.load();
    g.drawText (s.autoHeadroom ? (hdb < -0.05f ? "Headroom " + juce::String (hdb, 1) + " dB (cancels the biggest boost)" : juce::String ("No boost: no headroom needed"))
                               : juce::String ("Auto headroom off: watch for clipping"),
                meterArea.getRight() + 20, bottomArea.getBottom() - 24, 420, 14, juce::Justification::left);
}

void HeadphoneRoomEditor::drawMeter (juce::Graphics& g, juce::Rectangle<int> r, float peak) const
{
    const float db = 20.f * std::log10 (std::max (peak, 1e-5f));
    const float frac = juce::jlimit (0.f, 1.f, (db + 60.f) / 63.f);
    g.setColour (line.withAlpha (0.6f)); g.fillRoundedRectangle (r.toFloat(), 3.f);
    g.setColour (db > -0.3f ? red : db > -6.f ? warm : green);
    g.fillRoundedRectangle (r.toFloat().withWidth (r.getWidth() * frac), 3.f);
}

void HeadphoneRoomEditor::drawCurve (juce::Graphics& g, juce::Rectangle<int> ri, const hr::Settings& s)
{
    g.setColour (bg.withAlpha (0.6f)); g.fillRoundedRectangle (ri.toFloat(), 4.f);
    auto r = ri.toFloat().reduced (6.f).withTrimmedLeft (24).withTrimmedBottom (14).withTrimmedTop (18);
    const float range = 12.f;
    g.setFont (font (10.f));
    for (float db : { -12.f, -6.f, 0.f, 6.f, 12.f })
    {
        const float y = dbY (db, r, range);
        g.setColour (line.withAlpha (std::abs (db) < 0.01f ? 1.f : 0.45f)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dim); g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) r.getX() - 26, (int) y - 6, 22, 12, juce::Justification::right);
    }
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = freqX (f, r);
        g.setColour (line.withAlpha (0.45f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), (int) x - 16, (int) r.getBottom() + 1, 32, 12, juce::Justification::centred);
    }
    juce::Path phoneP, corrP, resultP;
    for (int i = 0; i <= 200; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 200.0);
        const double ph = hr::profileDb (s.corr.profile, f, kPlotSr), co = hr::correctionDb (s.corr, f, kPlotSr);
        const float x = freqX (f, r);
        auto add = [&] (juce::Path& p, double db) { if (i == 0) p.startNewSubPath (x, dbY (db, r, range)); else p.lineTo (x, dbY (db, r, range)); };
        add (phoneP, ph); add (corrP, co); add (resultP, ph + co);
    }
    juce::Path dashed;
    const float dash[] = { 5.f, 4.f };
    juce::PathStrokeType (1.6f).createDashedStroke (dashed, phoneP, dash, 2);
    g.setColour (warm.withAlpha (0.85f)); g.fillPath (dashed);
    g.setColour (accent); g.strokePath (corrP, juce::PathStrokeType (2.f));
    g.setColour (text); g.strokePath (resultP, juce::PathStrokeType (2.2f));
    g.setFont (font (11.f, true));
    auto leg = ri.reduced (10, 4).removeFromTop (14);
    g.setColour (warm); g.drawText ("Headphone", leg.removeFromLeft (80), juce::Justification::left);
    g.setColour (accent); g.drawText ("Correction", leg.removeFromLeft (82), juce::Justification::left);
    g.setColour (text); g.drawText ("What you hear", leg.removeFromLeft (110), juce::Justification::left);
    g.setColour (dim); g.setFont (font (11.f));
    const auto& pr = hr::profiles()[(size_t) juce::jlimit (0, (int) hr::profiles().size() - 1, s.corr.profile)];
    g.drawFittedText (pr.blurb, ri.getX() + 30, (int) r.getBottom() - 30, ri.getWidth() - 40, 26, juce::Justification::bottomLeft, 2);
}

void HeadphoneRoomEditor::drawRoom (juce::Graphics& g, juce::Rectangle<int> ri, const hr::Settings& s)
{
    const bool active = s.mode == hr::Mode::Room;
    const auto geo = hr::makeGeometry (s.room.room, s.room.angleDeg, s.room.distance);
    auto area = ri.toFloat().reduced (8.f);
    const float scale = std::min (area.getWidth() / geo.room.width, area.getHeight() / geo.room.depth);
    const juce::Rectangle<float> rr (area.getCentreX() - geo.room.width * scale * 0.5f, area.getCentreY() - geo.room.depth * scale * 0.5f,
                                     geo.room.width * scale, geo.room.depth * scale);
    // room y (depth) grows upwards on screen: the speakers are at the top
    auto pt = [&] (double x, double y) { return juce::Point<float> (rr.getX() + (float) x * scale, rr.getBottom() - (float) y * scale); };
    const float alpha = active ? 1.f : 0.4f;
    g.setColour (bg.withAlpha (0.6f)); g.fillRect (rr);
    g.setColour (roomC.withAlpha (0.25f * alpha + 0.4f * geo.room.reflect * alpha)); g.drawRect (rr, 2.f);

    const auto L = pt (geo.listener.x, geo.listener.y);
    // first-order wall reflections (horizontal plane only: walls -x, +x, -y, +y)
    if (geo.room.reflect > 0.f)
        for (int sp = 0; sp < 2; ++sp)
            for (int w = 0; w < 4; ++w)
            {
                const auto& im = geo.image[sp][w];
                const double wallCoord = w == 0 ? 0.0 : w == 1 ? geo.room.width : w == 2 ? 0.0 : geo.room.depth;
                const double lc = w < 2 ? geo.listener.x : geo.listener.y, ic = w < 2 ? im.x : im.y;
                const double t = (wallCoord - lc) / (ic - lc);
                const auto hit = pt (geo.listener.x + (im.x - geo.listener.x) * t, geo.listener.y + (im.y - geo.listener.y) * t);
                const auto S = pt (geo.speaker[sp].x, geo.speaker[sp].y);
                g.setColour (warm.withAlpha (alpha * (0.12f + 0.55f * s.room.mix * geo.room.reflect)));
                juce::Path p; p.startNewSubPath (S); p.lineTo (hit); p.lineTo (L);
                g.strokePath (p, juce::PathStrokeType (1.f));
                g.fillEllipse (juce::Rectangle<float> (4.f, 4.f).withCentre (hit));
            }
    for (int sp = 0; sp < 2; ++sp)
    {
        const auto S = pt (geo.speaker[sp].x, geo.speaker[sp].y);
        g.setColour (accent.withAlpha (alpha)); g.drawLine ({ S, L }, 1.8f);
        // speaker box, turned towards the listener
        const float ang = std::atan2 (L.x - S.x, -(L.y - S.y));
        juce::Path box; box.addRoundedRectangle (-7.f, -9.f, 14.f, 18.f, 2.f);
        box.applyTransform (juce::AffineTransform::rotation (ang + juce::MathConstants<float>::pi).translated (S));
        g.setColour (text.withAlpha (alpha)); g.fillPath (box);
        g.setColour (bg); g.fillEllipse (juce::Rectangle<float> (6.f, 6.f).withCentre (S));
    }
    // head with nose and ears
    g.setColour (text.withAlpha (alpha));
    g.fillEllipse (juce::Rectangle<float> (18.f, 20.f).withCentre (L));
    juce::Path nose; nose.addTriangle (L.x - 4.f, L.y - 9.f, L.x + 4.f, L.y - 9.f, L.x, L.y - 15.f);
    g.fillPath (nose);
    g.fillEllipse (juce::Rectangle<float> (5.f, 8.f).withCentre ({ L.x - 10.f, L.y }));
    g.fillEllipse (juce::Rectangle<float> (5.f, 8.f).withCentre ({ L.x + 10.f, L.y }));
    // scale bar: 1 m
    g.setColour (dim.withAlpha (alpha)); g.setFont (font (10.f));
    g.drawLine (rr.getX() + 6.f, rr.getBottom() - 8.f, rr.getX() + 6.f + scale, rr.getBottom() - 8.f, 1.5f);
    g.drawText ("1 m", (int) rr.getX() + 6, (int) rr.getBottom() - 22, 40, 12, juce::Justification::left);

    if (! active)
    {
        auto msg = ri.withSizeKeepingCentre (std::min (ri.getWidth() - 10, 250), 44);
        g.setColour (panelC.withAlpha (0.92f)); g.fillRoundedRectangle (msg.toFloat(), 5.f);
        g.setColour (text.withAlpha (0.85f)); g.setFont (font (12.5f, true));
        g.drawFittedText ("Set Spatial to Speaker Room\nto hear this room", msg, juce::Justification::centred, 2);
    }
}

void HeadphoneRoomEditor::drawCrossfeed (juce::Graphics& g, juce::Rectangle<int> ri, const hr::Settings& s)
{
    const bool active = s.mode == hr::Mode::Crossfeed;
    const float a = active ? 1.f : 0.45f;
    g.setColour (bg.withAlpha (0.6f)); g.fillRoundedRectangle (ri.toFloat(), 4.f);
    // tiny response sketch: direct path (shelved) and cross path (low-passed) vs frequency
    auto r = ri.toFloat().reduced (8.f).withTrimmedTop (4).withTrimmedBottom (14);
    const double gFeed = hr::Crossfeed::feedGain (s.xfeedAmount);
    const float range = 30.f;
    auto y = [&] (double db) { return r.getY() + (float) juce::jlimit (0.0, 1.0, -db / range) * r.getHeight(); };
    g.setFont (font (10.f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        const float x = freqX (f, r);
        g.setColour (line.withAlpha (0.45f)); g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (dim.withAlpha (a)); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), (int) x - 16, (int) r.getBottom() + 1, 32, 12, juce::Justification::centred);
    }
    juce::Path direct, cross;
    const auto shelf = hr::design ({ hr::BandType::LowShelf, s.xfeedCutoff * 1.25f, 0.6f, (float) (20.0 * std::log10 (std::max (1e-3, 1.0 - gFeed))) }, kPlotSr);
    for (int i = 0; i <= 100; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 100.0);
        const double lpDb = -20.0 * std::log10 (1.0 + (f / s.xfeedCutoff) * (f / s.xfeedCutoff));   // two one-poles
        const double cDb = gFeed > 0 ? 20.0 * std::log10 (gFeed) + lpDb : -100.0;
        const float x = freqX (f, r);
        if (i == 0) { direct.startNewSubPath (x, y (shelf.magnitudeDb (f, kPlotSr))); cross.startNewSubPath (x, y (cDb)); }
        else { direct.lineTo (x, y (shelf.magnitudeDb (f, kPlotSr))); cross.lineTo (x, y (cDb)); }
    }
    g.saveState(); g.reduceClipRegion (r.toNearestInt());
    g.setColour (accent.withAlpha (a)); g.strokePath (direct, juce::PathStrokeType (2.f));
    g.setColour (warm.withAlpha (a)); g.strokePath (cross, juce::PathStrokeType (2.f));
    g.restoreState();
    g.setFont (font (11.f, true));
    const int ly = (int) (r.getY() + r.getHeight() * 0.3f);
    g.setColour (accent.withAlpha (a)); g.drawText ("Same ear", (int) r.getRight() - 120, ly, 116, 14, juce::Justification::right);
    g.setColour (warm.withAlpha (a)); g.drawText ("Opposite ear", (int) r.getRight() - 120, ly + 16, 116, 14, juce::Justification::right);
    g.setColour (dim.withAlpha (a)); g.setFont (font (11.f));
    g.drawText ("delayed 0.30 ms", (int) r.getRight() - 120, ly + 32, 116, 14, juce::Justification::right);
}
