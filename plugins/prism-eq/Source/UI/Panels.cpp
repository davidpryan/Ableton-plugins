#include "Panels.h"
#include "../Presets.h"

using namespace prism;
using namespace ui;

static void styleLabel (juce::Label& l, float size = 12.f, juce::Colour c = col::dim)
{
    l.setFont (juce::Font (juce::FontOptions (size))); l.setColour (juce::Label::textColourId, c);
}
static void styleSlider (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::LinearHorizontal);
    s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 28, 18);
    s.setColour (juce::Slider::thumbColourId, col::accent);
    s.setColour (juce::Slider::trackColourId, col::accent.withAlpha (0.5f));
}

// ================================================================ BandPanel
BandPanel::BandPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &on, &solo, &below, &autoThr, &sc, &type, &slope, &place, &dyn, &freq, &gain, &q, &thr, &range, &atk, &rel, &del, &hint })
        addAndMakeVisible (c);
    hint.setText ("Double-click the graph to add a band. Drag nodes to set frequency and gain, scroll to change Q, right-click for shapes, slopes, stereo placement and dynamics.", juce::dontSendNotification);
    hint.setJustificationType (juce::Justification::centred); styleLabel (hint, 13.f);
    del.onClick = [this]
    {
        if (band < 0) return;
        proc.undo.beginNewTransaction ("Delete band");
        if (auto* pr = proc.apvts.getParameter (params::bid (band, "on"))) { pr->beginChangeGesture(); pr->setValueNotifyingHost (0.f); pr->endChangeGesture(); }
        if ((int) proc.pc.solo->load() == band + 1) if (auto* sp = proc.apvts.getParameter ("solo")) sp->setValueNotifyingHost (0.f);
    };
    solo.onClick = [this]
    {
        if (band < 0) return;
        if (auto* sp = proc.apvts.getParameter ("solo")) { sp->beginChangeGesture(); sp->setValueNotifyingHost (sp->convertTo0to1 (solo.getToggleState() ? (float) (band + 1) : 0.f)); sp->endChangeGesture(); }
    };
    startTimerHz (20);
}

void BandPanel::setBand (int i)
{
    band = i;
    const bool has = i >= 0;
    for (auto* c : std::initializer_list<juce::Component*> { &on, &solo, &below, &autoThr, &sc, &type, &slope, &place, &dyn, &freq, &gain, &q, &thr, &range, &atk, &rel, &del })
        c->setVisible (has);
    hint.setVisible (! has);
    if (! has) { on.detach(); below.detach(); autoThr.detach(); sc.detach(); type.detach(); slope.detach(); place.detach(); dyn.detach(); freq.detach(); gain.detach(); q.detach(); thr.detach(); range.detach(); atk.detach(); rel.detach(); repaint(); return; }
    auto& a = proc.apvts;
    on.attach (a, params::bid (i, "on")); below.attach (a, params::bid (i, "below")); autoThr.attach (a, params::bid (i, "auto")); sc.attach (a, params::bid (i, "sc"));
    type.attach (a, params::bid (i, "type")); slope.attach (a, params::bid (i, "slope")); place.attach (a, params::bid (i, "place")); dyn.attach (a, params::bid (i, "dyn"));
    freq.attach (a, params::bid (i, "freq")); gain.attach (a, params::bid (i, "gain")); q.attach (a, params::bid (i, "q"));
    thr.attach (a, params::bid (i, "thr")); range.attach (a, params::bid (i, "range")); atk.attach (a, params::bid (i, "atk")); rel.attach (a, params::bid (i, "rel"));
    type.onChange = [this] { refreshEnabled(); };
    dyn.onChange = [this] { refreshEnabled(); };
    refreshEnabled();
    resized(); repaint();
}

