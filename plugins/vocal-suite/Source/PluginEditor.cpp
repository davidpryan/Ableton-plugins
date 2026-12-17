#include "PluginEditor.h"
#include <cmath>

namespace vs
{
namespace
{
namespace col
{
    const juce::Colour bg0     { 0xff100e18 };
    const juce::Colour bg1     { 0xff1a1626 };
    const juce::Colour card    { 0xff1c1829 };
    const juce::Colour edge    { 0xff302a47 };
    const juce::Colour text    { 0xffece8f8 };
    const juce::Colour dim     { 0xff9189ad };
    const juce::Colour faint   { 0xff443d62 };
    const juce::Colour tune    { 0xffffb86b };   // amber
    const juce::Colour halo    { 0xffc79cff };   // lilac
    const juce::Colour chain   { 0xff6be0c3 };   // mint
    const juce::Colour space   { 0xff6bb8ff };   // sky
    const juce::Colour out     { 0xfff08fb0 };   // rose
}

juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

// A component tagged with a parameter id shows that parameter's help text in the footer.
void setHelpId (juce::Component& c, const juce::String& id) { c.getProperties().set ("helpId", id); }
juce::String findHelpId (juce::Component* c)
{
    for (; c != nullptr; c = c->getParentComponent())
        if (c->getProperties().contains ("helpId")) return c->getProperties()["helpId"].toString();
    return {};
}

juce::String noteName (float hz, float* centsOut)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
    const int n = juce::roundToInt (midi);
    if (centsOut != nullptr) *centsOut = (midi - (float) n) * 100.0f;
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

// ---------------------------------------------------------------- look and feel
class SuiteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SuiteLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, col::bg1);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::faint);
        setColour (juce::PopupMenu::highlightedTextColourId, col::text);
        setColour (juce::ComboBox::backgroundColourId, col::bg0);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::edge);
        setColour (juce::TextEditor::backgroundColourId, col::bg0);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::AlertWindow::backgroundColourId, col::bg1);
        setColour (juce::AlertWindow::textColourId, col::text);
        setColour (juce::TextButton::buttonColourId, col::faint);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TooltipWindow::backgroundColourId, col::bg1);
        setColour (juce::TooltipWindow::textColourId, col::text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto accent = juce::Colour ((juce::uint32) (int) s.getProperties().getWithDefault ("accent", (int) col::tune.getARGB()));
        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float d = std::min (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        const float r = d * 0.5f - 2.0f;
        const float ang = a0 + pos * (a1 - a0);

        g.setColour (col::bg0);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 1.0f, r - 1.0f, 0.0f, a0, a1, true);
        g.setColour (col::faint);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc starts at zero for bipolar knobs
        const auto& range = s.getNormalisableRange();
        const float zeroPos = (range.start < 0.0 && range.end > 0.0) ? (float) range.convertTo0to1 (0.0) : 0.0f;
        const float aZero = a0 + zeroPos * (a1 - a0);
        juce::Path val;
        val.addCentredArc (c.x, c.y, r - 1.0f, r - 1.0f, 0.0f, std::min (aZero, ang), std::max (aZero, ang), true);
        g.setColour (s.isEnabled() ? accent : col::dim);
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float ri = r - 7.0f;
        g.setColour (col::card.brighter (0.12f));
        g.fillEllipse (c.x - ri, c.y - ri, ri * 2.0f, ri * 2.0f);
        g.setColour (col::text);
        juce::Path tick;
        tick.addRoundedRectangle (-1.2f, -ri + 2.0f, 2.4f, ri * 0.5f, 1.0f);
        g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool) override
    {
        const auto accent = juce::Colour ((juce::uint32) (int) b.getProperties().getWithDefault ("accent", (int) col::tune.getARGB()));
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? accent.withAlpha (0.9f) : col::bg0);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? accent : (hi ? col::dim : col::edge));
        g.drawRoundedRectangle (r, 5.0f, 1.2f);
        g.setColour (on ? col::bg0 : col::text);
        g.setFont (font (12.5f, true));
        g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (col::bg0);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (box.hasKeyboardFocus (false) ? col::dim : col::edge);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        juce::Path arrow;
        const float cx = (float) w - 11.0f, cy = (float) h * 0.5f;
        arrow.addTriangle (cx - 3.5f, cy - 2.0f, cx + 3.5f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (col::dim);
        g.fillPath (arrow);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override { l.setBounds (6, 1, box.getWidth() - 22, box.getHeight() - 2); l.setFont (font (13.0f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f, true); }
    juce::Font getLabelFont (juce::Label&) override { return font (13.0f); }
};

// ---------------------------------------------------------------- widgets
using APVTS = juce::AudioProcessorValueTreeState;

class Knob : public juce::Component
{
public:
    Knob (APVTS& apvts, const char* id, const juce::String& cap, juce::Colour accent)
        : caption (cap), attachment (apvts, id, slider)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.getProperties().set ("accent", (int) accent.getARGB());
        slider.setDoubleClickReturnValue (true, apvts.getParameter (id)->convertFrom0to1 (apvts.getParameter (id)->getDefaultValue()));
        slider.setMouseDragSensitivity (180);
        slider.onValueChange = [this] { repaint(); };
        slider.onDragStart = [this] { dragging = true; repaint(); };
        slider.onDragEnd = [this] { dragging = false; repaint(); };
        addAndMakeVisible (slider);
        setHelpId (*this, id);
        addMouseListener (this, true);
    }
    void resized() override { slider.setBounds (getLocalBounds().withTrimmedBottom (16)); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void paint (juce::Graphics& g) override
    {
        g.setFont (font (12.0f, hover || dragging));
        g.setColour (hover || dragging ? col::text : col::dim);
        auto r = getLocalBounds().removeFromBottom (16);
        g.drawText (hover || dragging ? slider.getTextFromValue (slider.getValue()) : caption, r, juce::Justification::centred);
    }
    juce::Slider slider;
private:
    juce::String caption;
    bool hover = false, dragging = false;
    APVTS::SliderAttachment attachment;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (APVTS& apvts, const char* id, const juce::String& label, juce::Colour accent)
        : attachment (apvts, id, *this)
    {
        setButtonText (label);
        getProperties().set ("accent", (int) accent.getARGB());
        setHelpId (*this, id);
    }
private:
    APVTS::ButtonAttachment attachment;
};

class Choice : public juce::Component
{
public:
    Choice (APVTS& apvts, const char* id, const juce::String& cap) : caption (cap)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id));
        combo.addItemList (p->choices, 1);
        combo.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (combo);
        // attach after the items exist so the initial selection is shown
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, id, combo);
        setHelpId (*this, id);
    }
    void resized() override { combo.setBounds (getLocalBounds().withTrimmedTop (caption.isEmpty() ? 0 : 14)); }
    void paint (juce::Graphics& g) override
    {
        if (caption.isEmpty()) return;
        g.setFont (font (11.0f)); g.setColour (col::dim);
        g.drawText (caption, getLocalBounds().removeFromTop (13), juce::Justification::centredLeft);
    }
    juce::ComboBox combo;
