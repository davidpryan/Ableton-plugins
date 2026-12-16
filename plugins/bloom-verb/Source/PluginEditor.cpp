#include "PluginEditor.h"
#include <cmath>

namespace col = bloom::ui::col;
using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
// Value formatting
namespace
{
    enum class Unit { None, Pct, Ms, Sec, Hz, dB, St, Mult };

    Unit unitFor (const juce::String& id, double maxV)
    {
        namespace I = bloom::ids;
        static const char* pct[] = { I::mix, I::bloom, I::diffusion, I::modDepth, I::hiDamp, I::duck, I::width, I::age, I::erLevel,
                                     I::gravity, I::shim1, I::shim2, I::shimTone, I::irStretch, I::swellShape };
        for (auto* p : pct)
            if (id == p) return maxV > 100.0 ? Unit::None : Unit::Pct;
        if (id == I::predelay) return Unit::Ms;
        if (id == I::decay || id == I::swellTime || id == I::irLength) return maxV >= 200.0 ? Unit::Ms : Unit::Sec;
        if (id == I::modRate || id == I::lowCut || id == I::highCut) return Unit::Hz;
        if (id == I::output) return Unit::dB;
        if (id == I::bassMult) return Unit::Mult;
        if (id == I::pitch1 || id == I::pitch2) return Unit::St;
        return Unit::None;
    }

    juce::String formatValue (Unit u, double v, double maxV)
    {
        switch (u)
        {
            case Unit::Pct:  return juce::String (juce::roundToInt (maxV <= 1.0001 ? v * 100.0 : v)) + " %";
            case Unit::Ms:   { double ms = maxV <= 1.0001 ? v * 1000.0 : v; return juce::String (ms, ms < 10.0 ? 1 : 0) + " ms"; }
            case Unit::Sec:  return juce::String (v, v >= 10.0 ? 1 : 2) + " s";
            case Unit::Hz:   return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz"
                                                : juce::String (v, v < 10.0 ? 2 : 0) + " Hz";
            case Unit::dB:   return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " dB";
            case Unit::St:   { int n = juce::roundToInt (v); return (n > 0 ? "+" : "") + juce::String (n) + " st"; }
            case Unit::Mult: return juce::String (v, 2) + "x";
            default:         return juce::String (v, 2);
        }
    }

    double parseValue (Unit u, const juce::String& t, double maxV)
    {
        double v = t.retainCharacters ("-+.0123456789").getDoubleValue();
        const auto lower = t.toLowerCase();
        switch (u)
        {
            case Unit::Pct:  return maxV <= 1.0001 ? v / 100.0 : v;
            case Unit::Ms:   return maxV <= 1.0001 ? v / 1000.0 : v;
            case Unit::Sec:  return lower.contains ("ms") ? v / 1000.0 : v;
            case Unit::Hz:   return lower.contains ("k") ? v * 1000.0 : v;
            default:         return v;
        }
    }

    bool hasUnitText (const juce::String& s)
    {
        for (auto c : s) if (juce::CharacterFunctions::isLetter (c) || c == '%') return true;
        return false;
    }
}

//==============================================================================
struct BloomVerbAudioProcessorEditor::Knob : public juce::Component
{
    Knob (APVTS& apvts, const juce::String& id, const juce::String& label)
        : paramID (id), name (label)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 14);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (slider);
        attachment = std::make_unique<APVTS::SliderAttachment> (apvts, id, slider);

        if (auto* p = apvts.getParameter (id))
        {
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            const double maxV = slider.getMaximum();
            const Unit u = unitFor (id, maxV);
            if (u != Unit::None)
            {
                auto origText = slider.textFromValueFunction;
                const bool forceOwn = (u == Unit::St);
                slider.textFromValueFunction = [origText, u, maxV, forceOwn] (double v)
                {
                    if (! forceOwn && origText)
                    {
                        auto t = origText (v);
                        if (hasUnitText (t)) return t;
                    }
                    return formatValue (u, v, maxV);
                };
                slider.valueFromTextFunction = [u, maxV] (const juce::String& t) { return parseValue (u, t, maxV); };
                slider.updateText();
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions ((float) getHeight() * 0.125f, juce::Font::bold)));
        g.drawText (name.toUpperCase(), 0, 0, getWidth(), (int) ((float) getHeight() * 0.15f), juce::Justification::centred);
    }

    void resized() override
    {
        const int top = (int) ((float) getHeight() * 0.15f);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, getWidth(), juce::jmax (10, (int) ((float) getHeight() * 0.17f)));
        slider.setBounds (0, top, getWidth(), getHeight() - top);
    }

    juce::String paramID, name;
    juce::Slider slider;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

