#include "Panels.h"

namespace gv::ui
{
static std::atomic<float>* raw (GhostVoiceProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id); }

// ------------------------------------------------------------------ Hero
HeroSection::HeroSection (GhostVoiceProcessor& p)
    : proc (p),
      modeSel (p.apvts, p.undoManager, pid::mode, col::cyan, 14.0f),
      pitch (p.apvts, pid::pitch, "Pitch", col::cyan, raw (p, pid::pitchSnap)),
      formant (p.apvts, pid::formant, "Formant", col::violet),
      link (p.apvts, pid::link, "Link", col::violet),
      snap (p.apvts, pid::pitchSnap, "Snap", col::cyan),
      latch (p.apvts, pid::midiLatch, "MIDI Latch", col::cyan),
      key (p.apvts, pid::key, "Key"),
      scale (p.apvts, pid::scale, "Scale"),
      retune (p.apvts, pid::retune, "Retune"),
      glide (p.apvts, pid::glide, "Glide", col::violet),
      robot (p.apvts, pid::robotNote, "Robot Note", col::violet),
      sens (p.apvts, pid::sensitivity, "Sensitivity"),
      range (p.apvts, p.undoManager, pid::range, col::cyan, 12.5f)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &modeSel, &pitch, &formant, &link, &snap, &latch, &display,
                                                                       &key, &scale, &retune, &glide, &robot, &sens, &range, &rangeCaption })
        addAndMakeVisible (c);
    rangeCaption.setText ("TRACKING RANGE", juce::dontSendNotification);
    rangeCaption.setFont (font (11.0f, true));
    rangeCaption.setBorderSize ({});
    rangeCaption.setColour (juce::Label::textColourId, col::dim);
    rangeCaption.setInterceptsMouseClicks (false, false);
    display.setTooltip ("Left: the note you are singing. Right: the note the voice is being moved to. The dot shows how many cents you are off.");
    setHelpId (display, "pitchDisplay");
}

void HeroSection::resized()
{
    // Coordinates are relative to the hero area (920 x 260, origin 16,64 of the editor => we use full-width local space).
    modeSel.setBounds (32 - 16, 10, 536, 34);
    pitch.setBounds (36 - 16, 54, 170, 196);
    formant.setBounds (394 - 16, 54, 170, 196);
    display.setBounds (216 - 16, 62, 168, 118);
    snap.setBounds (216 - 16, 196, 80, 30);
    link.setBounds (304 - 16, 196, 80, 30);
    // right card
    const int rx = 608 - 16;
    key.setBounds (rx, 14, 100, 42);
    scale.setBounds (rx + 108, 14, 176, 42);
    retune.setBounds (rx, 64, 94, 90);
    glide.setBounds (rx + 95, 64, 94, 90);
    robot.setBounds (rx + 190, 64, 94, 90);
    rangeCaption.setBounds (rx, 166, 170, 14);
    range.setBounds (rx, 182, 176, 30);
    latch.setBounds (rx, 222, 130, 28);
    sens.setBounds (rx + 190, 160, 94, 90);
}

void HeroSection::paint (juce::Graphics&) {}

void HeroSection::refreshEnabled (Mode m, bool harmonyUsed)
{
    const bool quant = m == Mode::Quantize, midi = m == Mode::Midi, rob = m == Mode::Robot;
    retune.setActive (quant || midi);
    glide.setActive (rob || midi);
    robot.setActive (rob);
    latch.setActive (midi);
    key.setActive (quant || harmonyUsed);
    scale.setActive (quant || harmonyUsed);
}

void HeroSection::updateTelemetry (Mode m) { display.update (proc.telemetry, m); }

// ------------------------------------------------------------------ Layers
LayersPanel::LayersPanel (GhostVoiceProcessor& p)
    : octDown (p.apvts, pid::octDown, "Octave Down"), octUp (p.apvts, pid::octUp, "Octave Up"),
      h1 (p.apvts, pid::harm1, "Interval", col::violet), h1l (p.apvts, pid::harm1Level, "Level", col::violet),
      h2 (p.apvts, pid::harm2, "Interval", col::violet), h2l (p.apvts, pid::harm2Level, "Level", col::violet),
      humanize (p.apvts, pid::humanize, "Humanize"), width (p.apvts, pid::width, "Width")
{
    for (auto* k : { &octDown, &octUp, &h1, &h1l, &h2, &h2l, &humanize, &width }) addAndMakeVisible (k);
}

