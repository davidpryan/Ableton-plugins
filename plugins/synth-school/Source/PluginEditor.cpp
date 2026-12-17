#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff0f1416), bg2 (0xff1c262b), panelCol (0xff182024), ink (0xffe6efe0);
const juce::Colour cOscC (0xff7fe08a), cFltC (0xffe8c547), cAmpC (0xff6cc5d9), cLfoC (0xffd96ab5), cOutC (0xff9b8be0);

struct Tip { const char* id; const char* text; };
const Tip kTips[] = {
    { "o1wave", "OSC 1 WAVE: the shape of the raw sound. Sine is pure, triangle is soft, saw is bright and buzzy, square is hollow." },
    { "o1pw", "PULSE WIDTH: how wide the square wave's high part is. 50 % is hollow, narrow settings sound thin and nasal." },
    { "o1oct", "OSC 1 OCTAVE: shifts the pitch by whole octaves. Lower for bass, higher for leads." },
    { "o2wave", "OSC 2 WAVE: the second oscillator's shape. Mix it with Osc 1 for a thicker sound." },
    { "o2oct", "OSC 2 OCTAVE: puts Osc 2 an octave or two above or below Osc 1." },
    { "o2detune", "OSC 2 DETUNE: nudges Osc 2 out of tune in cents (a hundredth of a semitone). A few cents makes a slow shimmer." },
    { "mix", "OSC 2 LEVEL: how loud Osc 2 is next to Osc 1. At zero you hear Osc 1 alone." },
    { "sub", "SUB OSC: a sine one octave below Osc 1. It adds weight to the low end." },
    { "noise", "NOISE: white noise mixed in. Good for breath, hiss and percussive edges." },
    { "ftype", "FILTER TYPE: low-pass removes highs, high-pass removes lows, band-pass keeps a slice in the middle." },
    { "cutoff", "CUTOFF: the frequency where the filter starts to cut. Turn it down to darken the sound." },
    { "res", "RESONANCE: boosts the frequencies at the cutoff. High settings whistle and squelch." },
    { "envamt", "FILTER ENV AMT: how far the filter envelope moves the cutoff, in octaves. Negative values close the filter instead." },
    { "keytrack", "KEY TRACK: makes the cutoff follow the note you play, so high notes stay as bright as low ones." },
    { "ampa", "AMP ATTACK: how long the volume takes to rise after you press a key. Long attacks give swells." },
    { "ampd", "AMP DECAY: how long the volume takes to fall from its peak to the sustain level." },
    { "amps", "AMP SUSTAIN: the volume while you hold the key. At zero the note dies away by itself, like a pluck." },
    { "ampr", "AMP RELEASE: how long the sound lasts after you let go of the key." },
    { "flta", "FILTER ATTACK: how long the filter envelope takes to reach its peak." },
    { "fltd", "FILTER DECAY: how long the filter takes to fall from its peak to the sustain level." },
    { "flts", "FILTER SUSTAIN: where the filter envelope rests while you hold the key." },
    { "fltr", "FILTER RELEASE: how long the filter envelope takes to return after you let go." },
    { "lfoshape", "LFO SHAPE: the movement pattern. Sine is smooth, square jumps, sample-and-hold picks random steps." },
    { "lforate", "LFO RATE: how fast the LFO cycles, from slow sweeps to fast tremolo." },
    { "lfodepth", "LFO DEPTH: how strongly the LFO moves its target. Zero turns it off." },
    { "lfodest", "LFO TARGET: what the LFO moves: pitch (vibrato), cutoff (wobble), amp (tremolo) or pulse width." },
    { "mono", "MONO: play one note at a time, with the last key taking priority. Needed for glide and bass lines." },
    { "glide", "GLIDE: how long the pitch takes to slide from one note to the next in Mono mode." },
    { "volume", "VOLUME: the output level of the synth." },
};
const char* tipFor (const juce::String& id)
{
    for (auto& t : kTips) if (id == t.id) return t.text;
    return "";
}

float drawWrapped (juce::Graphics& g, const juce::String& text, float x, float y, float w, float size, juce::Colour c, bool bold = false)
{
    juce::AttributedString as;
    as.append (text, juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)), c);
    as.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout tl;
    tl.createLayout (as, w);
    tl.draw (g, juce::Rectangle<float> (x, y, w, tl.getHeight() + 2.f));
    return tl.getHeight() + 2.f;
}
float wrappedHeight (const juce::String& text, float w, float size, bool bold = false)
{
    juce::AttributedString as;
    as.append (text, juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)), juce::Colours::white);
    as.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout tl;
    tl.createLayout (as, w);
    return tl.getHeight() + 2.f;
}
const char* paramName (const juce::String& id)
{
    const int k = ss::findParam (id.toRawUTF8());
    return k >= 0 ? ss::paramSpecs()[(size_t) k].name : "";
}
} // namespace

// ------------------------------------------------------------------------------------------------
SsLookAndFeel::SsLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff25313a));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a2328));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cOscC.withAlpha (0.45f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff25313a));
    setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff3b5a47));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, ink);
}

void SsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.12f);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.3f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff48535c), cx, cy - ir, juce::Colour (0xff14191c), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.6f, 1.2f);
    g.setColour (ink); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void SsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    const auto col = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (on ? col.withAlpha (0.25f) : juce::Colours::white.withAlpha (highlighted ? 0.08f : 0.04f));
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (on ? col : juce::Colours::white.withAlpha (0.2f));
    g.drawRoundedRectangle (r, 4.f, 1.f);
    const float d = juce::jmin (8.f, r.getHeight() * 0.4f);
    g.setColour (on ? col : juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (r.getX() + 6.f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (ink.withAlpha (on ? 1.f : 0.6f));
    g.setFont (juce::Font (juce::FontOptions (juce::jmin (13.f, r.getHeight() * 0.55f), juce::Font::bold)));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.f), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------
// School panel
SchoolPanel::SchoolPanel (SynthSchoolProcessor& p) : proc (p)
{
    const char* names[3] = { "Lessons", "Challenges", "Explain" };
    for (int i = 0; i < 3; ++i)
    {
        tabs[i].setButtonText (names[i]);
        tabs[i].setClickingTogglesState (false);
        tabs[i].onClick = [this, i] { setTab (i); };
        addAndMakeVisible (tabs[i]);
    }
    fillLessonBox();
    lessonBox.onChange = [this] { selectLesson (lessonBox.getSelectedId() - 1, true); };
    addChildComponent (lessonBox);
    restart.onClick = [this] { proc.resetLesson (proc.lessonSelected.load()); refresh(); repaint(); };
    nextLesson.onClick = [this] { selectLesson (proc.lessonSelected.load() + 1, true); };
    addChildComponent (restart); addChildComponent (nextLesson);

    const auto& C = ss::getChallenges();
    for (size_t i = 0; i < C.size(); ++i) challengeBox.addItem (juce::String ((int) i + 1) + ".  " + C[i].name, (int) i + 1);
    challengeBox.setSelectedId (proc.challengeSelected.load() + 1, juce::dontSendNotification);
    challengeBox.onChange = [this] { proc.challengeSelected = challengeBox.getSelectedId() - 1; resultFor = -1; repaint(); };
    addChildComponent (challengeBox);
    hearTarget.onClick = [this] { proc.auditionTarget (proc.challengeSelected.load()); };
    hearMine.onClick = [this] { proc.auditionMine (proc.challengeSelected.load()); };
    check.onClick = [this]
    {
        const int c = proc.challengeSelected.load();
        result = proc.checkChallenge (c); resultFor = c; repaint();
    };
    addChildComponent (hearTarget); addChildComponent (hearMine); addChildComponent (check);
    setTab (proc.tabSelected.load());
}

void SchoolPanel::fillLessonBox()
{
    lessonBox.clear (juce::dontSendNotification);
    const auto& L = ss::getLessons();
    for (size_t i = 0; i < L.size(); ++i) lessonBox.addItem (L[i].title, (int) i + 1);
    lessonBox.setSelectedId (proc.lessonSelected.load() + 1, juce::dontSendNotification);
}

void SchoolPanel::selectLesson (int i, bool applyStart)
{
    const int n = (int) ss::getLessons().size();
    if (i < 0 || i >= n) return;
    proc.lessonSelected = i;
    lessonBox.setSelectedId (i + 1, juce::dontSendNotification);
    if (applyStart && proc.lessonDoneMask (i) == 0) proc.resetLesson (i);
    refresh(); repaint();
}

void SchoolPanel::setTab (int t)
{
    proc.tabSelected = t;
    for (int i = 0; i < 3; ++i) tabs[i].setColour (juce::TextButton::buttonColourId, i == t ? juce::Colour (0xff3b5a47) : juce::Colour (0xff25313a));
    resized(); refresh(); repaint();
}

void SchoolPanel::resized()
{
    const int t = proc.tabSelected.load();
    auto r = getLocalBounds().reduced (10, 8);
    auto row = r.removeFromTop (28);
    const int w = row.getWidth() / 3;
    for (int i = 0; i < 3; ++i) tabs[i].setBounds (row.removeFromLeft (w).reduced (2, 0));
    r.removeFromTop (8);
    lessonBox.setVisible (t == 0); restart.setVisible (t == 0); nextLesson.setVisible (false);
    challengeBox.setVisible (t == 1); hearTarget.setVisible (t == 1); hearMine.setVisible (t == 1); check.setVisible (t == 1);
    if (t == 0)
    {
        lessonBox.setBounds (r.removeFromTop (26));
        restart.setBounds (getWidth() - 10 - 110, getHeight() - 8 - 28, 110, 28);
        nextLesson.setBounds (10, getHeight() - 8 - 28, 130, 28);
    }
    else if (t == 1)
    {
        challengeBox.setBounds (r.removeFromTop (26));
        const int by = getHeight() - 8 - 28;
        const int bw = (getWidth() - 20 - 8) / 3;
        hearTarget.setBounds (10, by, bw, 28); hearMine.setBounds (10 + bw + 4, by, bw, 28); check.setBounds (10 + 2 * (bw + 4), by, bw, 28);
    }
}

std::vector<juce::String> SchoolPanel::currentHighlights() const
{
    std::vector<juce::String> h;
    const int t = proc.tabSelected.load();
    if (t == 0)
    {
        const auto& L = ss::getLessons();
        const int li = proc.lessonSelected.load();
        const int mask = proc.lessonDoneMask (li);
        for (size_t s = 0; s < L[(size_t) li].steps.size(); ++s)
            if (! (mask & (1 << s))) { for (auto& c : L[(size_t) li].steps[s].conds) h.push_back (c.id); break; }
    }
    else if (t == 2)
    {
        const int pi = proc.currentPreset;
        const auto& P = ss::getFactoryPresets();
        if (pi >= 0 && pi < (int) P.size()) for (auto& n : P[(size_t) pi].notes) h.push_back (n.id);
    }
    return h;
}

void SchoolPanel::refresh()
{
    const int t = proc.tabSelected.load(), li = proc.lessonSelected.load(), mask = proc.lessonDoneMask (li);
    bool dirty = false;
    if (mask != lastMask || t != lastTab || proc.currentPreset != lastPreset || li != lastLesson) dirty = true;
    lastMask = mask; lastTab = t; lastPreset = proc.currentPreset; lastLesson = li;
    if (lessonBox.getSelectedId() != li + 1) lessonBox.setSelectedId (li + 1, juce::dontSendNotification);
    const auto& L = ss::getLessons();
    const bool complete = mask == (1 << (int) L[(size_t) li].steps.size()) - 1;
    nextLesson.setVisible (t == 0 && complete && li + 1 < (int) L.size());
    auto h = currentHighlights();
    if (h != lastHighlights) { lastHighlights = h; if (onHighlight) onHighlight (h); }
    if (dirty) repaint();
}

void SchoolPanel::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (panelCol); g.fillRoundedRectangle (b, 8.f);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.f, 1.f);
    const float x = 14.f, w = (float) getWidth() - 28.f;
    const int t = proc.tabSelected.load();
    float y = 78.f;

    if (t == 0)
    {
        const auto& L = ss::getLessons();
        const int li = proc.lessonSelected.load();
        const auto& lesson = L[(size_t) li];
        const int mask = proc.lessonDoneMask (li);
        y += drawWrapped (g, lesson.blurb, x, y, w, 12.5f, ink.withAlpha (0.8f)) + 4.f;
        int done = 0;
        for (size_t s = 0; s < lesson.steps.size(); ++s) if (mask & (1 << s)) ++done;
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (x, y, w, 6.f, 3.f);
        g.setColour (cOscC); g.fillRoundedRectangle (x, y, w * (float) done / (float) lesson.steps.size(), 6.f, 3.f);
        y += 14.f;
        bool currentShown = false;
        for (size_t s = 0; s < lesson.steps.size(); ++s)
        {
            const bool isDone = (mask & (1 << s)) != 0;
            const bool isCur = ! isDone && ! currentShown;
            if (isCur) currentShown = true;
            const float th = wrappedHeight (lesson.steps[s].task, w - 30.f, 12.5f, isCur);
            const float wh = isCur ? wrappedHeight (lesson.steps[s].why, w - 30.f, 11.5f) : 0.f;
            if (isCur) { g.setColour (cOscC.withAlpha (0.1f)); g.fillRoundedRectangle (x - 6.f, y - 4.f, w + 12.f, th + wh + 10.f, 6.f); }
            const juce::Rectangle<float> dot (x, y + 1.f, 18.f, 18.f);
            g.setColour (isDone ? cOscC : juce::Colours::white.withAlpha (isCur ? 0.7f : 0.25f));
            if (isDone) g.fillEllipse (dot); else g.drawEllipse (dot, 1.5f);
            g.setColour (isDone ? bg1 : ink.withAlpha (isCur ? 1.f : 0.5f));
            g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
            g.drawText (isDone ? juce::String (juce::CharPointer_UTF8 ("\xe2\x9c\x93")) : juce::String ((int) s + 1), dot.toNearestInt(), juce::Justification::centred);
            drawWrapped (g, lesson.steps[s].task, x + 28.f, y, w - 30.f, 12.5f, ink.withAlpha (isDone ? 0.55f : isCur ? 1.f : 0.5f), isCur);
            if (isCur) drawWrapped (g, lesson.steps[s].why, x + 28.f, y + th + 2.f, w - 30.f, 11.5f, cAmpC.brighter (0.2f));
            y += th + wh + (isCur ? 18.f : 10.f);
        }
        if (done == (int) lesson.steps.size())
        {
            g.setColour (cOscC); g.setFont (juce::Font (juce::FontOptions (15.f, juce::Font::bold)));
            g.drawText ("Lesson complete!", (int) x, (int) y, (int) w, 22, juce::Justification::left);
        }
        else
        {
            g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::Font (juce::FontOptions (11.f)));
            g.drawText ("The knobs for this step glow. Steps tick off as you turn them.", (int) x, getHeight() - 70, (int) w, 16, juce::Justification::left);
        }
    }
    else if (t == 1)
    {
        const auto& C = ss::getChallenges();
        const int ci = proc.challengeSelected.load();
        const auto& ch = C[(size_t) ci];
        g.setColour (cFltC);
        g.setFont (juce::Font (juce::FontOptions (13.f, juce::Font::bold)));
        juce::String stars;
        for (int i = 0; i < 3; ++i) stars += i < ch.difficulty ? juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x85")) : juce::String (juce::CharPointer_UTF8 ("\xe2\x98\x86"));
        g.drawText ("Difficulty " + stars, (int) x, (int) y, 160, 18, juce::Justification::left);
        const float bestScore = proc.bestScore (ci);
        g.setColour (ink.withAlpha (0.6f)); g.setFont (juce::Font (juce::FontOptions (12.f)));
        g.drawText (bestScore > 0.f ? "Best " + juce::String (juce::roundToInt (bestScore)) : "Not tried yet", (int) (x + w - 120), (int) y, 120, 18, juce::Justification::right);
        y += 26.f;
        y += drawWrapped (g, "Hear the target, then rebuild it. Hint: " + juce::String (ch.brief), x, y, w, 12.5f, ink.withAlpha (0.85f)) + 6.f;
        g.setColour (ink.withAlpha (0.5f));
        g.drawFittedText ("Start from any patch. Both sounds are played on the same key (" + juce::MidiMessage::getMidiNoteName (ch.note, true, true, 4) + ").", (int) x, (int) y, (int) w, 30, juce::Justification::topLeft, 2);
        y += 40.f;
        if (resultFor == ci)
        {
            const bool pass = result.total >= 80.f;
            g.setColour (pass ? cOscC : cFltC); g.setFont (juce::Font (juce::FontOptions (44.f, juce::Font::bold)));
            g.drawText (juce::String (juce::roundToInt (result.total)), (int) x, (int) y, 90, 50, juce::Justification::centredLeft);
            g.setFont (juce::Font (juce::FontOptions (14.f, juce::Font::bold)));
            g.drawText (pass ? "Passed! 80 or more passes." : "Not yet. 80 or more passes.", (int) x + 92, (int) y + 8, (int) w - 92, 34, juce::Justification::centredLeft);
            y += 58.f;
            const char* nm[3] = { "Tone", "Envelope", "Movement" };
            const float vals[3] = { result.tone, result.envelope, result.motion };
            for (int i = 0; i < 3; ++i)
            {
                g.setColour (ink.withAlpha (0.75f)); g.setFont (juce::Font (juce::FontOptions (12.f)));
                g.drawText (nm[i], (int) x, (int) y, 70, 16, juce::Justification::left);
                g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (x + 76.f, y + 3.f, w - 76.f, 10.f, 5.f);
                g.setColour (vals[i] > 0.8f ? cOscC : vals[i] > 0.5f ? cFltC : cLfoC);
                g.fillRoundedRectangle (x + 76.f, y + 3.f, (w - 76.f) * juce::jlimit (0.02f, 1.f, vals[i]), 10.f, 5.f);
                y += 22.f;
            }
            y += 6.f;
            drawWrapped (g, result.hint, x, y, w, 12.5f, cAmpC.brighter (0.2f));
        }
        else
        {
            g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::Font (juce::FontOptions (12.f)));
            g.drawFittedText ("Press Hear target, then Play mine to compare. When they sound the same, press Check my sound to get a score.", (int) x, (int) y, (int) w, 40, juce::Justification::topLeft, 3);
        }
    }
    else
    {
        const int pi = proc.currentPreset;
        const auto& P = ss::getFactoryPresets();
        if (pi < 0 || pi >= (int) P.size())
        {
            g.setColour (ink); g.setFont (juce::Font (juce::FontOptions (16.f, juce::Font::bold)));
            g.drawText (proc.currentPresetName, (int) x, (int) y, (int) w, 22, juce::Justification::left);
            drawWrapped (g, "This is your own patch, so there is no explainer. Choose a factory preset from the menu above to see why it sounds the way it does. Its key knobs will glow.", x, y + 30.f, w, 12.5f, ink.withAlpha (0.7f));
            return;
        }
        const auto& pr = P[(size_t) pi];
        g.setColour (ink); g.setFont (juce::Font (juce::FontOptions (17.f, juce::Font::bold)));
        g.drawText (pr.name, (int) x, (int) y, (int) w - 80, 22, juce::Justification::left);
        g.setColour (cFltC); g.setFont (juce::Font (juce::FontOptions (12.f)));
        g.drawText (pr.category, (int) (x + w - 80), (int) y, 80, 22, juce::Justification::right);
        y += 28.f;
        y += drawWrapped (g, pr.explain, x, y, w, 12.5f, ink.withAlpha (0.88f)) + 10.f;
        g.setColour (ink.withAlpha (0.55f)); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText ("WHAT TO LOOK AT (these knobs glow)", (int) x, (int) y, (int) w, 14, juce::Justification::left);
        y += 20.f;
        for (auto& n : pr.notes)
        {
            g.setColour (cOscC); g.fillEllipse (x, y + 5.f, 6.f, 6.f);
            const float h1 = drawWrapped (g, juce::String (paramName (n.id)) + ": " + n.text, x + 14.f, y, w - 14.f, 12.f, ink.withAlpha (0.82f));
            y += h1 + 6.f;
        }
    }
}