struct BloomVerbAudioProcessorEditor::Combo : public juce::Component
{
    Combo (APVTS& apvts, const juce::String& id, const juce::String& label) : name (label)
    {
        if (auto* p = apvts.getParameter (id))
            box.addItemList (p->getAllValueStrings(), 1);
        addAndMakeVisible (box);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, id, box);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions ((float) getHeight() * 0.14f, juce::Font::bold)));
        g.drawText (name.toUpperCase(), 0, 0, getWidth(), (int) ((float) getHeight() * 0.2f), juce::Justification::centred);
    }
    void resized() override
    {
        const int bh = (int) ((float) getHeight() * 0.34f);
        box.setBounds (getLocalBounds().withTrimmedTop ((int) ((float) getHeight() * 0.3f)).withHeight (bh).reduced (4, 0));
    }
    juce::String name;
    juce::ComboBox box;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

struct BloomVerbAudioProcessorEditor::Toggle : public juce::Component
{
    Toggle (APVTS& apvts, const juce::String& id, const juce::String& label, bool big)
    {
        button.setButtonText (label);
        if (big) button.getProperties().set ("style", "freeze");
        addAndMakeVisible (button);
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, id, button);
        big_ = big;
    }
    void resized() override
    {
        if (big_) button.setBounds (getLocalBounds());
        else      button.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth() - 6, juce::jmin (getHeight(), (int) ((float) getHeight() * 0.36f))));
    }
    bool big_ = false;
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

struct BloomVerbAudioProcessorEditor::Panel : public juce::Component
{
    Panel (const juce::String& t, juce::Colour c) : title (t), colour (c) { setInterceptsMouseClicks (false, true); }

    void add (juce::Component* c, int prefWidth)
    {
        items.push_back ({ c, prefWidth });
        addAndMakeVisible (c);
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float s = (float) getHeight() / 132.0f;
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 10.0f * s);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 10.0f * s, 1.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (14.0f * s, 11.0f * s, 4.0f * s, 12.0f * s, 2.0f * s);
        g.setFont (juce::Font (juce::FontOptions (13.0f * s, juce::Font::bold)));
        g.drawText (title.toUpperCase(), (int) (24.0f * s), (int) (6.0f * s), (int) (300.0f * s), (int) (22.0f * s), juce::Justification::centredLeft);
    }
    void resized() override
    {
        const float s = (float) getHeight() / 132.0f;
        float total = 0.0f;
        for (auto& i : items) total += (float) i.second * s;
        const float gap = 8.0f * s;
        total += gap * (float) juce::jmax (0, (int) items.size() - 1);
        float x = ((float) getWidth() - total) * 0.5f;
        const int y = (int) (26.0f * s), h = getHeight() - y - (int) (6.0f * s);
        for (auto& i : items)
        {
            const int w = (int) ((float) i.second * s);
            i.first->setBounds ((int) x, y, w, h);
            x += (float) w + gap;
        }
    }
    juce::String title;
    juce::Colour colour;
    std::vector<std::pair<juce::Component*, int>> items;
};

struct BloomVerbAudioProcessorEditor::PresetButton : public juce::TextButton
{
    std::function<void()> onLeft, onRight;
protected:
    void clicked (const juce::ModifierKeys& m) override
    {
        if (m.isPopupMenu()) { if (onRight) onRight(); }
        else if (onLeft) onLeft();
    }
};

struct BloomVerbAudioProcessorEditor::Meter : public juce::Component
{
    Meter (std::function<float()> f) : source (std::move (f)) { setInterceptsMouseClicks (false, false); }
    void tick()
    {
        const float t = source();
        level = t > level ? t : level * 0.85f + t * 0.15f;
        peak = level > peak ? level : peak * 0.97f;
        repaint();
    }
    static float toPos (float v)
    {
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -60.0f) + 60.0f) / 60.0f);
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::bg0);
        g.fillRoundedRectangle (r, 3.0f);
        const int n = 24;
        const float segH = r.getHeight() / (float) n;
        const float lv = toPos (level), pk = toPos (peak);
        for (int i = 0; i < n; ++i)
        {
            const float p = (float) (i + 1) / (float) n;
            auto seg = juce::Rectangle<float> (r.getX() + 2.0f, r.getBottom() - (float) (i + 1) * segH + 1.0f,
                                               r.getWidth() - 4.0f, segH - 2.0f);
            juce::Colour c = p > 0.92f ? col::hot : p > 0.75f ? col::warn : col::good;
            const bool lit = p <= lv || (p <= pk + 0.5f / (float) n && p > pk - 0.5f / (float) n);
            g.setColour (lit ? c : c.withAlpha (0.12f));
            g.fillRect (seg);
        }
    }
    std::function<float()> source;
    float level = 0.0f, peak = 0.0f;
};

struct BloomVerbAudioProcessorEditor::IrBox : public juce::Component
{
    IrBox()
    {
        load.setButtonText ("Load IR...");
        addAndMakeVisible (load);
        status.setJustificationType (juce::Justification::centred);
        status.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (status);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        load.setBounds (r.removeFromTop ((int) ((float) getHeight() * 0.42f)).reduced (6, 2));
        r.removeFromTop ((int) ((float) getHeight() * 0.06f));
        status.setBounds (r);
        status.setFont (juce::Font (juce::FontOptions ((float) getHeight() * 0.17f)));
    }
    juce::TextButton load;
    juce::Label status;
};