void BandPanel::refreshEnabled()
{
    if (band < 0) return;
    const auto t = (BandType) juce::jlimit (0, kNumTypes - 1, (int) proc.pc.band[band].type->load());
    const int d = (int) proc.pc.band[band].dyn->load();
    gain.setEnabledLook (typeHasGain (t));
    slope.setEnabled (typeHasSlope (t)); slope.setAlpha (typeHasSlope (t) ? 1.f : 0.4f);
    const bool dynOn = d != 0;
    for (auto* k : { &thr, &range, &atk, &rel }) k->setEnabledLook (dynOn);
    below.setEnabled (dynOn); autoThr.setEnabled (d == 1); sc.setEnabled (d == 1);
    solo.setToggleState ((int) proc.pc.solo->load() == band + 1, juce::dontSendNotification);
}

void BandPanel::resized()
{
    hint.setBounds (getLocalBounds().reduced (60, 20));
    auto r = getLocalBounds().reduced (8, 6);
    auto top = r.removeFromTop (26);
    top.removeFromLeft (70);
    on.setBounds (top.removeFromLeft (46)); top.removeFromLeft (6);
    type.setBounds (top.removeFromLeft (120)); top.removeFromLeft (6);
    slope.setBounds (top.removeFromLeft (110)); top.removeFromLeft (6);
    place.setBounds (top.removeFromLeft (90)); top.removeFromLeft (6);
    solo.setBounds (top.removeFromLeft (52)); top.removeFromLeft (6);
    del.setBounds (top.removeFromLeft (60)); top.removeFromLeft (16);
    dyn.setBounds (top.removeFromLeft (100)); top.removeFromLeft (6);
    below.setBounds (top.removeFromLeft (56)); top.removeFromLeft (4);
    autoThr.setBounds (top.removeFromLeft (50)); top.removeFromLeft (4);
    sc.setBounds (top.removeFromLeft (64));
    r.removeFromTop (4);
    const int kw = juce::jmin (92, r.getWidth() / 9);
    for (auto* k : { &freq, &gain, &q }) k->setBounds (r.removeFromLeft (kw));
    r.removeFromLeft (20);
    for (auto* k : { &thr, &range, &atk, &rel }) k->setBounds (r.removeFromLeft (kw));
    r.removeFromLeft (10);
    meterArea = r.removeFromLeft (18).withTrimmedTop (18).withTrimmedBottom (18);
}

void BandPanel::paint (juce::Graphics& g)
{
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    if (band < 0) return;
    g.setColour (bandColour (band)); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 15.f, juce::Font::bold)));
    g.drawText ("Band " + juce::String (band + 1), 12, 8, 70, 22, juce::Justification::left);
    // dynamics section frame + detector meter
    const int d = (int) proc.pc.band[band].dyn->load();
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    if (d != 0)
    {
        const float lvl = proc.engine.getSlotDetectorDb (band);
        const float thrv = proc.pc.band[band].thr->load();
        const float v = juce::jlimit (0.f, 1.f, (lvl + 80.f) / 80.f), t = juce::jlimit (0.f, 1.f, (thrv + 80.f) / 80.f);
        auto m = meterArea.toFloat();
        g.setColour (col::bg); g.fillRoundedRectangle (m, 3.f);
        g.setColour (col::accent2.withAlpha (0.8f)); g.fillRoundedRectangle (m.withTrimmedTop (m.getHeight() * (1.f - v)), 3.f);
        g.setColour (juce::Colours::white); g.drawHorizontalLine ((int) (m.getBottom() - m.getHeight() * t), m.getX() - 3, m.getRight() + 3);
        g.setColour (col::dim); g.drawText ("Det", meterArea.translated (-4, -16).withHeight (14).withWidth (26), juce::Justification::left);
    }
}