// ------------------------------------------------------------------------------------------------
// Main body
SchoolBody::Knob& SchoolBody::knob (const char* id, juce::Colour c)
{
    knobs.push_back (std::make_unique<Knob>());
    auto& k = *knobs.back();
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, c);
    auto* prm = proc.apvts.getParameter (id);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.s.onValueChange = [&k, prm] { k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (prm->getName (20), juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setFont (juce::Font (juce::FontOptions (11.f)));
    k.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    k.name.setInterceptsMouseClicks (false, false);
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, c.brighter (0.3f));
    k.value.setFont (juce::Font (juce::FontOptions (11.f)));
    k.value.setInterceptsMouseClicks (false, false);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    byId[id] = &k.s; idOf[&k.s] = id;
    return k;
}

SchoolBody::Toggle& SchoolBody::toggle (const char* id, juce::Colour c)
{
    toggles.push_back (std::make_unique<Toggle>());
    auto& t = *toggles.back();
    t.b.setButtonText ("Mono");
    t.b.setColour (juce::ToggleButton::tickColourId, c);
    t.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
    addAndMakeVisible (t.b);
    byId[id] = &t.b; idOf[&t.b] = id;
    return t;
}

SchoolBody::Combo& SchoolBody::combo (const char* id)
{
    combos.push_back (std::make_unique<Combo>());
    auto& c = *combos.back();
    auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    c.c.addItemList (prm->choices, 1);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
    c.name.setText (prm->getName (20), juce::dontSendNotification); c.name.setJustificationType (juce::Justification::centred);
    c.name.setFont (juce::Font (juce::FontOptions (11.f)));
    c.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    c.name.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (c.c); addAndMakeVisible (c.name);
    byId[id] = &c.c; idOf[&c.c] = id;
    return c;
}