private:
    juce::String caption;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// Two-way selector for a choice parameter (Scale / MIDI)
class Segmented : public juce::Component
{
public:
    Segmented (APVTS& apvts, const char* id, juce::Colour accentColour)
        : accent (accentColour), param (*apvts.getParameter (id)),
          attachment (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); })
    {
        items = dynamic_cast<juce::AudioParameterChoice&> (param).choices;
        attachment.sendInitialUpdate();
        setHelpId (*this, id);
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::bg0); g.fillRoundedRectangle (r, 5.0f);
        const float w = r.getWidth() / (float) items.size();
        for (int i = 0; i < items.size(); ++i)
        {
            auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
            if (i == selected) { g.setColour (accent); g.fillRoundedRectangle (cell, 4.0f); }
            g.setColour (i == selected ? col::bg0 : col::text);
            g.setFont (font (12.5f, true));
            g.drawText (items[i], cell.toNearestInt(), juce::Justification::centred);
        }
        g.setColour (col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = juce::jlimit (0, items.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) items.size())));
        attachment.setValueAsCompleteGesture (param.convertFrom0to1 ((float) i / (float) std::max (1, items.size() - 1)));
    }
private:
    juce::StringArray items;
    juce::Colour accent;
    int selected = 0;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment attachment;
};