// ================================================================ SmartPanel
SmartPanel::SmartPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &on, &group, &profile, &genre, &amount, &unmask, &learn, &clear, &suggest, &grp, &prio, &status, &grpLbl, &prioLbl })
        addAndMakeVisible (c);
    auto& a = proc.apvts;
    on.attach (a, "sm_on"); group.attach (a, "sm_group"); profile.attach (a, "sm_profile"); genre.attach (a, "sm_genre");
    amount.attach (a, "sm_amount"); unmask.attach (a, "sm_unmask");
    styleSlider (grp); styleSlider (prio);
    grpAtt = std::make_unique<juce::SliderParameterAttachment> (*a.getParameter ("grp"), grp, &proc.undo);
    prioAtt = std::make_unique<juce::SliderParameterAttachment> (*a.getParameter ("prio"), prio, &proc.undo);
    grpLbl.setText ("Group", juce::dontSendNotification); prioLbl.setText ("Priority", juce::dontSendNotification);
    styleLabel (grpLbl); styleLabel (prioLbl); styleLabel (status, 12.5f, col::text);
    learn.setClickingTogglesState (false);
    learn.onClick = [this]
    {
        if (proc.currentCapture() == PrismEqProcessor::CapSmart) proc.endCapture();
        else proc.beginCapture (PrismEqProcessor::CapSmart);
    };
    clear.onClick = [this] { proc.clearSmart(); };
    suggest.onClick = [this]
    {
        if (! proc.hasSmartData()) return;
        const int n = proc.applySuggestions (false);
        status.setText (n > 0 ? "Wrote " + juce::String (n) + " suggested bands into free slots (undo with Ctrl+Z)." : "No free band slots or nothing to suggest.", juce::dontSendNotification);
    };
    startTimerHz (10);
}
void SmartPanel::visibilityChanged() {}
void SmartPanel::timerCallback()
{
    const bool capt = proc.currentCapture() == PrismEqProcessor::CapSmart;
    learn.setButtonText (capt ? "Stop & analyse" : "Learn");
    learn.setToggleState (capt, juce::dontSendNotification);
    if (capt) status.setText ("Learning... play the track (" + juce::String (proc.analyzer.learnedSeconds(), 1) + " s captured, 10+ s is best)", juce::dontSendNotification);
    else if (proc.hasSmartData() && status.getText().isEmpty()) status.setText ("Curve ready. Amount scales it; Suggest writes editable bands.", juce::dontSendNotification);
    else if (! proc.hasSmartData() && status.getText().isEmpty()) status.setText ("Pick a profile, press Learn and play the audio.", juce::dontSendNotification);
    repaint();
}
void SmartPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto row1 = r.removeFromTop (26);
    on.setBounds (row1.removeFromLeft (120)); row1.removeFromLeft (8);
    profile.setBounds (row1.removeFromLeft (170)); row1.removeFromLeft (6);
    genre.setBounds (row1.removeFromLeft (140)); row1.removeFromLeft (14);
    learn.setBounds (row1.removeFromLeft (110)); row1.removeFromLeft (6);
    suggest.setBounds (row1.removeFromLeft (110)); row1.removeFromLeft (6);
    clear.setBounds (row1.removeFromLeft (60));
    r.removeFromTop (4);
    auto left = r.removeFromLeft (110); amount.setBounds (left);
    unmask.setBounds (r.removeFromLeft (100));
    r.removeFromLeft (10);
    auto col2 = r.removeFromLeft (260);
    group.setBounds (col2.removeFromTop (26)); col2.removeFromTop (4);
    auto gr = col2.removeFromTop (22); grpLbl.setBounds (gr.removeFromLeft (60)); grp.setBounds (gr);
    auto pr = col2.removeFromTop (22); prioLbl.setBounds (pr.removeFromLeft (60)); prio.setBounds (pr);
    r.removeFromLeft (10);
    status.setBounds (r);
}
void SmartPanel::paint (juce::Graphics& g) { g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f); }