void LayersPanel::resized()
{
    auto r = getLocalBounds().withTrimmedTop (26);
    const int cell = r.getWidth() / 8;
    Knob* ks[] = { &octDown, &octUp, &h1, &h1l, &h2, &h2l, &humanize, &width };
    for (int i = 0; i < 8; ++i)
        ks[i]->setBounds (r.getX() + cell * i + 6, r.getY(), cell - 12, r.getHeight());
}

void LayersPanel::paint (juce::Graphics& g)
{
    const int cell = getWidth() / 8;
    const char* titles[] = { "Octave voices", "Harmony 1", "Harmony 2", "Spread" };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (i == 1 || i == 2 ? col::violet : col::cyan);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String (titles[i]).toUpperCase(), cell * 2 * i + 8, 0, cell * 2 - 16, 16, juce::Justification::centred);
        g.setColour (col::cardEdge);
        g.drawLine ((float) cell * 2.0f * (float) i + 6.0f, 20.0f, (float) cell * 2.0f * (float) (i + 1) - 6.0f, 20.0f, 1.0f);
        if (i > 0) g.drawLine ((float) cell * 2.0f * (float) i, 4.0f, (float) cell * 2.0f * (float) i, (float) getHeight() - 8.0f, 1.0f);
    }
}

// ------------------------------------------------------------------ Character
CharacterPanel::CharacterPanel (GhostVoiceProcessor& p)
    : alpha (p.apvts, pid::alpha, "Alpha"), bend (p.apvts, pid::bend, "Bend", col::violet),
      harmonics (p.apvts, pid::harmonics, "Harmonics"), freeze (p.apvts, pid::freeze),
      len (p.apvts, p.undoManager, pid::freezeLen, col::cyan, 12.5f)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &alpha, &bend, &harmonics, &freeze, &len })
        addAndMakeVisible (c);
}

void CharacterPanel::resized()
{
    auto r = getLocalBounds();
    const int cell = 130;
    alpha.setBounds (10, 4, cell, r.getHeight() - 8);
    bend.setBounds (10 + cell + 10, 4, cell, r.getHeight() - 8);
    harmonics.setBounds (10 + 2 * (cell + 10), 4, cell, r.getHeight() - 8);
    auto right = r.withTrimmedLeft (10 + 3 * (cell + 10) + 20).reduced (4, 4);
    freeze.setBounds (right.removeFromLeft (170).withTrimmedBottom (4));
    right.removeFromLeft (20);
    len.setBounds (right.removeFromBottom (32));
    right.removeFromBottom (18);
}

void CharacterPanel::paint (juce::Graphics& g)
{
    const int x = 10 + 3 * 140 + 8;
    g.setColour (col::cardEdge);
    g.drawLine ((float) x, 6.0f, (float) x, (float) getHeight() - 8.0f, 1.0f);
    g.setColour (col::dim);
    g.setFont (font (11.0f, true));
    g.drawText ("FREEZE LENGTH  (HOST TEMPO)", len.getX(), len.getY() - 20, len.getWidth(), 16, juce::Justification::centredLeft);
    g.setFont (font (12.5f));
    g.setColour (col::dim.brighter (0.2f));
    g.drawFittedText ("Capture and loop the last slice of your voice. Short lengths stutter and chop, long lengths hold a pad.",
                      len.getX(), 10, len.getWidth(), 70, juce::Justification::topLeft, 4);
}

