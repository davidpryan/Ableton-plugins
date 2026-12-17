#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MotionEngine.h"
#include "Presets.h"

class MotionFxProcessor : public juce::AudioProcessor
{
public:
    MotionFxProcessor();
    ~MotionFxProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Motion FX"; }
    bool acceptsMidi() const override { return true; }   // note-ons can retrigger MIDI-triggered shaper lanes
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // drawn shapes (message thread); setShape also updates the audio thread's lookup table
    const motion::Shape& getShape (int lane) const { return shapes[(size_t) juce::jlimit (0, motion::kLanes - 1, lane)]; }
    void setShape (int lane, const motion::Shape&, bool notifyHost = true);
    std::atomic<int> shapeVersion { 0 };

    // user presets: XML files in Documents/Motion FX/Presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // glitch randomizer (message thread): re-rolls the 16 steps from the Density / Variety / Mutate knobs
    void randomizeGlitch();
    void undoRandomize();
    bool canUndoRandomize() const { return hasUndo; }
    void toggleStepLock (int step) { lockMask ^= (1u << (unsigned) juce::jlimit (0, 15, step)); }
    bool isStepLocked (int step) const { return ((lockMask >> (unsigned) juce::jlimit (0, 15, step)) & 1u) != 0; }
    uint32_t lockMask = 0;

    // macro morph pad: four corner scenes of motion::extras::kMorphDest values (message thread writes, audio thread reads)
    static const juce::StringArray& morphDestNames();
    static const juce::StringArray& morphDestIds();
    void storeScene (int corner);               // capture the current knob values into a corner
    float getScene (int corner, int dest) const { return scene[(size_t) corner][(size_t) dest].load(); }
    void resetScenes();

    // for the UI
    std::atomic<float> outLevel { 0.f };
    std::atomic<double> hostBpm { 120.0 };
    motion::Engine engine;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray divisionNames();
    static juce::StringArray targetNames();
    static juce::StringArray glitchNames();
    static juce::StringArray lfoShapeNames();

private:
    motion::Params readParams();
    void cacheParamPointers();
    struct LanePtrs { std::atomic<float> *on, *target, *band, *trigger, *sync, *rate, *hz, *depth, *phase, *res; };
    struct ParamPtrs
    {
        std::atomic<float> *tremOn, *tremShape, *tremSync, *tremRate, *tremHz, *tremDepth, *tremStereo;
        std::atomic<float> *panOn, *panShape, *panSync, *panRate, *panHz, *panDepth, *panPhase;
        std::atomic<float> *stOn, *stMidi, *stRate, *stGate, *stDecay, *stAccel, *stReverse, *stMix;
        std::atomic<float> *mpOn, *mpX, *mpY, *mpAmt;
        std::array<std::atomic<float>*, motion::extras::kMorphDest> dest;
        std::atomic<float> *shOn, *shMix, *smooth, *xlo, *xhi, *trig;
        std::array<LanePtrs, motion::kLanes> lane;
        std::atomic<float> *htOn, *htMix, *tapeStop, *htSpeed, *htCycle, *htMode, *htSmooth, *htTone, *tapeTime;
        std::atomic<float> *glOn, *glMix, *glDiv, *glLen, *glRepeat, *glCrush, *glRes, *glChance, *glVar, *output;
        std::array<std::atomic<float>*, motion::kSteps> steps;
    } pp {};
    void writeShapesToState (juce::ValueTree&) const;
    void writeShapesOnly (juce::ValueTree&) const;
    void readMorphFromState (const juce::ValueTree&);
    void readShapesFromState (const juce::ValueTree&);

    std::array<motion::Shape, motion::kLanes> shapes;
    std::array<std::array<std::atomic<float>, motion::extras::kMorphDest>, motion::extras::NumCorners> scene;
    std::array<int, motion::kSteps> undoPattern {};
    bool hasUndo = false;
    uint32_t rndSeed = 1;
    int heldNotes = 0;
    std::vector<int> midiTrig;
    double sr = 44100.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionFxProcessor)
};
