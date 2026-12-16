#include "PluginEditor.h"

namespace gv
{
using namespace ui;

// Root component laid out in a fixed 920 x 580 space and scaled to fit the editor window.
class GhostVoiceEditor::Content : public juce::Component
{
public:
    Content()
    {
        noise = juce::Image (juce::Image::ARGB, 128, 128, true);
        juce::Random rnd (0x6057);
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
                noise.setPixelAt (x, y, juce::Colour::fromFloatRGBA (1.0f, 1.0f, 1.0f, rnd.nextFloat() * 0.035f));
        setOpaque (true);
    }

    void setFooter (const juce::String& n, const juce::String& b) { footName = n; footBody = b; repaint (footerRect.toNearestInt()); }
    bool helpMode = false;

    void paint (juce::Graphics& g) override
    {
        auto all = getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (col::bg1, 0.0f, 0.0f, col::bg0, 0.0f, all.getBottom(), false));
        g.fillAll();
        g.setGradientFill (juce::ColourGradient (col::cyan.withAlpha (0.13f), 120.0f, 30.0f, col::cyan.withAlpha (0.0f), 120.0f, 520.0f, true));
        g.fillAll();
        g.setGradientFill (juce::ColourGradient (col::violet.withAlpha (0.15f), 820.0f, 560.0f, col::violet.withAlpha (0.0f), 820.0f, 100.0f, true));
        g.fillAll();
        // faint watermark ghost
        {
            juce::Path gp = ghostPath();
            gp.applyTransform (juce::AffineTransform::scale (330.0f, 360.0f).translated (300.0f, 60.0f));
            g.setColour (col::cyan.withAlpha (0.025f));
            g.fillPath (gp);
        }
        g.setTiledImageFill (noise, 0, 0, 1.0f);
        g.fillAll();

        drawCard (g, heroLeft, {}, col::cyan);
        drawCard (g, heroRight, {}, col::violet);
        drawCard (g, tabCard, {}, col::cyan);

        // footer
        g.setColour (juce::Colour (0xff080c1e));
        g.fillRoundedRectangle (footerRect, 10.0f);
        g.setColour (helpMode ? col::cyan.withAlpha (0.55f) : col::cardEdge);
        g.drawRoundedRectangle (footerRect.reduced (0.5f), 10.0f, 1.0f);
        auto f = footerRect.reduced (14.0f, 3.0f);
        if (footName.isNotEmpty())
        {
            g.setColour (col::cyan);
            g.setFont (font (13.0f, true));
            juce::GlyphArrangement ga;
            ga.addLineOfText (font (13.0f, true), footName, 0.0f, 0.0f);
            const int nw = juce::roundToInt (ga.getBoundingBox (0, -1, true).getWidth()) + 14;
            g.drawText (footName, f.removeFromLeft ((float) nw), juce::Justification::centredLeft);
            g.setColour (col::text);
            g.setFont (font (12.5f));
            g.drawFittedText (footBody, f.toNearestInt(), juce::Justification::centredLeft, 2, 1.0f);
        }
        else
        {
            g.setColour (col::dim);
            g.setFont (font (12.5f));
            g.drawText (helpMode ? "Help is on. Hover over any control to see what it does."
                                 : "Double-click a knob to reset it. Hold Ctrl or Cmd while dragging for fine control. Click ? for control help.",
                        f, juce::Justification::centredLeft);
        }
    }

    juce::Rectangle<float> heroLeft { 16, 64, 568, 260 }, heroRight { 596, 64, 308, 260 },
                           tabCard { 16, 364, 888, 166 }, footerRect { 16, 538, 888, 34 };
private:
    juce::Image noise;
    juce::String footName, footBody;
};