// ================================================================ MatchPanel
MatchPanel::MatchPanel (PrismEqProcessor& p) : proc (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &on, &amount, &smooth, &capSrc, &capRef, &clear, &bake, &refFromSc, &status })
        addAndMakeVisible (c);
    on.attach (proc.apvts, "mt_on"); amount.attach (proc.apvts, "mt_amount"); smooth.attach (proc.apvts, "mt_smooth");
    refFromSc.setColour (juce::ToggleButton::textColourId, col::dim); refFromSc.setColour (juce::ToggleButton::tickColourId, col::accent);
    styleLabel (status, 12.5f, col::text);
    auto toggleCap = [this] (PrismEqProcessor::Capture c)
    {
        if (proc.currentCapture() == c) proc.endCapture();
        else { if (proc.currentCapture() != PrismEqProcessor::CapNone) proc.endCapture(); proc.beginCapture (c, c == PrismEqProcessor::CapMatchRef && refFromSc.getToggleState()); }
    };
    capSrc.onClick = [this, toggleCap] { toggleCap (PrismEqProcessor::CapMatchSource); };
    capRef.onClick = [this, toggleCap] { toggleCap (PrismEqProcessor::CapMatchRef); };
    clear.onClick = [this] { proc.clearMatch(); };
    bake.onClick = [this]
    {
        if (! (proc.hasMatchSource() && proc.hasMatchRef())) return;
        const int n = proc.applySuggestions (true);
        status.setText (n > 0 ? "Baked " + juce::String (n) + " editable bands from the match curve." : "No free band slots.", juce::dontSendNotification);
    };
    startTimerHz (10);
}
void MatchPanel::timerCallback()
{
    const auto c = proc.currentCapture();
    capSrc.setButtonText (c == PrismEqProcessor::CapMatchSource ? "Stop source" : "Capture Source");
    capRef.setButtonText (c == PrismEqProcessor::CapMatchRef ? "Stop reference" : "Capture Reference");
    capSrc.setToggleState (c == PrismEqProcessor::CapMatchSource, juce::dontSendNotification);
    capRef.setToggleState (c == PrismEqProcessor::CapMatchRef, juce::dontSendNotification);
    juce::String s;
    if (c == PrismEqProcessor::CapMatchSource || c == PrismEqProcessor::CapMatchRef) s = "Capturing... " + juce::String (proc.analyzer.learnedSeconds(), 1) + " s";
    else s = juce::String ("Source: ") + (proc.hasMatchSource() ? "captured" : "empty") + "   Reference: " + (proc.hasMatchRef() ? "captured" : "empty")
             + (proc.hasMatchSource() && proc.hasMatchRef() ? "   - matching active when On" : "   - capture both to build the curve");
    status.setText (s, juce::dontSendNotification);
}
void MatchPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto row = r.removeFromTop (26);
    on.setBounds (row.removeFromLeft (120)); row.removeFromLeft (10);
    capSrc.setBounds (row.removeFromLeft (130)); row.removeFromLeft (6);
    capRef.setBounds (row.removeFromLeft (150)); row.removeFromLeft (6);
    clear.setBounds (row.removeFromLeft (60)); row.removeFromLeft (6);
    bake.setBounds (row.removeFromLeft (110));
    r.removeFromTop (4);
    amount.setBounds (r.removeFromLeft (110)); smooth.setBounds (r.removeFromLeft (100)); r.removeFromLeft (12);
    refFromSc.setBounds (r.removeFromTop (22).removeFromLeft (260));
    status.setBounds (r.removeFromTop (24));
    r.removeFromTop (6);
}
void MatchPanel::paint (juce::Graphics& g)
{
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawFittedText ("1. Play the source track and press Capture Source.  2. Play the reference (or enable sidechain input) and press Capture Reference.  "
                      "3. Turn EQ Match On: a 20-band curve moves the source toward the reference. Bake turns it into regular bands you can edit.",
                      getLocalBounds().reduced (12).removeFromBottom (44), juce::Justification::topLeft, 3);
}