void SchoolBody::placeKnob (const char* id, juce::Rectangle<int> cell)
{
    for (auto& k : knobs)
        if (idOf[&k->s] == id)
        {
            auto r = cell;
            k->value.setBounds (r.removeFromBottom (13));
            k->name.setBounds (r.removeFromBottom (13));
            k->s.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight())));
            return;
        }
}
void SchoolBody::placeCombo (const char* id, juce::Rectangle<int> cell)
{
    for (auto& c : combos)
        if (idOf[&c->c] == id)
        {
            auto r = cell;
            c->name.setBounds (r.removeFromTop (14));
            c->c.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 6, 110), 24));
            return;
        }
}

SchoolBody::SchoolBody (SynthSchoolProcessor& p)
    : proc (p), panel (p), keys (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&laf);
    for (auto* id : { "o1pw", "o1oct", "o2oct", "o2detune", "mix", "sub", "noise" }) knob (id, cOscC);
    for (auto* id : { "o1wave", "o2wave" }) combo (id);
    for (auto* id : { "cutoff", "res", "envamt", "keytrack" }) knob (id, cFltC);
    combo ("ftype");
    for (auto* id : { "ampa", "ampd", "amps", "ampr" }) knob (id, cAmpC);
    for (auto* id : { "flta", "fltd", "flts", "fltr" }) knob (id, cFltC);
    for (auto* id : { "lforate", "lfodepth" }) knob (id, cLfoC);
    for (auto* id : { "lfoshape", "lfodest" }) combo (id);
    for (auto* id : { "glide", "volume" }) knob (id, cOutC);
    toggle ("mono", cOutC);

    keys.setKeyWidth (22.f);
    keys.setOctaveForMiddleC (4);
    keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, cOscC.withAlpha (0.7f));
    addAndMakeVisible (keys);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1000) { auto u = proc.listUserPresets(); if (id - 1000 < u.size()) proc.loadUserPreset (u[id - 1000]); }
        else if (id >= 1) proc.applyFactory (id - 1);
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    save.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", proc.currentPresetName); w->addButton ("Save", 1); w->addButton ("Cancel", 0);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1 && proc.saveUserPreset (w->getTextEditorContents ("n"))) refreshPresetMenu();
            delete w;
        }));
    };
    panel.onHighlight = [this] (const std::vector<juce::String>& h) { highlights = h; repaint(); };
    addAndMakeVisible (panel);
    addMouseListener (this, true);
    helpText = "Hover over any control to learn what it does. Play the keys below, or your MIDI keyboard.";
    setSize (kW, kH);
    startTimerHz (30);
}