//------------------------------------------------------------------------------
struct BloomVerbAudioProcessorEditor::BloomView : public juce::Component
{
    BloomView (BloomVerbAudioProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }

    float norm (const char* id) const
    {
        if (auto* prm = proc.apvts.getParameter (id)) return prm->getValue();
        return 0.0f;
    }

    void tick (float dtSeconds)
    {
        const float o = proc.getOutputLevel(), i = proc.getInputLevel();
        outL = o > outL ? outL + (o - outL) * 0.6f : outL * 0.92f + o * 0.08f;
        inL  = i > inL  ? inL  + (i - i * 0.0f - inL) * 0.6f : inL * 0.92f + i * 0.08f;
        sizeN  = norm (bloom::ids::size);
        decayN = norm (bloom::ids::decay);
        shimN  = norm (bloom::ids::shim1);
        frozen = norm (bloom::ids::freeze) > 0.5f;
        mode = juce::roundToInt (proc.apvts.getRawParameterValue (bloom::ids::mode)->load());
        float speed = 0.30f - 0.24f * decayN + 0.25f * outL;
        if (frozen) speed *= 0.04f;
        phase = std::fmod (phase + speed * dtSeconds, 1.0f);
        rot += dtSeconds * (0.15f + 0.4f * shimN) * (frozen ? 0.1f : 1.0f);
        pulse += dtSeconds;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const float s = b.getWidth() / 320.0f;
        const auto accent = col::modeColour (mode);
        const auto second = accent.withRotatedHue (0.12f).brighter (0.2f);

        juce::ColourGradient bgGrad (col::bg1.brighter (0.05f), b.getCentreX(), b.getCentreY(), col::bg0, b.getX(), b.getY(), true);
        g.setGradientFill (bgGrad);
        g.fillRoundedRectangle (b, 12.0f * s);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f * s, 1.0f);

        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (b, 12.0f * s);
        g.reduceClipRegion (clip);

        const auto c = b.getCentre();
        const float maxR = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f * 0.97f;
        const float level = juce::jlimit (0.0f, 1.0f, outL * 1.6f);
        const float sizeScale = 0.55f + 0.45f * sizeN;

        // glow
        {
            const float gr = maxR * (0.4f + 0.5f * sizeN + 0.15f * level);
            juce::ColourGradient glow (accent.withAlpha (0.10f + 0.38f * level), c.x, c.y,
                                       accent.withAlpha (0.0f), c.x + gr, c.y, true);
            g.setGradientFill (glow);
            g.fillEllipse (c.x - gr, c.y - gr, gr * 2.0f, gr * 2.0f);
        }

        // petal rings
        const int rings = 9;
        const int petals = 6 + (int) std::round (shimN * 6.0f);
        for (int i = 0; i < rings; ++i)
        {
            const float t = std::fmod (phase + (float) i / (float) rings, 1.0f);
            const float r = maxR * (0.10f + 0.90f * t) * sizeScale;
            const float fade = std::pow (1.0f - t, 1.6f);
            const float amp = (0.04f + 0.10f * (1.0f - t)) * (0.6f + level + 0.4f * inL);
            const float dir = (i & 1) ? 1.0f : -1.0f;
            const float ph = rot * dir + (float) i * 0.7f;
            juce::Path p;
            const int pts = 72;
            for (int k = 0; k <= pts; ++k)
            {
                const float th = (float) k / (float) pts * juce::MathConstants<float>::twoPi;
                const float rr = r * (1.0f + amp * std::sin ((float) petals * th + ph));
                const float x = c.x + rr * std::sin (th), y = c.y - rr * std::cos (th);
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            p.closeSubPath();
            const float a = juce::jlimit (0.0f, 1.0f, fade * (0.12f + 0.85f * level + 0.25f));
            g.setColour (accent.interpolatedWith (second, t).withAlpha (a));
            g.strokePath (p, juce::PathStrokeType ((1.0f + 2.2f * fade) * s));
        }

        // core
        {
            const float cr = maxR * 0.07f * (1.0f + inL * 0.9f);
            juce::ColourGradient core (juce::Colours::white.withAlpha (0.9f), c.x, c.y, accent.withAlpha (0.0f), c.x + cr * 2.6f, c.y, true);
            g.setGradientFill (core);
            g.fillEllipse (c.x - cr * 2.6f, c.y - cr * 2.6f, cr * 5.2f, cr * 5.2f);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillEllipse (c.x - cr * 0.5f, c.y - cr * 0.5f, cr, cr);
        }

        // frost overlay
        if (frozen)
        {
            const float a = 0.55f + 0.15f * std::sin (pulse * 2.0f);
            g.setColour (col::ice.withAlpha (a));
            const float fr = maxR * 0.93f;
            juce::Path ring;
            ring.addEllipse (c.x - fr, c.y - fr, fr * 2.0f, fr * 2.0f);
            juce::Path dashed;
            const float dash[] = { 5.0f * s, 4.0f * s };
            juce::PathStrokeType (1.5f * s).createDashedStroke (dashed, ring, dash, 2);
            g.fillPath (dashed);
            for (int k = 0; k < 6; ++k)
            {
                const float th = (float) k * juce::MathConstants<float>::pi / 3.0f + 0.3f;
                g.drawLine (c.x + std::sin (th) * maxR * 0.2f, c.y - std::cos (th) * maxR * 0.2f,
                            c.x + std::sin (th) * maxR * 0.9f, c.y - std::cos (th) * maxR * 0.9f, 1.0f * s);
            }
        }
    }