// ================================================================ SpacerBars / SpacerPanel
SpacerBars::SpacerBars (PrismEqProcessor& p) : proc (p) { startTimerHz (25); }
void SpacerBars::paintAt (const juce::MouseEvent& e)
{
    const float w = (float) getWidth() / kSpacerBands;
    const int b = juce::jlimit (0, kSpacerBands - 1, (int) (e.position.x / w));
    const float v = 100.f * juce::jlimit (0.f, 1.f, 1.f - (e.position.y - 4.f) / ((float) getHeight() - 8.f));
    if (last != b)
    {
        if (last >= 0) if (auto* p = proc.apvts.getParameter (params::sid (last))) p->endChangeGesture();
        if (auto* p = proc.apvts.getParameter (params::sid (b))) p->beginChangeGesture();
        last = b;
    }
    if (auto* p = proc.apvts.getParameter (params::sid (b))) p->setValueNotifyingHost (p->convertTo0to1 (v));
}
void SpacerBars::resetAll()
{
    for (int i = 0; i < kSpacerBands; ++i) if (auto* p = proc.apvts.getParameter (params::sid (i))) { p->beginChangeGesture(); p->setValueNotifyingHost (1.f); p->endChangeGesture(); }
}
void SpacerBars::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::bg); g.fillRoundedRectangle (r, 5.f);
    const float w = r.getWidth() / kSpacerBands;
    const float maxGr = juce::jmax (6.f, proc.pc.spDepth->load());
    for (int b = 0; b < kSpacerBands; ++b)
    {
        const float amt = proc.pc.spBand[b]->load() * 0.01f;
        const float x = r.getX() + b * w;
        auto bar = juce::Rectangle<float> (x + 1.5f, r.getY() + 4.f, w - 3.f, r.getHeight() - 8.f);
        g.setColour (col::panel2); g.fillRoundedRectangle (bar, 2.f);
        g.setColour (col::accent.withAlpha (0.35f)); g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1.f - amt)), 2.f);
        const float gr = juce::jlimit (0.f, 1.f, proc.engine.getSpacerGr (b) / maxGr);
        g.setColour (col::accent2.withAlpha (0.9f)); g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * gr), 2.f);
    }
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (9.5f)));
    for (int b : { 0, 8, 16, 24, 31 }) g.drawText (freqShort (spacerCenter (b)), (int) (r.getX() + b * w), (int) r.getBottom() - 12, 44, 11, juce::Justification::left);
}

SpacerPanel::SpacerPanel (PrismEqProcessor& p) : proc (p), bars (p)
{
    for (auto* c : std::initializer_list<juce::Component*> { &on, &amount, &depth, &thr, &range, &atk, &rel, &hp, &lp, &target, &scMode, &tl, &sl, &bars, &resetBars })
        addAndMakeVisible (c);
    auto& a = proc.apvts;
    on.attach (a, "sp_on"); amount.attach (a, "sp_amount"); depth.attach (a, "sp_depth"); thr.attach (a, "sp_thr"); range.attach (a, "sp_range");
    atk.attach (a, "sp_atk"); rel.attach (a, "sp_rel"); hp.attach (a, "sp_hp"); lp.attach (a, "sp_lp"); target.attach (a, "sp_target"); scMode.attach (a, "sp_scmode");
    styleLabel (tl); styleLabel (sl);
    resetBars.onClick = [this] { bars.resetAll(); };
    startTimerHz (5);
}
void SpacerPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (76);
    const int kw = juce::jmin (84, (top.getWidth() - 180) / 8);
    for (auto* k : { &amount, &depth, &thr, &range, &atk, &rel, &hp, &lp }) k->setBounds (top.removeFromLeft (kw));
    top.removeFromLeft (8);
    auto c = top.removeFromLeft (150);
    on.setBounds (c.removeFromTop (24)); c.removeFromTop (4);
    auto a1 = c.removeFromTop (20); tl.setBounds (a1.removeFromLeft (44)); target.setBounds (a1);
    c.removeFromTop (2);
    auto a2 = c.removeFromTop (20); sl.setBounds (a2.removeFromLeft (60)); scMode.setBounds (a2);
    r.removeFromTop (2);
    auto bottom = r.removeFromBottom (0);
    (void) bottom;
    top.removeFromLeft (10);
    resetBars.setBounds (top.removeFromLeft (90).withHeight (22));
    bars.setBounds (r);
}
void SpacerPanel::paint (juce::Graphics& g)
{
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    g.setColour (proc.scConnected.load() ? col::accent : col::warn);
    g.setFont (juce::Font (juce::FontOptions (11.5f)));
    g.drawText (proc.scConnected.load() ? "Sidechain connected" : "No sidechain: route a track into this plug-in's sidechain input", getWidth() - 360, 8, 350, 14, juce::Justification::right);
}

