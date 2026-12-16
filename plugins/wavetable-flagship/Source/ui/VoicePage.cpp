#include "OtherPages.h"

namespace tessera::ui
{

VoicePage::VoicePage (UiContext& c)
    : Animated (c.hub, *this), ctx (c),
      poly (c, PID::polyphony, "Polyphony"), glide (c, PID::portaTime, "Glide Time"), glideCurve (c, PID::portaCurve, "Glide Curve"),
      bendUp (c, PID::bendUp, "Bend Up"), bendDown (c, PID::bendDown, "Bend Down"), velAmp (c, PID::velToAmp, "Vel > Amp"),
      drift (c, PID::voiceSpread, "Analog Drift"), tune (c, PID::masterTune, "Master Tune"),
      quality (c, PID::quality), masterVol (c, PID::masterVolume, "Master Volume"), bigScope (c),
      mode (c, PID::arpMode), rate (c, PID::arpDiv), velMode (c, PID::arpVelMode),
      octaves (c, PID::arpOctaves, "Octaves"), gate (c, PID::arpGate, "Gate"), swing (c, PID::arpSwing, "Swing"), steps (c, PID::arpSteps, "Pattern Length")
{
    mono.bind (c, PID::monoMode); legato.bind (c, PID::legato); glideAlways.bind (c, PID::portaAlways); mpe.bind (c, PID::mpeEnabled);
    arpOn.bind (c, PID::arpOn); latch.bind (c, PID::arpLatch);
    voicing.setTooltip (help::forGroup ("Voicing")); arp.setTooltip (help::forGroup ("Arp")); perf.setTooltip (help::forGroup ("Master"));
    for (auto* child : std::initializer_list<juce::Component*> { &voicing, &arp, &perf, &poly, &glide, &glideCurve, &bendUp, &bendDown, &velAmp, &drift, &tune,
                                                                &mono, &legato, &glideAlways, &mpe, &quality, &arpOn, &latch, &mode, &rate, &velMode,
                                                                &octaves, &gate, &swing, &steps, &cMode, &cRate, &cVel, &cQual, &cSteps, &stepView, &masterVol, &bigScope })
        addAndMakeVisible (child);
    arpOn.setAccent (col::accent);
}

static void knobCell (juce::Component& k, juce::Rectangle<int> cell)
{
    k.setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 104), juce::jmin (cell.getHeight(), 118)));
}