    BloomVerbAudioProcessor& proc;
    float phase = 0.0f, rot = 0.0f, pulse = 0.0f, outL = 0.0f, inL = 0.0f, sizeN = 0.5f, decayN = 0.5f, shimN = 0.5f;
    bool frozen = false;
    int mode = 0;
};

//==============================================================================
BloomVerbAudioProcessorEditor::BloomVerbAudioProcessorEditor (BloomVerbAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setOpaque (true);

    // ---- header
    auto mkBtn = [this] (const juce::String& text) {
        auto b = std::make_unique<juce::TextButton> (text);
        addAndMakeVisible (*b);
        return b;
    };
    prevBtn = mkBtn ("<");   nextBtn = mkBtn (">");   saveBtn = mkBtn ("Save");
    abBtn   = mkBtn ("A");   copyBtn = mkBtn ("A>B"); undoBtn = mkBtn ("Undo");
    redoBtn = mkBtn ("Redo"); helpBtn = mkBtn ("? Help");
    presetBtn = std::make_unique<PresetButton>();
    addAndMakeVisible (*presetBtn);

    presetBtn->setButtonText (proc.presets.getCurrentName());
    presetBtn->onLeft  = [this] { showPresetMenu(); };
    presetBtn->onRight = [this] { showDeleteMenu(); };
    prevBtn->onClick = [this] { proc.presets.previous(); };
    nextBtn->onClick = [this] { proc.presets.next(); };
    saveBtn->onClick = [this] { promptSave(); };
    abBtn->onClick   = [this] { proc.toggleAB(); updateHeaderState(); };
    copyBtn->onClick = [this] { proc.copyToOtherSlot(); };
    undoBtn->onClick = [this] { proc.undoManager.undo(); };
    redoBtn->onClick = [this] { proc.undoManager.redo(); };
    helpBtn->setClickingTogglesState (true);
    helpBtn->onClick = [this] { helpOn = helpBtn->getToggleState(); repaint (statusArea()); };

    registerHelp (*presetBtn, "Presets", "Click to browse presets by category. Right-click to delete a user preset.");
    registerHelp (*prevBtn, "Previous preset", "Load the previous preset in the list.");
    registerHelp (*nextBtn, "Next preset", "Load the next preset in the list.");
    registerHelp (*saveBtn, "Save preset", "Save the current settings as a user preset.");
    registerHelp (*abBtn, "A/B compare", "Switch between two settings slots so you can compare changes.");
    registerHelp (*copyBtn, "Copy to other slot", "Copy the current settings into the other A/B slot.");
    registerHelp (*undoBtn, "Undo", "Undo the last parameter change.");
    registerHelp (*redoBtn, "Redo", "Redo the last undone parameter change.");
    registerHelp (*helpBtn, "Help", "Show a larger description of whatever control is under the mouse.");

    // ---- mode buttons
    auto* modeParam = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (bloom::ids::mode));
    for (int i = 0; i < bloom::numModes; ++i)
    {
        auto b = std::make_unique<juce::TextButton> (bloom::modeNames[i]);
        b->getProperties().set ("mode", i);
        b->onClick = [this, i] { if (modeAttach) modeAttach->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (*b);
        registerParam (*b, bloom::ids::mode);
        modeBtns.push_back (std::move (b));
    }
    if (modeParam != nullptr)
    {
        modeAttach = std::make_unique<juce::ParameterAttachment> (*modeParam,
                        [this] (float v) { setMode (juce::roundToInt (v)); }, &proc.undoManager);
    }

    // ---- core knobs
    auto* root = this;
    namespace I = bloom::ids;
    leftKnobs  = std::vector<Knob*>{ addKnob (*root, I::mix, "Mix"),       addKnob (*root, I::decay, "Decay"),   addKnob (*root, I::size, "Size"),
                   addKnob (*root, I::predelay, "Pre-Delay"), addKnob (*root, I::bloom, "Bloom"), addKnob (*root, I::diffusion, "Diffusion"),
                   addKnob (*root, I::modDepth, "Mod Depth"), addKnob (*root, I::modRate, "Mod Rate"), addKnob (*root, I::hiDamp, "Hi Damp") };
    rightKnobs = std::vector<Knob*>{ addKnob (*root, I::bassMult, "Bass Mult"), addKnob (*root, I::lowCut, "Low Cut"), addKnob (*root, I::highCut, "High Cut"),
                   addKnob (*root, I::duck, "Duck"),     addKnob (*root, I::width, "Width"),   addKnob (*root, I::output, "Output") };
    decayKnob = leftKnobs[1];
    sizeKnob  = leftKnobs[2];
    freezeToggle = addToggle (*root, I::freeze, "FREEZE");

    bloomView = new BloomView (proc);
    owned.emplace_back (bloomView);
    addAndMakeVisible (bloomView);
    inMeter  = new Meter ([this] { return proc.getInputLevel(); });
    outMeter = new Meter ([this] { return proc.getOutputLevel(); });
    owned.emplace_back (inMeter);
    owned.emplace_back (outMeter);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    // ---- mode panels
    for (int i = 0; i < bloom::numModes; ++i)
    {
        panels[i] = new Panel (juce::String (bloom::modeNames[i]) + " controls", col::modeColour (i));
        owned.emplace_back (panels[i]);
        addChildComponent (panels[i]);
    }
    // Shimmer
    panels[0]->add (addKnob (*panels[0], I::pitch1, "Pitch 1"), 110);
    panels[0]->add (addKnob (*panels[0], I::shim1, "Shimmer 1"), 110);
    panels[0]->add (addKnob (*panels[0], I::pitch2, "Pitch 2"), 110);
    panels[0]->add (addKnob (*panels[0], I::shim2, "Shimmer 2"), 110);
    panels[0]->add (addKnob (*panels[0], I::shimTone, "Tone"), 110);
    // Vintage
    panels[1]->add (addCombo (*panels[1], I::vintType, "Type"), 170);
    panels[1]->add (addKnob (*panels[1], I::age, "Age"), 110);
    // Natural
    panels[2]->add (addCombo (*panels[2], I::roomType, "Room"), 170);
    panels[2]->add (addKnob (*panels[2], I::erLevel, "Early Refl."), 110);
    // Space
    panels[3]->add (addKnob (*panels[3], I::gravity, "Gravity"), 110);
    panels[3]->add (addToggle (*panels[3], I::kill, "Kill (cut input)"), 170);
    // Convolution
    panels[4]->add (addCombo (*panels[4], I::irSelect, "Impulse Response"), 170);
    panels[4]->add (addKnob (*panels[4], I::irStretch, "Stretch"), 110);
    panels[4]->add (addKnob (*panels[4], I::irLength, "Length"), 110);
    irBox = new IrBox();
    owned.emplace_back (irBox);
    irBox->load.onClick = [this] { launchIRChooser(); };
    registerHelp (irBox->load, "Load IR", "Load your own impulse response audio file for convolution mode.");
    registerHelp (irBox->status, "Impulse response", "Shows the user impulse response file currently loaded.");
    panels[4]->add (irBox, 200);
    // Reverse
    swellTimeKnob = addKnob (*panels[5], I::swellTime, "Swell Time");
    panels[5]->add (swellTimeKnob, 110);
    panels[5]->add (addToggle (*panels[5], I::swellSync, "Sync to tempo"), 150);
    panels[5]->add (addCombo (*panels[5], I::swellDiv, "Division"), 130);
    panels[5]->add (addKnob (*panels[5], I::swellShape, "Shape"), 110);
    // ---- wave 2 classics
    // Plate
    panels[6]->add (addKnob (*panels[6], I::character, "Brightness"), 110);
    // Room
    panels[7]->add (addKnob (*panels[7], I::character, "Walls"), 110);
    panels[7]->add (addKnob (*panels[7], I::erLevel, "Early Refl."), 110);
    // Chamber
    panels[8]->add (addKnob (*panels[8], I::character, "Colour"), 110);
    panels[8]->add (addKnob (*panels[8], I::erLevel, "Early Refl."), 110);
    // Spring
    panels[9]->add (addCombo (*panels[9], I::springs, "Springs"), 150);
    panels[9]->add (addKnob (*panels[9], I::springTension, "Tension"), 110);
    panels[9]->add (addKnob (*panels[9], I::springDrip, "Drip"), 110);
    // Gated
    panels[10]->add (addCombo (*panels[10], I::gateShape, "Shape"), 150);
    panels[10]->add (addKnob (*panels[10], I::gateTime, "Gate Time"), 110);
    panels[10]->add (addKnob (*panels[10], I::gateThresh, "Threshold"), 110);
    // 80s Digital
    panels[11]->add (addCombo (*panels[11], I::digiType, "Program"), 170);
    panels[11]->add (addKnob (*panels[11], I::age, "Bits"), 110);
    // Huge Space
    panels[12]->add (addKnob (*panels[12], I::character, "Spread"), 110);
    panels[12]->add (addKnob (*panels[12], I::gravity, "Gravity"), 110);
    panels[12]->add (addToggle (*panels[12], I::kill, "Kill (cut input)"), 170);
    // Auto-Swell
    panels[13]->add (addKnob (*panels[13], I::autoRise, "Rise"), 110);
    panels[13]->add (addKnob (*panels[13], I::autoSens, "Sensitivity"), 110);
    panels[13]->add (addKnob (*panels[13], I::autoDry, "Dry Swell"), 110);

    addMouseListener (this, true);

    constrainer.setFixedAspectRatio (960.0 / 600.0);
    constrainer.setSizeLimits (720, 450, 1728, 1080);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (960, 600);

    if (modeAttach) modeAttach->sendInitialUpdate();
    updateHeaderState();
    startTimerHz (30);
}