SchoolBody::~SchoolBody() { setLookAndFeel (nullptr); }

void SchoolBody::timerCallback()
{
    proc.updateLessonProgress();
    panel.refresh();
    if (proc.currentPresetName != presetBox.getText() && presetBox.getSelectedId() == 0) presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    else if (proc.currentPreset >= 0 && presetBox.getSelectedId() != proc.currentPreset + 1) presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    repaint (flowArea.getUnion (filterArea).getUnion (envArea).getUnion (scopeArea));
    if (! highlights.empty() || ! hoverStage.empty()) repaint();
}

void SchoolBody::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = ss::getFactoryPresets();
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu sub; juce::String subName;
    auto flush = [&] { if (sub.getNumItems() > 0) menu->addSubMenu (subName, sub); sub = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != all[i].category) { flush(); subName = all[i].category; }
        sub.addItem ((int) i + 1, all[i].name);
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void SchoolBody::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory (((proc.currentPreset < 0 ? 0 : proc.currentPreset) + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void SchoolBody::resized()
{
    sections.clear();
    prev.setBounds (300, 14, 28, 26); presetBox.setBounds (332, 14, 250, 26); next.setBounds (586, 14, 28, 26); save.setBounds (620, 14, 60, 26);

    const int x0 = 12, W = 676, gap = 8, pad = 8, title = 20;
    auto section = [&] (int x, int y, int w, int h, const char* t, juce::Colour c) { sections.push_back ({ t, c, { x, y, w, h } }); };

    // Row A: oscillators (5 cols x 2 rows) and filter (3 x 2)
    {
        const int y = 60, colW = (W - gap - 4 * pad) / 8, rowH = 62, h = title + 2 * rowH + 8;
        const int w1 = 5 * colW + 2 * pad, w2 = 3 * colW + 2 * pad;
        section (x0, y, w1, h, "OSCILLATORS", cOscC); section (x0 + w1 + gap, y, W - w1 - gap, h, "FILTER", cFltC);
        auto cell = [&] (int sx, int c, int r) { return juce::Rectangle<int> (sx + pad + c * colW, y + title + r * rowH, colW, rowH); };
        placeCombo ("o1wave", cell (x0, 0, 0)); placeKnob ("o1pw", cell (x0, 1, 0)); placeKnob ("o1oct", cell (x0, 2, 0)); placeKnob ("sub", cell (x0, 3, 0)); placeKnob ("noise", cell (x0, 4, 0));
        placeCombo ("o2wave", cell (x0, 0, 1)); placeKnob ("o2oct", cell (x0, 1, 1)); placeKnob ("o2detune", cell (x0, 2, 1)); placeKnob ("mix", cell (x0, 3, 1));
        const int fx = x0 + w1 + gap;
        const int fcol = (W - w1 - gap - 2 * pad) / 3;
        auto fcell = [&] (int c, int r) { return juce::Rectangle<int> (fx + pad + c * fcol, y + title + r * rowH, fcol, rowH); };
        placeCombo ("ftype", fcell (0, 0)); placeKnob ("cutoff", fcell (1, 0)); placeKnob ("res", fcell (2, 0));
        placeKnob ("envamt", fcell (0, 1)); placeKnob ("keytrack", fcell (1, 1));
        (void) w2;
    }
    // Row B: amp env (4), filter env (4), output (3)
    {
        const int y = 60 + 20 + 2 * 62 + 8 + 8, rowH = 62, h = title + rowH + 6;
        const int colW = (W - 2 * gap - 6 * pad) / 11;
        const int wa = 4 * colW + 2 * pad, wf = 4 * colW + 2 * pad, wo = W - wa - wf - 2 * gap;
        section (x0, y, wa, h, "AMP ENVELOPE", cAmpC); section (x0 + wa + gap, y, wf, h, "FILTER ENVELOPE", cFltC); section (x0 + wa + wf + 2 * gap, y, wo, h, "OUTPUT", cOutC);
        const char* ids[2][4] = { { "ampa", "ampd", "amps", "ampr" }, { "flta", "fltd", "flts", "fltr" } };
        for (int g = 0; g < 2; ++g)
            for (int c = 0; c < 4; ++c)
                placeKnob (ids[g][c], { x0 + g * (wa + gap) + pad + c * colW, y + title, colW, rowH });
        const int ox = x0 + wa + wf + 2 * gap, ocol = (wo - 2 * pad) / 3;
        for (auto& t : toggles) t->b.setBounds (ox + pad, y + title + 18, ocol - 4, 26);
        placeKnob ("glide", { ox + pad + ocol, y + title, ocol, rowH }); placeKnob ("volume", { ox + pad + 2 * ocol, y + title, ocol, rowH });
        // Row C below
        const int y2 = y + h + gap, h2 = h;
        const int wl = 6 * colW + 2 * pad;
        section (x0, y2, wl, h2, "LFO", cLfoC);
        placeCombo ("lfoshape", { x0 + pad, y2 + title, 2 * colW, rowH });
        placeKnob ("lforate", { x0 + pad + 2 * colW, y2 + title, colW, rowH }); placeKnob ("lfodepth", { x0 + pad + 3 * colW, y2 + title, colW, rowH });
        placeCombo ("lfodest", { x0 + pad + 4 * colW, y2 + title, 2 * colW, rowH });
        flowArea = { x0 + wl + gap, y2, W - wl - gap, h2 };
        const int y3 = y2 + h2 + gap, h3 = 132, pw = (W - 2 * gap) / 3;
        filterArea = { x0, y3, pw, h3 }; envArea = { x0 + pw + gap, y3, pw, h3 }; scopeArea = { x0 + 2 * (pw + gap), y3, W - 2 * (pw + gap), h3 };
        keys.setBounds (x0, y3 + h3 + gap, W, 54);
    }
    // Flow boxes
    {
        auto f = flowArea.reduced (10, 22);
        const int bw = (f.getWidth() - 3 * 20) / 4;
        for (int i = 0; i < 4; ++i) flowBox[i] = { f.getX() + i * (bw + 20), f.getY(), bw, f.getHeight() };
    }
    panel.setBounds (700, 60, kW - 700 - 12, keys.getBottom() - 60);
}

int SchoolBody::stageAt (juce::Point<int> p) const
{
    for (int i = 0; i < 4; ++i) if (flowBox[i].expanded (8, 4).contains (p)) return i;
    return -1;
}

void SchoolBody::mouseEnter (const juce::MouseEvent& e) { mouseMove (e); }
void SchoolBody::mouseExit (const juce::MouseEvent&) { hoverStage.clear(); repaint(); }
void SchoolBody::mouseMove (const juce::MouseEvent& e)
{
    const auto it = idOf.find (e.eventComponent);
    juce::String h = "Hover over any control to learn what it does. Play the keys below, or your MIDI keyboard.";
    if (it != idOf.end()) h = tipFor (it->second);
    std::vector<juce::String> hs;
    const int stage = stageAt (e.getEventRelativeTo (this).getPosition());
    if (stage >= 0)
    {
        const char* names[4] = { "OSCILLATORS: make the raw tone. Hover shows the knobs that shape it.", "FILTER: removes frequencies and shapes brightness.",
                                 "AMP: shapes loudness over time with the amp envelope.", "OUTPUT: the final level." };
        h = names[stage];
        if (stage == 0) hs = { "o1wave", "o1pw", "o1oct", "o2wave", "o2oct", "o2detune", "mix", "sub", "noise" };
        else if (stage == 1) hs = { "ftype", "cutoff", "res", "envamt", "keytrack", "flta", "fltd", "flts", "fltr" };
        else if (stage == 2) hs = { "ampa", "ampd", "amps", "ampr" };
        else hs = { "volume" };
    }
    if (h != helpText || hs != hoverStage) { helpText = h; hoverStage = hs; repaint(); }
}

// ------------------------------------------------------------------------------------------------
void SchoolBody::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    g.setColour (ink); g.setFont (juce::Font (juce::FontOptions (22.f, juce::Font::bold)));
    g.drawText ("SYNTH SCHOOL", 18, 10, 190, 28, juce::Justification::left);
    g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::Font (juce::FontOptions (11.f)));
    g.drawText ("Learn by playing", 190, 16, 100, 20, juce::Justification::left);

    for (auto& s : sections)
    {
        auto b = s.bounds.toFloat();
        g.setColour (panelCol); g.fillRoundedRectangle (b, 7.f);
        g.setColour (s.colour.withAlpha (0.35f)); g.drawRoundedRectangle (b, 7.f, 1.f);
        g.setColour (s.colour); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (s.title, s.bounds.getX() + 10, s.bounds.getY() + 3, s.bounds.getWidth() - 20, 16, juce::Justification::left);
    }
    auto frame = [&] (juce::Rectangle<int> r, const char* t, juce::Colour c)
    {
        g.setColour (panelCol); g.fillRoundedRectangle (r.toFloat(), 7.f);
        g.setColour (c.withAlpha (0.35f)); g.drawRoundedRectangle (r.toFloat(), 7.f, 1.f);
        g.setColour (c); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (t, r.getX() + 10, r.getY() + 3, r.getWidth() - 20, 16, juce::Justification::left);
    };
    frame (flowArea, "SIGNAL FLOW  (hover)", cOscC);
    frame (filterArea, "FILTER RESPONSE", cFltC); frame (envArea, "ENVELOPES  (blue amp, yellow filter)", cAmpC); frame (scopeArea, "OUTPUT SCOPE", cOutC);
    drawFlow (g, flowArea.toFloat());
    drawFilterPlot (g, filterArea.reduced (8, 22).toFloat());
    drawEnvPlot (g, envArea.reduced (8, 22).toFloat());
    drawScope (g, scopeArea.reduced (8, 22).toFloat());

    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (12.f, (float) kH - 36.f, (float) kW - 24.f, 28.f, 6.f);
    g.setColour (ink.withAlpha (0.8f)); g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.drawFittedText (helpText, 22, kH - 36, kW - 44, 28, juce::Justification::centredLeft, 2);
}

