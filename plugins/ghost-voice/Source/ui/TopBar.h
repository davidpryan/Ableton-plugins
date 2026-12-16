#pragma once
#include "Widgets.h"

namespace gv::ui
{
class PresetNameButton : public juce::Button
{
public:
    PresetNameButton() : juce::Button ("preset") {}
    juce::String name; bool dirty = false;
    void paintButton (juce::Graphics&, bool hi, bool down) override;
};

class TopBar : public juce::Component
{
public:
    explicit TopBar (GhostVoiceProcessor&);
    ~TopBar() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                 // called at 30 Hz
    bool isHelpOn() const { return helpButton.getToggleState(); }
    std::function<void (bool)> onHelpToggled;
private:
    void showPresetMenu();
    void promptSave();
    void confirmDelete (juce::File);
    void recallSlot (int slot);
    void storeSlot (int slot);

    GhostVoiceProcessor& proc;
    IconButton prevButton { IconButton::Prev, "Previous preset" }, nextButton { IconButton::Next, "Next preset" };
    PresetNameButton nameButton;
    SlotButton slotA { "A" }, slotB { "B" };
    juce::TextButton storeButton { "Store" };
    IconButton undoButton { IconButton::Undo, "Undo" }, redoButton { IconButton::Redo, "Redo" };
    IconButton helpButton { IconButton::Help, "Show help for the control under the mouse" };
    juce::Component::SafePointer<juce::AlertWindow> alert;
    int lastSlot = -1;
};
} // namespace gv::ui