BloomVerbAudioProcessorEditor::~BloomVerbAudioProcessorEditor()
{
    stopTimer();
    chooser.reset();
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
BloomVerbAudioProcessorEditor::Knob* BloomVerbAudioProcessorEditor::addKnob (juce::Component& parent, const char* id, const juce::String& label)
{
    auto* k = new Knob (proc.apvts, id, label);
    owned.emplace_back (k);
    parent.addAndMakeVisible (k);
    registerParam (*k, id);
    registerParam (k->slider, id);
    return k;
}

BloomVerbAudioProcessorEditor::Combo* BloomVerbAudioProcessorEditor::addCombo (juce::Component& parent, const char* id, const juce::String& label)
{
    auto* c = new Combo (proc.apvts, id, label);
    owned.emplace_back (c);
    parent.addAndMakeVisible (c);
    registerParam (*c, id);
    registerParam (c->box, id);
    return c;
}

BloomVerbAudioProcessorEditor::Toggle* BloomVerbAudioProcessorEditor::addToggle (juce::Component& parent, const char* id, const juce::String& label)
{
    const bool big = juce::String (id) == bloom::ids::freeze;
    auto* t = new Toggle (proc.apvts, id, label, big);
    owned.emplace_back (t);
    parent.addAndMakeVisible (t);
    registerParam (*t, id);
    registerParam (t->button, id);
    return t;
}

void BloomVerbAudioProcessorEditor::registerHelp (juce::Component& c, const juce::String& title, const juce::String& text)
{
    helpMap[&c] = { title, text };
    if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (&c))
        tc->setTooltip (text.isNotEmpty() ? title + ": " + text : title);
}