void SchoolBody::paintOverChildren (juce::Graphics& g)
{
    const float pulse = 0.55f + 0.45f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.006f);
    auto ring = [&] (const juce::String& id, juce::Colour c, float a)
    {
        auto it = byId.find (id);
        if (it == byId.end()) return;
        auto b = it->second->getBounds().toFloat().expanded (3.f);
        g.setColour (c.withAlpha (a)); g.drawRoundedRectangle (b, 8.f, 2.f);
        g.setColour (c.withAlpha (a * 0.15f)); g.fillRoundedRectangle (b, 8.f);
    };
    for (auto& id : highlights) ring (id, juce::Colour (0xfff2f27a), pulse);
    for (auto& id : hoverStage) ring (id, ink, 0.6f);
}

void SchoolBody::drawFlow (juce::Graphics& g, juce::Rectangle<float> r)
{
    (void) r;
    const char* names[4] = { "OSC", "FILTER", "AMP", "OUT" };
    const juce::Colour cols[4] = { cOscC, cFltC, cAmpC, cOutC };
    auto& e = proc.engine();
    const float lv[4] = { e.tapOsc.load(), e.tapFilter.load(), e.tapOut.load(), e.tapOut.load() };
    const auto p = proc.readParams();
    juce::String sub[4];
    const char* waves[4] = { "sine", "tri", "saw", "sq" };
    sub[0] = juce::String (waves[p.o1Wave]) + (p.mix > 0.01f ? " + " + juce::String (waves[p.o2Wave]) : juce::String());
    const char* ft[3] = { "low-pass", "high-pass", "band-pass" };
    sub[1] = ft[p.fType];
    sub[2] = p.ampS < 0.05f ? "pluck" : p.ampA > 300 ? "swell" : "sustain";
    sub[3] = juce::String (p.volumeDb, 0) + " dB";
    for (int i = 0; i < 4; ++i)
    {
        auto b = flowBox[i].toFloat();
        const bool hot = std::find (hoverStage.begin(), hoverStage.end(), juce::String (i == 0 ? "o1wave" : i == 1 ? "cutoff" : i == 2 ? "ampa" : "volume")) != hoverStage.end();
        g.setColour (cols[i].withAlpha (hot ? 0.28f : 0.12f)); g.fillRoundedRectangle (b, 6.f);
        g.setColour (cols[i].withAlpha (0.7f)); g.drawRoundedRectangle (b, 6.f, 1.2f);
        g.setColour (ink); g.setFont (juce::Font (juce::FontOptions (12.f, juce::Font::bold)));
        g.drawText (names[i], b.withHeight (18.f).withTrimmedLeft (6.f), juce::Justification::centredLeft);
        g.setColour (ink.withAlpha (0.6f)); g.setFont (juce::Font (juce::FontOptions (10.5f)));
        g.drawText (sub[i], b.withTrimmedTop (b.getHeight() - 18.f).withTrimmedLeft (6.f), juce::Justification::centredLeft);
        // level meter
        auto m = juce::Rectangle<float> (b.getRight() - 14.f, b.getY() + 6.f, 8.f, b.getHeight() - 12.f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (m, 3.f);
        const float h = m.getHeight() * juce::jlimit (0.f, 1.f, std::sqrt (juce::jlimit (0.f, 1.f, lv[i])));
        g.setColour (cols[i]); g.fillRoundedRectangle (m.withTop (m.getBottom() - h), 3.f);
        if (i < 3)
        {
            const float ax = b.getRight() + 3.f, ay = b.getCentreY();
            g.setColour (ink.withAlpha (0.5f)); g.drawLine (ax, ay, ax + 14.f, ay, 1.5f);
            juce::Path tri; tri.addTriangle (ax + 14.f, ay - 4.f, ax + 14.f, ay + 4.f, ax + 19.f, ay); g.fillPath (tri);
        }
    }
}

void SchoolBody::drawFilterPlot (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto p = proc.readParams();
    juce::Path line, fill;
    const int n = 160;
    for (int i = 0; i <= n; ++i)
    {
        const float f = 20.f * std::pow (1000.f, (float) i / n);
        float db = 20.f * std::log10 (std::max (1e-4f, ss::filterMagnitude (p.fType, p.cutoff, p.res, f)));
        db = juce::jlimit (-36.f, 24.f, db);
        const float x = r.getX() + r.getWidth() * (float) i / n, y = r.getBottom() - r.getHeight() * (db + 36.f) / 60.f;
        if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, r.getBottom()); fill.lineTo (x, y); } else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (r.getRight(), r.getBottom()); fill.closeSubPath();
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    const float y0 = r.getBottom() - r.getHeight() * 36.f / 60.f;
    g.drawLine (r.getX(), y0, r.getRight(), y0, 1.f);
    g.setColour (cFltC.withAlpha (0.15f)); g.fillPath (fill);
    g.setColour (cFltC); g.strokePath (line, juce::PathStrokeType (2.f));
    const float cx = r.getX() + r.getWidth() * std::log (std::max (p.cutoff, 20.f) / 20.f) / std::log (1000.f);
    g.setColour (ink.withAlpha (0.4f)); g.drawLine (cx, r.getY(), cx, r.getBottom(), 1.f);
    g.setFont (juce::Font (juce::FontOptions (10.f))); g.setColour (ink.withAlpha (0.45f));
    g.drawText ("20 Hz", r.withHeight (12.f), juce::Justification::topLeft);
    g.drawText ("20 kHz", r.withHeight (12.f), juce::Justification::topRight);
}