// Detected note, target note and a cents needle
class Tuner : public juce::Component
{
public:
    void update (float detHz, float tgtHz)
    {
        const bool v = detHz > 0.0f;
        juce::String d, t; float c = 0.0f, tc = 0.0f;
        if (v) { d = noteName (detHz, &c); t = noteName (tgtHz > 0 ? tgtHz : detHz, &tc); }
        if (v != voiced || d != det || t != tgt || std::abs (c - cents) > 0.5f)
        {
            voiced = v; det = d; tgt = t; cents = c; repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::bg0); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (font (11.0f)); g.setColour (col::dim);
        g.drawText ("SUNG", r.removeFromTop (16).reduced (8, 2).toNearestInt(), juce::Justification::centredLeft);
        auto top = r.removeFromTop (34);
        g.setFont (font (28.0f, true));
        g.setColour (voiced ? col::text : col::faint);
        g.drawText (voiced ? det : juce::String ("--"), top.toNearestInt(), juce::Justification::centred);
        // cents needle
        auto bar = r.removeFromTop (14).reduced (10, 4);
        g.setColour (col::faint); g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (col::dim); g.fillRect (bar.getCentreX() - 0.75f, bar.getY() - 2.0f, 1.5f, bar.getHeight() + 4.0f);
        if (voiced)
        {
            const float x = bar.getCentreX() + juce::jlimit (-50.0f, 50.0f, cents) / 50.0f * bar.getWidth() * 0.5f;
            g.setColour (std::abs (cents) < 12.0f ? col::chain : col::tune);
            g.fillEllipse (x - 4.0f, bar.getCentreY() - 4.0f, 8.0f, 8.0f);
        }
        g.setFont (font (11.0f)); g.setColour (col::dim);
        auto bot = r.reduced (8, 0);
        g.drawText (voiced ? "to " + tgt : juce::String ("no pitch"), bot.toNearestInt(), juce::Justification::centredLeft);
    }
private:
    bool voiced = false; juce::String det, tgt; float cents = 0.0f;
};

class MeterBar : public juce::Component
{
public:
    MeterBar (juce::String n, juce::Colour c, bool gr) : name (std::move (n)), colour (c), isGr (gr) {}
    // grDb: reduction in dB (positive); for level meters pass linear peak
    void push (float v)
    {
        float norm;
        if (isGr) norm = juce::jlimit (0.0f, 1.0f, v / 20.0f);
        else norm = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (v, -60.0f) + 60.0f) / 60.0f);
        level = norm > level ? norm : level * 0.86f + norm * 0.14f;
        clip = ! isGr && v > 0.995f ? 30 : std::max (0, clip - 1);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto label = r.removeFromBottom (14);
        g.setFont (font (10.5f)); g.setColour (col::dim);
        g.drawText (name, label.toNearestInt(), juce::Justification::centred);
        r = r.reduced (r.getWidth() * 0.3f, 0);
        g.setColour (col::bg0); g.fillRoundedRectangle (r, 3.0f);
        const float h = r.getHeight() * level;
        g.setColour (clip > 0 ? juce::Colours::red : colour);
        if (isGr) g.fillRoundedRectangle (r.withHeight (h), 3.0f);
        else g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 3.0f);
    }
private:
    juce::String name; juce::Colour colour; bool isGr;
    float level = 0.0f; int clip = 0;
};

// Centre-zero bar for the vocal rider's gain: up = lifting the voice, down = lowering it
class RideBar : public juce::Component
{
public:
    explicit RideBar (juce::Colour c) : colour (c) {}
    void push (float db)
    {
        const float n = juce::jlimit (-1.0f, 1.0f, db / 12.0f);
        shown += (n - shown) * 0.3f;
        value = db;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto label = r.removeFromBottom (14);
        g.setFont (font (10.5f)); g.setColour (col::dim);
        g.drawText (std::abs (value) < 0.05f ? juce::String ("RIDE") : juce::String (value, 1), label.toNearestInt(), juce::Justification::centred);
        r = r.reduced (r.getWidth() * 0.3f, 0);
        g.setColour (col::bg0); g.fillRoundedRectangle (r, 3.0f);
        const float cy = r.getCentreY(), half = r.getHeight() * 0.5f;
        g.setColour (colour);
        if (shown >= 0.0f) g.fillRect (r.getX(), cy - half * shown, r.getWidth(), half * shown);
        else g.fillRect (r.getX(), cy, r.getWidth(), -half * shown);
        g.setColour (col::edge); g.drawHorizontalLine ((int) cy, r.getX(), r.getRight());
    }
private:
    juce::Colour colour;
    float shown = 0.0f, value = 0.0f;
};