void BloomVerbAudioProcessorEditor::registerParam (juce::Component& c, const juce::String& paramID)
{
    juce::String title = paramID;
    if (auto* p = proc.apvts.getParameter (paramID)) title = p->getName (64);
    registerHelp (c, title, bloom::getParamHelp (paramID));
}

const BloomVerbAudioProcessorEditor::HelpInfo* BloomVerbAudioProcessorEditor::findHelp (juce::Component* c) const
{
    for (; c != nullptr && c != this; c = c->getParentComponent())
    {
        auto it = helpMap.find (c);
        if (it != helpMap.end()) return &it->second;
    }
    return nullptr;
}

void BloomVerbAudioProcessorEditor::mouseEnter (const juce::MouseEvent& e)
{
    if (auto* h = findHelp (e.eventComponent))
    {
        hovered = h;
        repaint (statusArea());
    }
}

void BloomVerbAudioProcessorEditor::mouseExit (const juce::MouseEvent& e)
{
    if (hovered != nullptr && findHelp (e.eventComponent) == hovered)
    {
        hovered = nullptr;
        repaint (statusArea());
    }
}

//==============================================================================
void BloomVerbAudioProcessorEditor::setMode (int m)
{
    currentMode = juce::jlimit (0, bloom::numModes - 1, m);
    laf.accent = col::modeColour (currentMode);
    for (int i = 0; i < bloom::numModes; ++i)
    {
        modeBtns[(size_t) i]->setToggleState (i == currentMode, juce::dontSendNotification);
        panels[i]->setVisible (i == currentMode);
    }
    const bool conv = currentMode == 4;
    decayKnob->setAlpha (conv ? 0.3f : 1.0f);
    sizeKnob->setAlpha (conv ? 0.3f : 1.0f);
    repaint();
}

void BloomVerbAudioProcessorEditor::updateHeaderState()
{
    abBtn->setButtonText (proc.isSlotB() ? "B" : "A");
    copyBtn->setButtonText (proc.isSlotB() ? "B>A" : "A>B");
}

