// Song Coach editor pages. Each page is a component bound to the processor's parameters.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"
#include "Widgets.h"
#include <functional>
#include <memory>

namespace scui {

// State shared between pages (message thread only).
struct Shared
{
    int editProg = 0;                // progression being edited (0 verse, 1 chorus, 2 bridge)
    int selSection = 0;              // section shown in the piano roll
    int selSlot = -1;                // selected progression slot
    bool hasCoachChord = false;      // the user picked a chord to ask about
    int coachOff = 0, coachType = 0;
    std::shared_ptr<const SongCoachProcessor::Rendered> rendered;
    std::function<void (int)> showPage;
};

struct Ctx
{
    SongCoachProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    Shared& shared;
    std::function<void (juce::Component&, const juce::String&, const juce::String&)> describe;
    std::function<void (Knob&, const juce::String&, const juce::String&)> describeKnob;
    int  getInt (const char* id) const { return proc.getInt (id); }
    int  keyRoot() const { return proc.getInt (ids::keyRoot); }
    int  scaleIdx() const { return proc.getInt (ids::scale); }
    bool minor() const { return sc::scaleIsMinorish (scaleIdx()); }
    bool flats() const { return sc::keyUsesFlats (keyRoot(), scaleIdx()); }
    juce::String chordName (int off, int type) const { return sc::chordLabel (keyRoot(), off, type, flats()); }
    juce::String roman (int off, int type) const { return sc::romanNumeral ((keyRoot() + off) % 12, type, keyRoot()); }
    std::vector<int> chordNotes (int off, int type) const;      // voiced for auditioning
};

class Caption : public juce::Component
{
public:
    explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        g.drawText (text.toUpperCase(), getLocalBounds(), juce::Justification::centredLeft, true);
    }
    juce::String text;
};

class Page : public juce::Component
{
public:
    explicit Page (Ctx& c) : ctx (c) {}
    virtual void refresh (bool /*slow*/) {}
protected:
    Ctx& ctx;
};

std::unique_ptr<Page> makeCoachPage (Ctx&);
std::unique_ptr<Page> makeSongPage (Ctx&);
std::unique_ptr<Page> makePartsPage (Ctx&);
std::unique_ptr<Page> makeLearnPage (Ctx&);
std::unique_ptr<Page> makeCheckPage (Ctx&);

juce::Colour functionColour (sc::Function);
juce::String functionTag (sc::Function);

} // namespace scui