// ---------------------------------------------------------------- preset bar
class PresetBar : public juce::Component
{
public:
    explicit PresetBar (VocalSuiteProcessor& p) : proc (p)
    {
        prev.setButtonText ("<"); next.setButtonText (">");
        for (auto* b : { &prev, &next, &name })
            addAndMakeVisible (*b);
        prev.onClick = [this] { proc.presets.loadPrevious(); };
        next.onClick = [this] { proc.presets.loadNext(); };
        name.onClick = [this] { showMenu(); };
        save.setButtonText ("Save");
        save.onClick = [this] { promptSave(); };
        addAndMakeVisible (save);
        name.setColour (juce::TextButton::buttonColourId, col::bg0);
        proc.presets.onPresetChanged = [this] { refresh(); };
        refresh();
    }
    ~PresetBar() override { proc.presets.onPresetChanged = nullptr; }
    void resized() override
    {
        auto r = getLocalBounds();
        prev.setBounds (r.removeFromLeft (28)); r.removeFromLeft (4);
        save.setBounds (r.removeFromRight (52)); r.removeFromRight (4);
        next.setBounds (r.removeFromRight (28)); r.removeFromRight (4);
        name.setBounds (r);
    }
    void refresh()
    {
        auto n = proc.presets.getCurrentPresetName();
        if (proc.presets.isCurrentPresetDirty()) n += " *";
        name.setButtonText (n);
    }
private:
    void showMenu()
    {
        juce::PopupMenu menu;
        auto& pm = proc.presets;
        int id = 1;
        for (auto& cat : pm.getCategories())
        {
            if (cat == "User") continue;
            juce::PopupMenu sub;
            for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
                if (pm.getFactoryCategory (i) == cat) sub.addItem (1000 + i, pm.getFactoryName (i));
            menu.addSubMenu (cat, sub);
        }
        auto users = pm.getUserPresets();
        if (users.size() > 0)
        {
            juce::PopupMenu sub, del;
            for (int i = 0; i < users.size(); ++i) { sub.addItem (3000 + i, users[i].getFileNameWithoutExtension()); del.addItem (4000 + i, users[i].getFileNameWithoutExtension()); }
            menu.addSeparator();
            menu.addSubMenu ("User", sub);
            menu.addSubMenu ("Delete user preset", del);
        }
        (void) id;
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name), [this, users] (int r)
        {
            if (r >= 4000) proc.presets.deleteUserPreset (users[r - 4000]);
            else if (r >= 3000) proc.presets.loadUserPreset (users[r - 3000]);
            else if (r >= 1000) proc.presets.loadFactoryPreset (r - 1000);
            refresh();
        });
    }
    void promptSave()
    {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.presets.getCurrentPresetName() == "Init" ? juce::String() : proc.presets.getCurrentPresetName());
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto n = w->getTextEditorContents ("name").trim();
                if (n.isNotEmpty()) proc.presets.saveUserPreset (n);
                refresh();
            }
        }), true);
    }
    VocalSuiteProcessor& proc;
    juce::TextButton prev, next, name, save;
};

void drawCard (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& title, juce::Colour accent)
{
    auto r = b.toFloat();
    g.setColour (col::card); g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.getX() + 12.0f, r.getY() + 12.0f, 3.0f, 12.0f, 1.5f);
    g.setFont (font (12.5f, true));
    g.drawText (title, juce::Rectangle<int> (b.getX() + 20, b.getY() + 8, b.getWidth() - 30, 20), juce::Justification::centredLeft);
}
} // namespace