void BloomVerbAudioProcessorEditor::timerCallback()
{
    bloomView->tick (1.0f / 30.0f);
    inMeter->tick();
    outMeter->tick();

    // preset name
    const auto idx = proc.presets.getCurrentIndex();
    auto name = proc.presets.getCurrentName();
    if (proc.presets.isModifiedSinceLoad()) name << " *";
    if (name != lastPresetText || idx != lastPresetIdx)
    {
        lastPresetText = name;
        lastPresetIdx = idx;
        presetBtn->setButtonText (name);
    }

    updateHeaderState();
    const bool cu = proc.undoManager.canUndo(), cr = proc.undoManager.canRedo();
    if (undoBtn->isEnabled() != cu) undoBtn->setEnabled (cu);
    if (redoBtn->isEnabled() != cr) redoBtn->setEnabled (cr);

    // swell time is irrelevant while tempo-synced
    const bool sync = proc.apvts.getRawParameterValue (bloom::ids::swellSync)->load() > 0.5f;
    if (swellTimeKnob->slider.isEnabled() == sync)
    {
        swellTimeKnob->slider.setEnabled (! sync);
        swellTimeKnob->setAlpha (sync ? 0.4f : 1.0f);
    }

    // IR status
    juce::String st;
    juce::Colour sc2 = col::textDim;
    if (proc.isIRBuilding())
    {
        static const char* dots[] = { "Building", "Building.", "Building..", "Building..." };
        st = dots[(juce::Time::getMillisecondCounter() / 300) % 4];
        sc2 = col::warn;
    }
    else
    {
        auto n = proc.getUserIRName();
        st = n.isNotEmpty() ? n : juce::String ("No user file loaded");
    }
    if (irBox->status.getText() != st) irBox->status.setText (st, juce::dontSendNotification);
    irBox->status.setColour (juce::Label::textColourId, sc2);
}

//==============================================================================
void BloomVerbAudioProcessorEditor::showPresetMenu()
{
    const auto& all = proc.presets.getAll();
    juce::StringArray cats;
    for (auto& p : all) cats.addIfNotAlreadyThere (p.category);

    juce::PopupMenu m;
    for (auto& cat : cats)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == cat)
                sub.addItem (1000 + (int) i, all[i].name, true, (int) i == proc.presets.getCurrentIndex());
        m.addSubMenu (cat, sub);
    }
    m.addSeparator();
    m.addItem (1, "Save current as user preset...");
    juce::PopupMenu del;
    bool anyUser = false;
    for (size_t i = 0; i < all.size(); ++i)
        if (! all[i].factory) { del.addItem (100000 + (int) i, all[i].name); anyUser = true; }
    if (anyUser) m.addSubMenu ("Delete user preset", del);

    juce::Component::SafePointer<BloomVerbAudioProcessorEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn.get()).withMinimumWidth (presetBtn->getWidth()),
        [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1) safe->promptSave();
            else if (r >= 100000)
            {
                const int idx = r - 100000;
                const auto nm = safe->proc.presets.getAll()[(size_t) idx].name;
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                  .withTitle ("Delete preset")
                                                  .withMessage ("Delete user preset \"" + nm + "\"?")
                                                  .withButton ("Delete").withButton ("Cancel"),
                    [safe, idx] (int res) { if (safe != nullptr && res == 1) safe->proc.presets.deleteUser (idx); });
            }
            else if (r >= 1000) safe->proc.presets.loadIndex (r - 1000);
        });
}

void BloomVerbAudioProcessorEditor::showDeleteMenu()
{
    const auto& all = proc.presets.getAll();
    juce::PopupMenu m;
    m.addSectionHeader ("Delete user preset");
    bool any = false;
    for (size_t i = 0; i < all.size(); ++i)
        if (! all[i].factory) { m.addItem (100000 + (int) i, all[i].name); any = true; }
    if (! any) m.addItem (-1, "(no user presets)", false);
    juce::Component::SafePointer<BloomVerbAudioProcessorEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn.get()),
        [safe] (int r)
        {
            if (safe == nullptr || r < 100000) return;
            const int idx = r - 100000;
            const auto nm = safe->proc.presets.getAll()[(size_t) idx].name;
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                              .withTitle ("Delete preset")
                                              .withMessage ("Delete user preset \"" + nm + "\"?")
                                              .withButton ("Delete").withButton ("Cancel"),
                [safe, idx] (int res) { if (safe != nullptr && res == 1) safe->proc.presets.deleteUser (idx); });
        });
}

void BloomVerbAudioProcessorEditor::promptSave()
{
    auto* w = new juce::AlertWindow ("Save Preset", "Enter a name for the preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName());
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<BloomVerbAudioProcessorEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r != 1 || safe == nullptr) return;
        const auto n = w->getTextEditorContents ("name").trim();
        if (n.isNotEmpty()) safe->proc.presets.saveUser (n, "User");
    }), true);
}

void BloomVerbAudioProcessorEditor::launchIRChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Select an impulse response",
                  juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                  "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    juce::Component::SafePointer<BloomVerbAudioProcessorEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (safe != nullptr && f.existsAsFile()) safe->proc.loadUserIR (f);
        });
}

//==============================================================================
juce::Rectangle<int> BloomVerbAudioProcessorEditor::sc (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / 960.0f;
    return { juce::roundToInt (x * s), juce::roundToInt (y * s), juce::roundToInt (w * s), juce::roundToInt (h * s) };
}