void VoicePage::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    auto left = r.removeFromLeft (620);
    r.removeFromLeft (8);
    voicing.setBounds (left.removeFromTop (410));
    left.removeFromTop (8);
    perf.setBounds (left);
    arp.setBounds (r);

    auto v = voicing.getBounds().reduced (16, 0).withTrimmedTop (36);
    layoutRow (v.removeFromTop (30), { &mono, &legato, &glideAlways, &mpe }, 10);
    v.removeFromTop (10);
    const int rowH = (v.getHeight() - 6) / 2;
    auto row1 = v.removeFromTop (rowH), row2 = v.removeFromBottom (rowH);
    const int cw = row1.getWidth() / 4;
    juce::Component* r1[4] = { &poly, &glide, &glideCurve, &velAmp };
    juce::Component* r2[4] = { &bendUp, &bendDown, &drift, &tune };
    for (int i = 0; i < 4; ++i)
    {
        knobCell (*r1[i], row1.withX (row1.getX() + i * cw).withWidth (cw));
        knobCell (*r2[i], row2.withX (row2.getX() + i * cw).withWidth (cw));
    }

    auto p = perf.getBounds().reduced (16, 0).withTrimmedTop (40);
    auto top = p.removeFromTop (28);
    cQual.setBounds (top.removeFromLeft (64));
    quality.setBounds (top.removeFromLeft (140));
    p.removeFromTop (8);
    knobCell (masterVol, p.removeFromLeft (110));
    p.removeFromLeft (8);
    bigScope.setBounds (p.reduced (0, 6).withTrimmedBottom (4));

    auto a = arp.getBounds().reduced (16, 0).withTrimmedTop (36);
    auto row = a.removeFromTop (30);
    arpOn.setBounds (row.removeFromLeft (110)); row.removeFromLeft (8);
    latch.setBounds (row.removeFromLeft (90));
    a.removeFromTop (12);
    auto crow = a.removeFromTop (14);
    auto combos = a.removeFromTop (26);
    const int w = (combos.getWidth() - 20) / 3;
    cMode.setBounds (crow.removeFromLeft (w)); crow.removeFromLeft (10);
    cRate.setBounds (crow.removeFromLeft (w)); crow.removeFromLeft (10);
    cVel.setBounds (crow);
    mode.setBounds (combos.removeFromLeft (w)); combos.removeFromLeft (10);
    rate.setBounds (combos.removeFromLeft (w)); combos.removeFromLeft (10);
    velMode.setBounds (combos);
    a.removeFromTop (14);
    auto krow = a.removeFromTop (150);
    const int kw = krow.getWidth() / 4;
    juce::Component* ks[4] = { &octaves, &gate, &swing, &steps };
    for (int i = 0; i < 4; ++i) knobCell (*ks[i], krow.withX (krow.getX() + i * kw).withWidth (kw));
    a.removeFromTop (10);
    cSteps.setBounds (a.removeFromTop (14));
    a.removeFromTop (6);
    stepView.setBounds (a.removeFromTop (juce::jmin (260, a.getHeight() - 16)));
}

void VoicePage::StepView::paint (juce::Graphics& g)
{
    // step indicator
    const int len = ctx.getInt (PID::arpSteps);
    const bool on = ctx.getBool (PID::arpOn);
    const int cur = on ? ctx.proc.getEngine().arp.currentStep.load (std::memory_order_relaxed) : -1;
    const float cw = (float) getWidth() / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        auto cell = juce::Rectangle<float> ((float) i * cw + 2.0f, 0.0f, cw - 4.0f, (float) getHeight());
        const bool inPattern = i < len;
        const bool lit = inPattern && cur >= 0 && (cur % juce::jmax (1, len)) == i;
        g.setColour (lit ? col::accent : (inPattern ? col::panelHi : col::field));
        g.fillRoundedRectangle (cell, 5.0f);
        if (inPattern && ! lit)
        {
            // gate length bar
            const float gh = cell.getHeight() * ctx.getPlain (PID::arpGate);
            g.setColour (col::accent.withAlpha (0.18f));
            g.fillRoundedRectangle (cell.withTop (cell.getBottom() - gh).reduced (3.0f, 0.0f).withTrimmedBottom (3.0f), 3.0f);
        }
        if (lit) { g.setColour (col::accent.withAlpha (0.25f)); g.fillRoundedRectangle (cell.expanded (3.0f), 7.0f); g.setColour (col::accent); g.fillRoundedRectangle (cell, 5.0f); }
        g.setColour (lit ? col::accent.brighter (0.4f) : col::edge);
        g.drawRoundedRectangle (cell.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (lit ? juce::Colours::black : (inPattern ? col::textDim : col::textFaint));
        g.setFont (uiFont (11.0f, lit));
        g.drawText (juce::String (i + 1), cell.withHeight (22.0f).translated (0.0f, 4.0f), juce::Justification::centred);
    }
}

void VoicePage::tick()
{
    const int len = ctx.getInt (PID::arpSteps);
    const bool on = ctx.getBool (PID::arpOn);
    const int cur = on ? ctx.proc.getEngine().arp.currentStep.load (std::memory_order_relaxed) : -1;
    if (cur != lastStep || len != lastLen || on != lastOn)
    {
        lastStep = cur; lastLen = len; lastOn = on;
        stepView.repaint();
    }
}

} // namespace tessera::ui