// ================================================================ InstancePanel
InstancePanel::InstancePanel (PrismEqProcessor& p, GraphView& gv) : proc (p), graph (gv)
{
    for (auto* c : std::initializer_list<juce::Component*> { &nameEd, &collisions, &grp, &prio, &grpLbl, &prioLbl, &nameLbl }) addAndMakeVisible (c);
    nameEd.setText (proc.getInstanceName(), false);
    nameEd.onTextChange = [this] { proc.setInstanceName (nameEd.getText()); };
    styleSlider (grp); styleSlider (prio);
    grpAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter ("grp"), grp, &proc.undo);
    prioAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter ("prio"), prio, &proc.undo);
    for (auto* l : { &grpLbl, &prioLbl, &nameLbl }) styleLabel (*l);
    collisions.setColour (juce::ToggleButton::textColourId, col::text); collisions.setColour (juce::ToggleButton::tickColourId, col::warn);
    collisions.onClick = [this] { graph.showCollisions = collisions.getToggleState(); };
    startTimerHz (4);
}
void InstancePanel::resized()
{
    auto r = getLocalBounds().reduced (10, 8);
    auto left = r.removeFromLeft (250);
    nameLbl.setBounds (left.removeFromTop (16)); nameEd.setBounds (left.removeFromTop (24)); left.removeFromTop (6);
    auto g1 = left.removeFromTop (22); grpLbl.setBounds (g1.removeFromLeft (60)); grp.setBounds (g1);
    auto g2 = left.removeFromTop (22); prioLbl.setBounds (g2.removeFromLeft (60)); prio.setBounds (g2);
    collisions.setBounds (left.removeFromTop (24));
    r.removeFromLeft (12);
    listArea = r;
}
void InstancePanel::mouseDown (const juce::MouseEvent& e)
{
    for (auto& rh : rowHit)
        if (rh.first.contains (e.getPosition()))
        {
            auto& v = graph.overlayInstances;
            auto it = std::find (v.begin(), v.end(), rh.second);
            if (it == v.end()) v.push_back (rh.second); else v.erase (it);
            repaint(); return;
        }
}
void InstancePanel::paint (juce::Graphics& g)
{
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.f);
    rowHit.clear();
    auto list = listArea;
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    g.drawText ("Other Prism EQ instances in this session (click to overlay their spectrum; same Group = masking-aware Smart EQ)", list.removeFromTop (16), juce::Justification::left);
    int n = 0;
    for (auto& inst : Registry::get().snapshot())
    {
        if (inst == proc.instance) continue;
        auto row = list.removeFromTop (22);
        if (row.getHeight() < 20) break;
        rowHit.push_back ({ row, inst->id });
        const bool shown = std::find (graph.overlayInstances.begin(), graph.overlayInstances.end(), inst->id) != graph.overlayInstances.end();
        g.setColour (shown ? col::accent.withAlpha (0.18f) : col::panel2); g.fillRoundedRectangle (row.toFloat().reduced (0.f, 1.f), 4.f);
        g.setColour (bandColour (inst->colour.load() + 3)); g.fillEllipse ((float) row.getX() + 6.f, (float) row.getCentreY() - 4.f, 8.f, 8.f);
        g.setColour (col::text); g.setFont (juce::Font (juce::FontOptions (12.f)));
        g.drawText (juce::String (Registry::get().getName (inst)), row.withTrimmedLeft (22).withWidth (200), juce::Justification::left);
        g.setColour (col::dim);
        g.drawText ("Group " + (inst->group.load() ? juce::String (inst->group.load()) : juce::String ("-")) + "   Priority " + juce::String (inst->priority.load()),
                    row.withTrimmedLeft (230).withWidth (200), juce::Justification::left);
        float mx = -200.f; for (auto& v : inst->level) mx = juce::jmax (mx, v.load());
        g.drawText (mx > -90.f ? "active" : "silent", row.withTrimmedLeft (430).withWidth (60), juce::Justification::left);
        ++n;
    }
    if (n == 0) { g.setColour (col::dim); g.drawText ("No other instances found. Add Prism EQ to other tracks (hosts that sandbox plug-ins cannot share them).", list, juce::Justification::centred); }
}
