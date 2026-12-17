// Chord Engine 1.1 - VOICING page: voicing modes (gospel / future bass), voice-leading view and reharmonization.
#pragma once
#include "Pages.h"

namespace ceui {

// Draws the progression as voiced chords on a pitch grid with lines joining each voice to its next position.
class VoiceLeadView : public juce::Component
{
public:
    struct Column { std::vector<int> notes; juce::String name, roman; };
    void set (std::vector<Column> cols, int selectedSlot, int activeSlot);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void (int slot)> onSelect;
private:
    juce::Rectangle<float> plotArea() const;
    std::vector<Column> columns;
    int selected = 0, active = -1;
};

class VoicingPage : public Page
{
public:
    explicit VoicingPage (Ctx&);
    void refresh (bool slow) override;
    void resized() override;
private:
    void rebuildOptions();
    void applyOption (int index);

    Section secMode { "Voicing mode" }, secReharm { "Reharmonize progression", ceui::pal::pink }, secView { "Voice leading" },
            secSubs { "Substitutions for the selected chord", ceui::pal::amber };
    ChoiceButtons mode;
    ParamToggle voiceLead;
    VoiceLeadView view;
    juce::TextButton subtleBtn { "Subtle" }, mediumBtn { "Medium" }, wildBtn { "Wild" };
    std::vector<std::unique_ptr<juce::TextButton>> optionBtns;
    std::vector<ce::ReharmOption> options;
    juce::Label blurb, reharmNote, subsNote;
    int selected = 0;
    juce::String lastSig;
};

} // namespace ceui