GhostVoiceEditor::GhostVoiceEditor (GhostVoiceProcessor& p) : juce::AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    modeRaw = proc.apvts.getRawParameterValue (pid::mode);
    harm1Raw = proc.apvts.getRawParameterValue (pid::harm1Level);
    harm2Raw = proc.apvts.getRawParameterValue (pid::harm2Level);

    content = std::make_unique<Content>();
    addAndMakeVisible (*content);
    content->setBounds (0, 0, baseW, baseH);
    tooltips.setLookAndFeel (&lnf);

    topBar = std::make_unique<TopBar> (proc);
    hero = std::make_unique<HeroSection> (proc);
    layers = std::make_unique<LayersPanel> (proc);
    character = std::make_unique<CharacterPanel> (proc);
    output = std::make_unique<OutputPanel> (proc);
    morph = std::make_unique<MorphPanel> (proc);
    hyperPanel = std::make_unique<HyperPanel> (proc);
    riserPanel = std::make_unique<RiserPanel> (proc);
    harmonizerPanel = std::make_unique<HarmonizerPanel> (proc);
    for (juce::Component* c : std::initializer_list<juce::Component*> { topBar.get(), hero.get(), layers.get(), character.get(), output.get(), morph.get(),
                                                                       hyperPanel.get(), riserPanel.get(), harmonizerPanel.get() })
        content->addAndMakeVisible (c);
    topBar->setBounds (0, 0, baseW, 56);
    hero->setBounds (16, 64, 888, 260);
    for (auto* c : std::initializer_list<juce::Component*> { layers.get(), character.get(), output.get(), morph.get(),
                                                            hyperPanel.get(), riserPanel.get(), harmonizerPanel.get() })
        c->setBounds (24, 372, 872, 150);

    const char* names[] = { "Layers", "Character", "Output", "Morph", "Hyper", "Riser", "Harmonizer" };
    const char* tips[] = { "Octave voices, harmonies, humanize and stereo width.",
                           "Alpha, Bend, Harmonics and the Freeze looper.",
                           "Drive, filters, reverb, mix, output level and meters.",
                           "Morph between two stored sounds, A and B.",
                           "Hyperpop chain: crush, shine and smash.",
                           "Pitch-riser swells: sweep the pitch and open up reverb and layers.",
                           "Harmonizer mode: chord shapes, lead snap and harmony formant." };
    for (int i = 0; i < 7; ++i)
    {
        auto& b = tabButtons[i];
        b.setButtonText (names[i]);
        b.setTooltip (tips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (77);
        b.getProperties().set ("accent", (int) (i == 3 ? col::violet : (i >= 4 ? col::pink : col::cyan)).getARGB());
        b.setBounds (16 + i * 112, 332, 106, 26);
        b.onClick = [this, i] { showTab (i); };
        content->addAndMakeVisible (b);
    }
    tabButtons[0].setToggleState (true, juce::dontSendNotification);
    showTab (0);

    topBar->onHelpToggled = [this] (bool on)
    {
        helpOn = on;
        content->helpMode = on;
        content->setFooter ({}, {});
    };
    proc.presets.onPresetChanged = [this] { topBar->refresh(); };

    content->addMouseListener (this, true);

    // size
    int w = (int) proc.apvts.state.getProperty ("uiWidth", baseW);
    w = juce::jlimit (644, 1840, w);
    setResizable (true, true);
    setResizeLimits (644, 406, 1840, 1160);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (w, juce::roundToInt ((double) w * baseH / baseW));
    ready = true;
    resized();
    timerCallback();
    startTimerHz (30);
}

GhostVoiceEditor::~GhostVoiceEditor()
{
    stopTimer();
    proc.presets.onPresetChanged = nullptr;
    content->removeMouseListener (this);
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void GhostVoiceEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content->setTransform (juce::AffineTransform::scale (s));
    content->setBounds (0, 0, baseW, baseH);
    if (ready) proc.apvts.state.setProperty ("uiWidth", getWidth(), nullptr);
}

void GhostVoiceEditor::showTab (int i)
{
    tab = i;
    layers->setVisible (i == 0);
    character->setVisible (i == 1);
    output->setVisible (i == 2);
    morph->setVisible (i == 3);
    hyperPanel->setVisible (i == 4);
    riserPanel->setVisible (i == 5);
    harmonizerPanel->setVisible (i == 6);
}

void GhostVoiceEditor::setFooter (const juce::String& name, const juce::String& body)
{
    content->setFooter (name, body);
}

void GhostVoiceEditor::mouseEnter (const juce::MouseEvent& e)
{
    if (! helpOn) return;
    auto* comp = e.originalComponent;
    auto id = findHelpId (comp);
    if (id.isEmpty() || id == hoverId) return;
    hoverId = id;
    juce::String name = id == "pitchDisplay" ? "Pitch display" : id;
    if (auto* prm = proc.apvts.getParameter (id)) name = prm->getName (40);
    auto body = GhostVoiceProcessor::getHelpText (id);
    if (comp != nullptr && ! comp->isEnabled())
        body << "  (Not used in the current mode.)";
    setFooter (name, body);
}

void GhostVoiceEditor::mouseExit (const juce::MouseEvent&)
{
    if (! helpOn || hoverId.isEmpty()) return;
    hoverId = {};
    setFooter ({}, {});
}

void GhostVoiceEditor::timerCallback()
{
    const int mode = juce::jlimit (0, 4, juce::roundToInt (modeRaw->load()));
    const bool harm = harm1Raw->load() > 0.5f || harm2Raw->load() > 0.5f;
    if (mode != lastMode || harm != lastHarm)
    {
        lastMode = mode; lastHarm = harm;
        hero->refreshEnabled ((Mode) mode, harm);
    }
    hero->updateTelemetry ((Mode) mode);
    output->tick (proc.telemetry.inputPeak.load(), proc.telemetry.outputPeak.load());

    freezePhase += 1.0f / 40.0f;
    if (freezePhase > 1.0f) freezePhase -= 1.0f;
    character->tick (freezePhase);
    riserPanel->tick (proc.telemetry.riserPhase.load());

    if ((tickCount++ % 3) == 0)
    {
        topBar->refresh();
        if (tab == 3) morph->refresh();
    }
}
} // namespace gv
