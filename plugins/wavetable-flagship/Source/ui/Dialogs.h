#pragma once

#include "Widgets.h"
#include "../presets/PresetManager.h"

namespace tessera::ui
{

/** Fills the editor, dims what is behind and centres one card. Used instead of native dialog windows. */
class ModalHost : public juce::Component
{
public:
    ModalHost() { setVisible (false); setInterceptsMouseClicks (true, true); setWantsKeyboardFocus (true); }
    void show (std::unique_ptr<juce::Component> c);
    void close();
    bool isOpen() const { return card != nullptr; }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black.withAlpha (0.6f)); }
    void resized() override { if (card) card->setCentrePosition (getLocalBounds().getCentre()); }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey) { close(); return true; } return false; }
    void mouseDown (const juce::MouseEvent&) override {}
private:
    std::unique_ptr<juce::Component> card;
};

/** Formula-to-wavetable dialog. */
class FormulaDialog : public juce::Component
{
public:
    FormulaDialog (UiContext& c, int osc);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void apply();
    UiContext& ctx;
    int osc;
    juce::TextEditor formula;
    ParamCombo* unused = nullptr;
    juce::ComboBox presets, frames;
    juce::TextButton applyBtn { "Apply" }, closeBtn { "Close" };
    Caption title { "Formula wavetable", 14.0f, col::text, juce::Justification::centredLeft, true };
    Caption help { "x = phase (0..1), y = frame position (0..1).  Functions: sin cos tan abs sqrt exp log floor ceil saw sqr tri sign tanh round rand min max pow pulse(x,w) mod   Constants: pi e",
                   11.0f, col::textDim, juce::Justification::topLeft };
    Caption error { "", 11.5f, col::bad, juce::Justification::centredLeft };
    Caption framesCap { "Frames", 11.0f, col::textDim, juce::Justification::centredLeft };
    Caption presetCap { "Examples", 11.0f, col::textDim, juce::Justification::centredLeft };
    juce::StringArray exampleFormulas;
};

/** Preset browser overlay covering the main area. */
class PresetBrowser : public juce::Component, public Animated, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (UiContext& c);
    ~PresetBrowser() override;
    void open (bool showSaveForm = false);
    void close();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void tick() override {}
    void refresh();
    void syncSelection() { selectCurrent(); updateButtons(); }
    std::function<void()> onClose;
private:
    // ListBoxModel (used for both lists via a wrapper)
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    juce::Component* refreshComponentForRow (int row, bool isSelected, juce::Component* existing) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;

    struct CategoryModel : juce::ListBoxModel
    {
        PresetBrowser& owner;
        explicit CategoryModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return owner.categories.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int row) override;
    };

    void rebuildFiltered();
    void showSave();
    void doSave();
    void hideSave();
    void askDelete();
    void updateButtons();
    void selectCurrent();

    UiContext& ctx;
    CategoryModel catModel { *this };
    juce::StringArray categories;
    juce::String activeCategory { "All" };
    std::vector<int> filtered;   // indices into presetManager.getPresets()
    juce::ListBox catList { "cats", nullptr }, presetList { "presets", nullptr };
    juce::TextEditor search;
    juce::TextButton closeBtn { "Close" }, saveBtn { "Save..." }, deleteBtn { "Delete" }, importBtn { "Import..." },
                     folderBtn { "Open folder" }, initBtn { "Init" };
    Caption heading { "PRESETS", 13.0f, col::text, juce::Justification::centredLeft, true };
    Caption countCaption { "", 11.0f, col::textDim, juce::Justification::centredRight };
    Caption descTitle { "", 14.0f, col::text, juce::Justification::centredLeft, true };
    juce::Label descText;

    // save form
    struct SaveForm : public juce::Component
    {
        SaveForm();
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::TextEditor name, author, description;
        juce::ComboBox category;
        juce::TextButton save { "Save" }, cancel { "Cancel" };
        Caption lName { "Name", 11.0f, col::textDim, juce::Justification::centredLeft },
                lCat { "Category", 11.0f, col::textDim, juce::Justification::centredLeft },
                lAuthor { "Author", 11.0f, col::textDim, juce::Justification::centredLeft },
                lDesc { "Description", 11.0f, col::textDim, juce::Justification::centredLeft },
                err { "", 11.0f, col::bad, juce::Justification::centredLeft };
    } saveForm;
    // delete confirmation
    struct Confirm : public juce::Component
    {
        Confirm();
        void paint (juce::Graphics&) override;
        void resized() override;
        Caption text { "", 13.0f, col::text, juce::Justification::centred };
        juce::TextButton yes { "Delete" }, no { "Cancel" };
    } confirm;
    struct Scrim : juce::Component { Scrim() { setVisible (false); } void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black.withAlpha (0.55f)); } void mouseDown (const juce::MouseEvent&) override {} } scrim;
    PresetManager::Info pendingDelete;
    bool suppressSelect = false;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastCount = -1;
};

} // namespace tessera::ui
