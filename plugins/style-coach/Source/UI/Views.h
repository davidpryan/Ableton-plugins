#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/Advisor.h"
#include "../Core/Energy.h"
#include "../ReferenceTrack.h"

namespace sc::ui
{
using juce::Colour;
inline const Colour bg       { 0xff111318 };
inline const Colour panel    { 0xff191c23 };
inline const Colour panel2   { 0xff222631 };
inline const Colour edge     { 0xff2e3342 };
inline const Colour text     { 0xffdde2ee };
inline const Colour dim      { 0xff8b92a5 };
inline const Colour mixCol   { 0xff5ad1c4 };
inline const Colour targetCol{ 0xffb9a3ff };
inline const Colour refCol   { 0xffffb454 };
inline const Colour good     { 0xff3ed49b };
inline const Colour warn     { 0xffffb454 };
inline const Colour bad      { 0xffff5d6c };

Colour severityColour (int severity);
juce::Font font (float size, bool bold = false);

class LnF : public juce::LookAndFeel_V4
{
public:
    LnF();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.f); }
    juce::Font getPopupMenuFont() override { return font (13.f); }
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
};

//==============================================================================
/** Third-octave spectrum against the target range, with optional reference and difference views. */
class SpectrumView : public juce::Component
{
public:
    enum Mode { Fine, Broad, Difference };
    void setMode (Mode m) { mode = m; repaint(); }
    Mode getMode() const { return mode; }
    void setData (const Snapshot& mix, const Target& target, const Snapshot* ref, const juce::String& refName);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    void paintFine (juce::Graphics&, juce::Rectangle<float>, bool diff);
    void paintBroad (juce::Graphics&, juce::Rectangle<float>);
    float xForBand (float band, juce::Rectangle<float> r) const;

    Mode mode = Fine;
    Snapshot mix, ref;
    Target target;
    bool hasRef = false;
    juce::String refName;
    int hover = -1;
};

/** Loudness numbers and a 30 s short-term history with the goal line. */
class LoudnessView : public juce::Component
{
public:
    void setData (const Snapshot& s, const std::vector<float>& history, double goal, bool mastering, const Target& t);
    void paint (juce::Graphics&) override;

private:
    Snapshot snap;
    std::vector<float> hist;
    double goal = -14;
    bool mastering = false;
    Target target;
};

/** Stereo width per band against the target range, plus correlation. */
class WidthView : public juce::Component
{
public:
    void setData (const Snapshot& s, const Target& t, const Snapshot* ref);
    void paint (juce::Graphics&) override;

private:
    Snapshot snap, ref;
    bool hasRef = false;
    Target target;
};

/** Tone / Loudness / Dynamics / Width scores. */
class ScoreView : public juce::Component
{
public:
    void setScores (const Scores& s, bool valid) { scores = s; isValid = valid; repaint(); }
    void paint (juce::Graphics&) override;

private:
    Scores scores;
    bool isValid = false;
};

/** Scrollable tip cards. */
class TipsList : public juce::Component
{
public:
    void setTips (const std::vector<Tip>& tips, int width);
    void paint (juce::Graphics&) override;

private:
    struct Card { Tip tip; juce::TextLayout title, body; float height; };
    std::vector<Card> cards;
};

/** Reference overview waveform with a draggable loop region and playhead. */
class WaveformView : public juce::Component
{
public:
    std::function<void (double, double)> onRegion;
    std::function<void (double)> onSeek;
    void setTrack (ReferenceTrack::Ptr t) { track = t; repaint(); }
    void setRegion (juce::Range<double> r) { if (! dragging) { region = r; repaint(); } }
    void setPlayhead (double sec, bool active) { playhead = sec; playing = active; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    double secAt (float x) const;
    ReferenceTrack::Ptr track;
    juce::Range<double> region;
    double playhead = 0, dragStart = 0;
    bool playing = false, dragging = false;
};

/** Arrangement energy curve (0 to 100) over the song, with sections, the genre template behind it and a hover read-out. */
class EnergyView : public juce::Component
{
public:
    void setData (const ArrangementReport& r, const GenreTemplate* t);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override { hoverX = (float) getMouseXYRelative().x; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1; repaint(); }

private:
    ArrangementReport rep;
    GenreTemplate tpl;
    bool hasTpl = false;
    float hoverX = -1;
};

/** Checklist of the mix-mistake alerts: green when clear, red while active, amber when seen earlier. */
class AlertsView : public juce::Component
{
public:
    void setData (const AlertEngine& a, double now, bool hasAudio);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override { hover = rowAt (e.y); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    int rowAt (int y) const;
    std::array<AlertState, kNumAlerts> st {};
    double now = 0;
    bool audio = false;
    int hover = -1;
};
}