void SchoolBody::drawEnvPlot (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto p = proc.readParams();
    auto curve = [&] (float a, float d, float s, float rel, juce::Colour c)
    {
        const float hold = 0.25f * (a + d + rel + 200.f);
        const float total = a + d + hold + rel;
        juce::Path path;
        const int n = 200;
        for (int i = 0; i <= n; ++i)
        {
            const float t = total * (float) i / n;
            float v;
            if (t < a) v = t / a;
            else if (t < a + d) v = s + (1.f - s) * std::exp (-4.6f * (t - a) / d);
            else if (t < a + d + hold) v = s + (1.f - s) * std::exp (-4.6f);
            else v = (s + (1.f - s) * std::exp (-4.6f)) * std::exp (-4.6f * (t - a - d - hold) / rel);
            const float x = r.getX() + r.getWidth() * (float) i / n, y = r.getBottom() - r.getHeight() * 0.92f * juce::jlimit (0.f, 1.f, v);
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (path, juce::PathStrokeType (2.f));
    };
    // draw both on the same time scale
    const float scale = std::max ({ p.ampA + p.ampD + p.ampR, p.fltA + p.fltD + p.fltR, 1.f });
    (void) scale;
    curve (p.fltA, p.fltD, p.fltS, p.fltR, cFltC);
    curve (p.ampA, p.ampD, p.ampS, p.ampR, cAmpC);
}

void SchoolBody::drawScope (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto& e = proc.engine();
    const int pos = e.scopePos.load();
    juce::Path path;
    for (int i = 0; i < ss::kScope; ++i)
    {
        const float v = e.scope[(size_t) ((pos + i) % ss::kScope)].load (std::memory_order_relaxed);
        const float x = r.getX() + r.getWidth() * (float) i / (ss::kScope - 1), y = r.getCentreY() - juce::jlimit (-1.f, 1.f, v) * r.getHeight() * 0.48f;
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY(), 1.f);
    g.setColour (cOutC); g.strokePath (path, juce::PathStrokeType (1.5f));
}

// ------------------------------------------------------------------------------------------------
SynthSchoolEditor::SynthSchoolEditor (SynthSchoolProcessor& p) : AudioProcessorEditor (&p), body (p)
{
    addAndMakeVisible (body);
    setResizable (true, true);
    setResizeLimits (800, 489, 1900, 1163);
    getConstrainer()->setFixedAspectRatio ((double) SchoolBody::kW / SchoolBody::kH);
    setSize (SchoolBody::kW, SchoolBody::kH);
}
SynthSchoolEditor::~SynthSchoolEditor() = default;

void SynthSchoolEditor::resized()
{
    body.setBounds (0, 0, SchoolBody::kW, SchoolBody::kH);
    body.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) SchoolBody::kW));
}