// ---------------------------------------------------------------- the editor body (fixed layout, scaled)
class VocalSuiteEditor::Content : public juce::Component, private juce::Timer
{
public:
    explicit Content (VocalSuiteProcessor& p)
        : proc (p), a (p.apvts), presetBar (p),
          tuneOn (a, pid::tuneOn, "TUNE", col::tune), mode (a, pid::tuneMode, col::tune),
          key (a, pid::key, ""), scale (a, pid::scale, ""), range (a, pid::range, "Voice range"),
          latch (a, pid::midiLatch, "LATCH", col::tune),
          retune (a, pid::retune, "Retune", col::tune), amount (a, pid::tuneAmount, "Amount", col::tune),
          flex (a, pid::flex, "Flex", col::tune), formant (a, pid::formant, "Formant", col::tune), sens (a, pid::sensitivity, "Sensitivity", col::tune),
          h1 (a, pid::harm1, "Harm 1", col::halo), h1l (a, pid::harm1Level, "Level 1", col::halo),
          h2 (a, pid::harm2, "Harm 2", col::halo), h2l (a, pid::harm2Level, "Level 2", col::halo),
          humanize (a, pid::humanize, "Humanize", col::halo), width (a, pid::width, "Width", col::halo),
          dbl (a, pid::dbl, "Double", col::halo), spread (a, pid::dblSpread, "Spread", col::halo), drift (a, pid::dblDrift, "Drift", col::halo),
          input (a, pid::input, "Input", col::chain), lowCut (a, pid::lowCut, "Low cut", col::chain),
          comp (a, pid::comp, "Compress", col::chain), compGain (a, pid::compGain, "Gain", col::chain),
          limit (a, pid::limitMode, "LIMIT", col::chain),
          deess (a, pid::deess, "De-ess", col::chain), essFreq (a, pid::essFreq, "Ess freq", col::chain),
          warmth (a, pid::warmth, "Warmth", col::chain), mud (a, pid::mud, "Mud cut", col::chain),
          presence (a, pid::presence, "Presence", col::chain), air (a, pid::air, "Air", col::chain),
          delayMix (a, pid::delayMix, "Delay", col::space), delayTime (a, pid::delayTime, ""), delayFb (a, pid::delayFb, "Feedback", col::space),
          plate (a, pid::plate, "Plate", col::space), decay (a, pid::decay, "Decay", col::space),
          preDelay (a, pid::preDelay, "Pre-delay", col::space), duck (a, pid::duck, "Duck", col::space),
          mixK (a, pid::mix, "Mix", col::out), outK (a, pid::output, "Output", col::out),
          riderOn (a, pid::riderOn, "RIDER", col::chain), riderTarget (a, pid::riderTarget, "Target", col::chain),
          riderRange (a, pid::riderRange, "Range", col::chain), riderSpeed (a, pid::riderSpeed, "Speed", col::chain),
          riderGate (a, pid::riderGate, "Gate", col::chain),
          harmSource (a, pid::harmSource, col::halo), harmVoicing (a, pid::harmVoicing, "Voicing"),
          h3l (a, pid::harm3Level, "Level 3", col::halo), h4l (a, pid::harm4Level, "Level 4", col::halo),
          adlib (a, pid::adlib, "Ad-lib", col::space), adlibStyle (a, pid::adlibStyle, "Style"),
          adlibTone (a, pid::adlibTone, "Tone", col::space), adlibGrit (a, pid::adlibGrit, "Grit", col::space),
          adlibThrow (a, pid::adlibThrow, "Throw"), adlibFb (a, pid::adlibFb, "Repeats", col::space),
          adlibWidth (a, pid::adlibWidth, "Width", col::space), adlibDuck (a, pid::adlibDuck, "Duck", col::space),
          sheen (a, pid::sheen, "Sheen", col::out), sheenFreq (a, pid::sheenFreq, "From", col::out),
          sheenShimmer (a, pid::sheenShimmer, "Shimmer", col::out), rideBar (col::chain),
          grComp ("COMP", col::chain, true), grEss ("ESS", col::chain, true),
          inMeter ("IN", col::out, false), outMeter ("OUT", col::out, false)
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> {
                 &presetBar, &tuneOn, &mode, &key, &scale, &range, &latch, &tuner,
                 &retune, &amount, &flex, &formant, &sens,
                 &h1, &h1l, &h2, &h2l, &humanize, &width, &dbl, &spread, &drift,
                 &input, &lowCut, &comp, &compGain, &limit, &deess, &essFreq, &warmth, &mud, &presence, &air,
                 &delayMix, &delayTime, &delayFb, &plate, &decay, &preDelay, &duck, &mixK, &outK,
                 &riderOn, &riderTarget, &riderRange, &riderSpeed, &riderGate, &rideBar,
                 &harmSource, &harmVoicing, &h3l, &h4l,
                 &adlib, &adlibStyle, &adlibTone, &adlibGrit, &adlibThrow, &adlibFb, &adlibWidth, &adlibDuck,
                 &sheen, &sheenFreq, &sheenShimmer,
                 &grComp, &grEss, &inMeter, &outMeter })
            addAndMakeVisible (*c);
        addAndMakeVisible (helpTitle); addAndMakeVisible (helpBody);
        helpTitle.setFont (font (13.0f, true)); helpTitle.setColour (juce::Label::textColourId, col::text);
        helpBody.setFont (font (12.5f)); helpBody.setColour (juce::Label::textColourId, col::dim);
        helpBody.setMinimumHorizontalScale (1.0f);
        setHelp ({});
        addMouseListener (this, true);
        setSize (VocalSuiteEditor::baseW, VocalSuiteEditor::baseH);
        startTimerHz (30);
    }
    ~Content() override { stopTimer(); removeMouseListener (this); }

    void mouseEnter (const juce::MouseEvent& e) override { setHelp (findHelpId (e.eventComponent)); }
    void mouseExit (const juce::MouseEvent&) override {}

    void paint (juce::Graphics& g) override
    {
        g.setGradientFill (juce::ColourGradient (col::bg1, 0, 0, col::bg0, 0, (float) getHeight(), false));
        g.fillAll();
        g.setColour (col::text);
        g.setFont (font (22.0f, true));
        g.drawText ("VOCAL SUITE", 20, 10, 200, 32, juce::Justification::centredLeft);
        g.setFont (font (11.0f)); g.setColour (col::dim);
        g.drawText ("tune  /  stack  /  polish  /  space", 20, 36, 260, 14, juce::Justification::centredLeft);
        drawCard (g, tuneCard, "TUNE", col::tune);
        drawCard (g, haloCard, "HALO", col::halo);
        drawCard (g, chainCard, "VOICE CHAIN", col::chain);
        drawCard (g, spaceCard, "SPACE", col::space);
        drawCard (g, outCard, "OUTPUT", col::out);
        drawCard (g, riderCard, "VOCAL RIDER", col::chain);
        drawCard (g, midiCard, "MIDI HARMONY", col::halo);
        drawCard (g, adlibCard, "AD-LIB CHAIN", col::space);
        drawCard (g, sheenCard, "SHEEN", col::out);
        g.setFont (font (12.0f)); g.setColour (col::dim);
        g.drawText ("Voices 1 and 2 use Harm 1 / Harm 2 levels in HALO", midiNote, juce::Justification::centredLeft);
        g.setFont (font (11.0f)); g.setColour (col::dim);
        auto cl = chordLabel;
        g.drawText ("CHORD", cl.removeFromTop (14), juce::Justification::centredLeft);
        g.setFont (font (22.0f, true)); g.setColour (chordText.isEmpty() ? col::faint : col::halo);
        g.drawText (chordText.isEmpty() ? juce::String ("play MIDI notes") : chordText, cl, juce::Justification::centredLeft);
        g.setFont (font (11.0f)); g.setColour (col::dim);
        g.drawText ("DOUBLES", haloCard.getX() + 20, haloCard.getY() + 108, 90, 14, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.drawText ("PLATE", plateLabel, juce::Justification::centredLeft);
        g.drawText ("DELAY", delayLabel, juce::Justification::centredLeft);
        g.setColour (col::edge);
        g.drawLine ((float) helpArea.getX(), (float) helpArea.getY() - 6.0f, (float) helpArea.getRight(), (float) helpArea.getY() - 6.0f);
    }

    void resized() override
    {
        presetBar.setBounds (330, 14, 340, 28);
        const int m = 12;
        tuneCard  = { m, 62, 500, 200 };
        haloCard  = { m + 500 + 12, 62, 1000 - 2 * m - 500 - 12, 200 };
        chainCard = { m, 270, 1000 - 2 * m, 146 };
        spaceCard = { m, 424, 700, 150 };
        outCard   = { m + 700 + 12, 424, 1000 - 2 * m - 700 - 12, 150 };
        riderCard = { m, 582, 330, 140 };
        midiCard  = { m + 330 + 12, 582, 1000 - 2 * m - 330 - 12, 140 };
        adlibCard = { m, 730, 700, 140 };
        sheenCard = { m + 700 + 12, 730, 1000 - 2 * m - 700 - 12, 140 };
        helpArea  = { m + 6, 880, 1000 - 2 * m - 12, 56 };

        // TUNE
        auto t = tuneCard.reduced (14, 0).withTrimmedTop (32);
        auto row = t.removeFromTop (28);
        tuneOn.setBounds (row.removeFromLeft (64)); row.removeFromLeft (8);
        mode.setBounds (row.removeFromLeft (110)); row.removeFromLeft (8);
        key.setBounds (row.removeFromLeft (56).withTrimmedTop (0)); row.removeFromLeft (6);
        scale.setBounds (row.removeFromLeft (140));
        t.removeFromTop (8);
        auto kr = t.removeFromTop (86);
        auto tunerArea = kr.removeFromRight (128).withTrimmedBottom (4);
        for (auto* k : { &retune, &amount, &flex, &formant, &sens }) k->setBounds (kr.removeFromLeft (70));
        tuner.setBounds (tunerArea.removeFromTop (60));
        const int belowTuner = tuneCard.getY() + 32 + 28 + 8 + 62 + 6;
        range.setBounds (tuneCard.getRight() - 14 - 128, belowTuner, 128, 42);
        latch.setBounds (tuneCard.getRight() - 14 - 128, belowTuner + 14, 128, 26);

        // HALO
        auto h = haloCard.reduced (14, 0).withTrimmedTop (30);
        auto r1 = h.removeFromTop (74);
        for (auto* k : { &h1, &h1l, &h2, &h2l, &humanize, &width }) k->setBounds (r1.removeFromLeft (70));
        h.removeFromTop (14);
        auto r2 = h.removeFromTop (74);
        for (auto* k : { &dbl, &spread, &drift }) k->setBounds (r2.removeFromLeft (70));

        // CHAIN
        auto c = chainCard.reduced (14, 0).withTrimmedTop (30);
        auto cr = c.removeFromTop (92);
        grComp.setBounds (cr.removeFromRight (34)); cr.removeFromRight (4);
        grEss.setBounds (cr.removeFromRight (34)); cr.removeFromRight (6);
        for (auto* k : { &input, &lowCut, &comp, &compGain, &deess, &essFreq, &warmth, &mud, &presence, &air }) k->setBounds (cr.removeFromLeft (80));
        limit.setBounds (compGain.getX() + 4, chainCard.getY() + 5, 72, 22);

        // SPACE
        auto s = spaceCard.reduced (14, 0).withTrimmedTop (28).withTrimmedBottom (8);
        delayLabel = { spaceCard.getX() + 20, spaceCard.getY() + 28, 60, 14 };
        auto sr = s.removeFromBottom (86);
        for (auto* k : { &delayMix, &delayFb }) k->setBounds (sr.removeFromLeft (74));
        delayTime.setBounds (sr.removeFromLeft (92).withTrimmedTop (22).withHeight (26));
        sr.removeFromLeft (40);
        plateLabel = { sr.getX(), spaceCard.getY() + 28, 60, 14 };
        for (auto* k : { &plate, &decay, &preDelay, &duck }) k->setBounds (sr.removeFromLeft (74));

        // OUTPUT
        auto o = outCard.reduced (14, 0).withTrimmedTop (28).withTrimmedBottom (8).removeFromBottom (86);
        mixK.setBounds (o.removeFromLeft (70)); outK.setBounds (o.removeFromLeft (70));
        outMeter.setBounds (o.removeFromRight (34)); inMeter.setBounds (o.removeFromRight (34));

        // RIDER
        auto rd = riderCard.reduced (14, 0).withTrimmedTop (32);
        riderOn.setBounds (riderCard.getRight() - 14 - 76, riderCard.getY() + 5, 76, 22);
        auto rr = rd.removeFromTop (92);
        rideBar.setBounds (rr.removeFromRight (34));
        for (auto* k : { &riderTarget, &riderRange, &riderSpeed, &riderGate }) k->setBounds (rr.removeFromLeft (66));

        // MIDI HARMONY
        auto md = midiCard.reduced (14, 0).withTrimmedTop (32);
        auto mr1 = md.removeFromTop (26);
        harmSource.setBounds (mr1.removeFromLeft (170)); mr1.removeFromLeft (10);
        midiNote = mr1.removeFromLeft (380).translated (0, 0);
        md.removeFromTop (2);
        auto mr2 = md.removeFromTop (80);
        for (auto* k : { &h3l, &h4l }) k->setBounds (mr2.removeFromLeft (70));
        harmVoicing.setBounds (mr2.removeFromLeft (130).withTrimmedTop (10).withHeight (44)); mr2.removeFromLeft (20);
        chordLabel = mr2.removeFromLeft (300);

        // AD-LIB
        auto ad = adlibCard.reduced (14, 0).withTrimmedTop (32).removeFromTop (92);
        adlib.setBounds (ad.removeFromLeft (70));
        adlibStyle.setBounds (ad.removeFromLeft (94).withTrimmedTop (16).withHeight (44)); ad.removeFromLeft (8);
        for (auto* k : { &adlibTone, &adlibGrit }) k->setBounds (ad.removeFromLeft (70));
        adlibThrow.setBounds (ad.removeFromLeft (94).withTrimmedTop (16).withHeight (44)); ad.removeFromLeft (8);
        for (auto* k : { &adlibFb, &adlibWidth, &adlibDuck }) k->setBounds (ad.removeFromLeft (70));

        // SHEEN
        auto sh = sheenCard.reduced (14, 0).withTrimmedTop (32).removeFromTop (92);
        for (auto* k : { &sheen, &sheenFreq, &sheenShimmer }) k->setBounds (sh.removeFromLeft (72));

        helpTitle.setBounds (helpArea.removeFromTop (20));
        helpBody.setBounds (helpArea);
    }

private:
    void setHelp (const juce::String& id)
    {
        if (id == lastHelp) return;
        lastHelp = id;
        if (id.isEmpty())
        {
            helpTitle.setText ("Hover over any control to see what it does", juce::dontSendNotification);
            helpBody.setText ("Vocal Suite chains pitch correction, MIDI chord harmony and doubles, a vocal rider, a close-mic vocal chain, ad-lib and sheen chains, and delay and plate space. Double-click a knob to reset it.", juce::dontSendNotification);
        }
        else
        {
            helpTitle.setText (vs::getHelpTitle (id), juce::dontSendNotification);
            helpBody.setText (vs::getHelpText (id), juce::dontSendNotification);
        }
    }

    void timerCallback() override
    {
        tuner.update (proc.telemetry.detectedHz.load(), proc.telemetry.targetHz.load());
        grComp.push (proc.telemetry.compGrDb.load());
        grEss.push (proc.telemetry.essGrDb.load());
        inMeter.push (proc.telemetry.inputPeak.exchange (0.0f));
        outMeter.push (proc.telemetry.outputPeak.exchange (0.0f));
        const bool midi = proc.apvts.getRawParameterValue (pid::tuneMode)->load() > 0.5f;
        key.setEnabled (! midi); scale.setEnabled (! midi);
        key.setAlpha (midi ? 0.4f : 1.0f); scale.setAlpha (midi ? 0.4f : 1.0f);
        latch.setVisible (midi); range.setVisible (! midi);
        rideBar.push (proc.apvts.getRawParameterValue (pid::riderOn)->load() > 0.5f ? proc.telemetry.riderDb.load() : 0.0f);
        updateChordText (proc.telemetry.chordMask.load());
        presetBar.refresh();
    }

    void updateChordText (int mask)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        juce::String t;
        for (int i = 0; i < 12; ++i)
            if ((mask >> i) & 1) t << (t.isEmpty() ? "" : "  ") << names[i];
        if (t != chordText) { chordText = t; repaint (chordLabel.expanded (0, 20)); }
    }

    VocalSuiteProcessor& proc;
    APVTS& a;
    PresetBar presetBar;
    Toggle tuneOn; Segmented mode; Choice key, scale, range; Toggle latch; Tuner tuner;
    Knob retune, amount, flex, formant, sens;
    Knob h1, h1l, h2, h2l, humanize, width, dbl, spread, drift;
    Knob input, lowCut, comp, compGain; Toggle limit; Knob deess, essFreq, warmth, mud, presence, air;
    Knob delayMix; Choice delayTime; Knob delayFb, plate, decay, preDelay, duck;
    Knob mixK, outK;
    Toggle riderOn; Knob riderTarget, riderRange, riderSpeed, riderGate;
    Segmented harmSource; Choice harmVoicing; Knob h3l, h4l;
    Knob adlib; Choice adlibStyle; Knob adlibTone, adlibGrit; Choice adlibThrow; Knob adlibFb, adlibWidth, adlibDuck;
    Knob sheen, sheenFreq, sheenShimmer;
    RideBar rideBar;
    MeterBar grComp, grEss, inMeter, outMeter;
    juce::Label helpTitle, helpBody;
    juce::String lastHelp { "?" };
    juce::Rectangle<int> tuneCard, haloCard, chainCard, spaceCard, outCard, helpArea, plateLabel, delayLabel;
    juce::Rectangle<int> riderCard, midiCard, adlibCard, sheenCard, midiNote, chordLabel;
    juce::String chordText;
};

VocalSuiteEditor::VocalSuiteEditor (VocalSuiteProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    lnf = std::make_unique<SuiteLookAndFeel>();
    setLookAndFeel (lnf.get());
    content = std::make_unique<Content> (p);
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (baseW / 2, baseH / 2, baseW * 2, baseH * 2);
    getConstrainer()->setFixedAspectRatio ((double) baseW / baseH);
    setSize (baseW, baseH);
}

VocalSuiteEditor::~VocalSuiteEditor() { setLookAndFeel (nullptr); }

void VocalSuiteEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content->setTransform (juce::AffineTransform::scale (s));
    content->setBounds (0, 0, baseW, baseH);
}
} // namespace vs
