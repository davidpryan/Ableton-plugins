#pragma once

#include "params/Parameters.h"
#include "dsp/Modulation.h"
#include "dsp/Lfo.h"
#include "dsp/fx/FxRack.h"
#include <functional>

namespace tessera
{

class TesseraProcessor;

//==============================================================================
/**
    Used by the factory preset definitions: starts from the init patch, then sets values.
    All values are PLAIN values (Hz, seconds, dB, choice index, 0/1 for bools).
*/
class PresetBuilder
{
public:
    PresetBuilder();

    PresetBuilder& set (PID p, float plainValue);
    PresetBuilder& wavetable (int osc, const juce::String& factoryTableName);
    /** amount -1..1 in normalised parameter units (0.5 = half the knob's travel). */
    PresetBuilder& route (ModSource src, PID dest, float amount, bool bipolar = false, ModSource aux = ModSource::None, float curve = 0.0f);
    PresetBuilder& lfoShape (int lfo, const LfoShape& shape);
    PresetBuilder& fxOrder (std::initializer_list<FxType> order);   // listed effects first, the rest keep default order
    PresetBuilder& macroName (int macro, const juce::String& name);
    PresetBuilder& description (const juce::String& text);

    /** Produces the full state tree (same format as a saved preset). */
    juce::ValueTree build (const juce::String& name, const juce::String& category, const juce::String& author) const;

private:
    std::array<float, kNumParams> values;
    std::array<juce::String, kNumOscs> tables;
    std::vector<ModSlot> slots;
    std::array<LfoShape, kNumLfos> shapes;
    FxRack::Order order;
    std::array<juce::String, kNumMacros> macroNames;
    juce::String desc;
};

struct FactoryPreset
{
    const char* name;
    const char* category;
    std::function<void (PresetBuilder&)> build;
};

/** The factory library (defined in FactoryPresets.cpp). */
const std::vector<FactoryPreset>& getFactoryPresets();

/** Categories used by the browser, in display order. */
juce::StringArray presetCategories();

//==============================================================================
/** Browses, loads and saves presets. Message thread only. */
class PresetManager
{
public:
    struct Info
    {
        juce::String name, category, author;
        bool isFactory = false;
        int factoryIndex = -1;
        juce::File file;
        bool favourite = false;
        juce::String key() const { return isFactory ? "factory:" + name : file.getFullPathName(); }
    };

    explicit PresetManager (TesseraProcessor& processor);

    static juce::File getUserPresetFolder();      // Documents/Tessera/Presets
    static juce::File getUserWavetableFolder();   // Documents/Tessera/Wavetables
    static juce::String getPresetExtension() { return ".tesspreset"; }

    void rescan();
    const std::vector<Info>& getPresets() const { return presets; }

    bool load (const Info& info);
    bool loadByIndex (int index);
    void loadInit();
    bool save (const juce::String& name, const juce::String& category, const juce::String& author, const juce::String& description);
    bool deleteUserPreset (const Info& info);
    bool importPresetFile (const juce::File& file);   // copies into the user folder and loads it

    void next();
    void previous();
    int getCurrentIndex() const { return currentIndex; }
    juce::String getCurrentName() const { return currentName; }
    juce::String getCurrentCategory() const { return currentCategory; }
    juce::String getCurrentAuthor() const { return currentAuthor; }
    juce::String getCurrentDescription() const { return currentDescription; }
    void setCurrentNameFromState (const juce::ValueTree& state);

    void toggleFavourite (const Info& info);
    bool isFavourite (const Info& info) const;

    // A/B compare
    void storeAB (int slot);    // copies current state into slot 0 (A) or 1 (B)
    void recallAB (int slot);
    int getActiveAB() const { return activeAB; }
    void switchAB();            // stores current into the active slot, recalls the other one

    /** Listeners are told when the current preset or the list changes. */
    std::function<void()> onChange;

private:
    void loadFavourites();
    void saveFavourites();
    void notify() { if (onChange) onChange(); }

    TesseraProcessor& processor;
    std::vector<Info> presets;
    juce::StringArray favourites;
    int currentIndex = -1;
    juce::String currentName { "Init" }, currentCategory { "Init" }, currentAuthor, currentDescription;
    std::array<juce::ValueTree, 2> abStates;
    int activeAB = 0;
};

} // namespace tessera