// ------------------------------------------------------------------ Output
OutputPanel::OutputPanel (GhostVoiceProcessor& p)
    : drive (p.apvts, pid::drive, "Drive", col::pink), lowCut (p.apvts, pid::lowCut, "Low Cut"),
      highCut (p.apvts, pid::highCut, "High Cut"), reverb (p.apvts, pid::reverb, "Reverb", col::violet),
      reverbSize (p.apvts, pid::reverbSize, "Size", col::violet), mix (p.apvts, pid::mix, "Mix", col::cyan),
      output (p.apvts, pid::output, "Output", col::cyan)
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { &inMeter, &outMeter, &drive, &lowCut, &highCut, &reverb, &reverbSize, &mix, &output })
        addAndMakeVisible (c);
}

void OutputPanel::resized()
{
    auto r = getLocalBounds().reduced (0, 2);
    inMeter.setBounds (r.removeFromLeft (44));
    outMeter.setBounds (r.removeFromRight (44));
    r.reduce (10, 0);
    const int cell = r.getWidth() / 7;
    Knob* ks[] = { &drive, &lowCut, &highCut, &reverb, &reverbSize, &mix, &output };
    for (int i = 0; i < 7; ++i)
        ks[i]->setBounds (r.getX() + cell * i + 6, r.getY(), cell - 12, r.getHeight());
}

// ------------------------------------------------------------------ Morph
MorphPanel::MorphPanel (GhostVoiceProcessor& p)
    : proc (p), enable (p.apvts, pid::morphOn, "Morph On", col::violet), attachment (p.apvts, pid::morph, morph)
{
    morph.setSliderStyle (juce::Slider::LinearHorizontal);
    morph.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    morph.setTooltip (GhostVoiceProcessor::getHelpText (pid::morph));
    setHelpId (morph, pid::morph);
    addAndMakeVisible (morph);
    addAndMakeVisible (enable);
    addAndMakeVisible (storeA);
    addAndMakeVisible (storeB);
    storeA.setTooltip ("Store the current sound as snapshot A (the 0% end of the morph).");
    storeB.setTooltip ("Store the current sound as snapshot B (the 100% end of the morph).");
    storeA.onClick = [this] { proc.storeSnapshot (0); refresh(); };
    storeB.onClick = [this] { proc.storeSnapshot (1); refresh(); };
    refresh();
}

void MorphPanel::refresh()
{
    const bool a = proc.hasSnapshot (0), b = proc.hasSnapshot (1);
    hasA = a; hasB = b;
    repaint();
    morph.setEnabled (enable.getToggleState());
    morph.setAlpha (enable.getToggleState() ? 1.0f : 0.4f);
}

void MorphPanel::resized()
{
    auto r = getLocalBounds();
    enable.setBounds (20, 6, 130, 30);
    storeA.setBounds (r.getWidth() - 20 - 380, 6, 180, 30);
    storeB.setBounds (r.getWidth() - 20 - 190, 6, 180, 30);
    morph.setBounds (60, 42, r.getWidth() - 120, 36);
}

void MorphPanel::paint (juce::Graphics& g)
{
    g.setFont (font (22.0f, true));
    g.setColour (hasA ? col::cyan : col::faint);
    g.drawText ("A", 18, 42, 36, 36, juce::Justification::centred);
    g.setColour (hasB ? col::violet : col::faint);
    g.drawText ("B", getWidth() - 54, 42, 36, 36, juce::Justification::centred);
    g.setFont (font (14.0f, true));
    g.setColour (morph.isEnabled() ? col::text : col::dim);
    g.drawText (morph.getTextFromValue (morph.getValue()), morph.getBounds().withY (76).withHeight (20), juce::Justification::centred);
    g.setFont (font (12.5f));
    g.setFont (font (12.5f));
    g.setColour (col::dim);
    g.drawFittedText (juce::String ("Snapshot A: ") + (hasA ? "stored" : "empty (the first A/B click stores it)")
                          + "     Snapshot B: " + (hasB ? "stored" : "empty"),
                      20, 98, getWidth() - 40, 18, juce::Justification::centredLeft, 1);
    g.drawFittedText ("Turn Morph On, store two sounds with A and B, then slide between them. The slider can be automated from your DAW for evolving effects.",
                      20, 118, getWidth() - 40, 30, juce::Justification::centredLeft, 2);
}
} // namespace gv::ui