juce::Rectangle<int> BloomVerbAudioProcessorEditor::statusArea() const
{
    return sc (20, 536, 920, 56);
}

void BloomVerbAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / 960.0f;
    laf.scale = s;

    prevBtn->setBounds (sc (232, 13, 28, 28));
    presetBtn->setBounds (sc (264, 13, 232, 28));
    nextBtn->setBounds (sc (500, 13, 28, 28));
    saveBtn->setBounds (sc (534, 13, 54, 28));
    abBtn->setBounds (sc (620, 13, 36, 28));
    copyBtn->setBounds (sc (660, 13, 50, 28));
    undoBtn->setBounds (sc (722, 13, 58, 28));
    redoBtn->setBounds (sc (784, 13, 58, 28));
    helpBtn->setBounds (sc (858, 13, 82, 28));

    // two rows: the six original engines, then the eight wave 2 classics
    const float mw1 = (920.0f - 5.0f * 8.0f) / 6.0f, mw2 = (920.0f - 7.0f * 6.0f) / 8.0f;
    for (int i = 0; i < bloom::numModes; ++i)
    {
        if (i < 6) modeBtns[(size_t) i]->setBounds (sc (20.0f + (float) i * (mw1 + 8.0f), 60, mw1, 21));
        else       modeBtns[(size_t) i]->setBounds (sc (20.0f + (float) (i - 6) * (mw2 + 6.0f), 84, mw2, 21));
    }

    for (size_t i = 0; i < leftKnobs.size(); ++i)
        leftKnobs[i]->setBounds (sc (20.0f + (float) (i % 3) * 90.0f, 114.0f + (float) (i / 3) * 90.0f, 90, 90));
    for (size_t i = 0; i < rightKnobs.size(); ++i)
        rightKnobs[i]->setBounds (sc (670.0f + (float) (i % 3) * 90.0f, 114.0f + (float) (i / 3) * 90.0f, 90, 90));
    freezeToggle->setBounds (sc (674, 304, 262, 78));

    inMeter->setBounds (sc (298, 118, 14, 262));
    bloomView->setBounds (sc (320, 114, 320, 270));
    outMeter->setBounds (sc (648, 118, 14, 262));

    for (auto* p : panels)
        p->setBounds (sc (20, 396, 920, 132));
}

//==============================================================================
void BloomVerbAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / 960.0f;
    const auto accent = col::modeColour (currentMode);

    juce::ColourGradient bg (col::bg1, 0, 0, col::bg0, 0, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // header bar
    g.setColour (col::bg0.withAlpha (0.6f));
    g.fillRect (0.0f, 0.0f, (float) getWidth(), 54.0f * s);
    g.setColour (col::panelEdge);
    g.drawHorizontalLine (juce::roundToInt (54.0f * s), 0.0f, (float) getWidth());

    // logo: a small flower
    {
        const float cx = 34.0f * s, cy = 27.0f * s, pr = 7.5f * s;
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::pi / 3.0f;
            g.setColour (accent.withAlpha (0.55f));
            g.fillEllipse (cx + std::sin (a) * pr - pr * 0.55f, cy - std::cos (a) * pr - pr * 0.55f, pr * 1.1f, pr * 1.1f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillEllipse (cx - 3.0f * s, cy - 3.0f * s, 6.0f * s, 6.0f * s);
    }
    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (22.0f * s, juce::Font::bold)).withExtraKerningFactor (0.06f));
    g.drawFittedText ("BLOOM VERB", sc (58, 8, 170, 38), juce::Justification::centredLeft, 1, 0.8f);

    // status / help strip
    const auto strip = statusArea().toFloat();
    if (helpOn)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (strip, 10.0f * s);
        g.setColour (accent.withAlpha (0.6f));
        g.drawRoundedRectangle (strip.reduced (0.5f), 10.0f * s, 1.2f);
        auto inner = strip.reduced (14.0f * s, 6.0f * s);
        if (hovered != nullptr)
        {
            g.setColour (accent);
            g.setFont (juce::Font (juce::FontOptions (16.0f * s, juce::Font::bold)));
            g.drawText (hovered->title, inner.removeFromTop (20.0f * s).toNearestInt(), juce::Justification::centredLeft);
            g.setColour (col::text);
            g.setFont (juce::Font (juce::FontOptions (15.0f * s)));
            g.drawFittedText (hovered->text, inner.toNearestInt(), juce::Justification::topLeft, 2);
        }
        else
        {
            g.setColour (col::textDim);
            g.setFont (juce::Font (juce::FontOptions (15.0f * s)));
            g.drawText ("Help is on. Hover over any control to see what it does.", inner.toNearestInt(), juce::Justification::centredLeft);
        }
    }
    else if (hovered != nullptr)
    {
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions (12.5f * s)));
        g.drawFittedText (hovered->title + "  -  " + hovered->text, strip.toNearestInt().reduced (4, 0), juce::Justification::centredLeft, 2);
    }
}
