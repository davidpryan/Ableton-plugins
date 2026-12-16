#pragma once
#include "Engine/PadEngine.h"
#include "Engine/Sequencer.h"
#include "Library.h"
#include "Presets.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace sm
{
// Where a pad's sound comes from.
struct PadSource
{
    enum class Type { Empty, File, Gen };
    Type type = Type::Empty;
    juce::String path;      // Type::File
    GenSpec gen;            // Type::Gen
    juce::String name;
    Category category = Category::Other;
    bool missing = false;   // file not found on load
};

// Default roles for the eight pads (used by kit generation and the pattern generator).
inline Category padRole(int pad)
{
    static const Category r[kNumPads] = { Category::Kick, Category::Snare, Category::Clap, Category::ClosedHat,
                                          Category::OpenHat, Category::Tom, Category::Perc, Category::Cymbal };
    return r[pad & 7];
}

class SampleMapProcessor : public juce::AudioProcessor
{
public:
    SampleMapProcessor();
    ~SampleMapProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sample Map"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return (int) factoryKits().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- Used by the editor (message thread) ----
    juce::AudioProcessorValueTreeState apvts;
    juce::SharedResourcePointer<Library> library;
    Pattern pattern;

    void applyKit(int index);
    bool setPadFile(int pad, const juce::File& f);
    void setPadGen(int pad, const GenSpec& spec);
    void clearPad(int pad);
    PadSource getPadSource(int pad) const { return sources[(size_t) pad]; }
    std::shared_ptr<const SampleData> getPadSample(int pad) const { return owned[(size_t) pad]; }
    Features getPadFeatures(int pad) const { return padFeatures[(size_t) pad]; }

    void triggerPad(int pad, float velocity = 1.0f);
    void previewFile(const juce::File& f);
    void previewSample(std::shared_ptr<const SampleData> s);

    // Kit tools
    void randomKit(uint32_t seed, bool fromLibrary);
    void kitFromRegion(float cx, float cy, float radius);
    // Steps through the nearest library sounds to the pad's current sound (+1 next, -1 previous).
    bool swapSimilar(int pad, int direction);
    // Generator: new sound for the pad's role (or a variation of its current sound).
    void generateForPad(int pad, Category c, float variation, bool variationOfCurrent, uint32_t seed);
    juce::File saveGeneratedToLibrary(int pad);

    // Export: renders a pad with its settings to WAV, or writes the pattern as MIDI.
    juce::File renderPadToFile(int pad, const juce::File& dest) const;
    juce::File writePatternMidi(const juce::File& dest) const;
    juce::File exportKit(const juce::File& folder) const;

    void generatePatternFor(PatternStyle style, uint32_t seed, int onlyLane = -1);

    std::atomic<bool> locked[kNumPads] {};
    std::atomic<int> choke[kNumPads] {};
    std::atomic<bool> reverse[kNumPads] {};
    std::atomic<bool> internalPlay { false };
    std::atomic<bool> hoverPreview { true };
    juce::String kitName { "Init 808 Kit" };

    int getCurrentStep() const { return sequencer.currentStep(); }
    bool isHostPlaying() const { return hostPlaying.load(); }
    float takePadActivity(int pad) { return engine.takePadPeak(pad); }
    std::atomic<int> stateVersion { 0 }; // bumped when pads or pattern change outside the editor

    static juce::String padParamId(int pad, const char* name) { return "p" + juce::String(pad + 1) + "_" + name; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void installSample(int pad, std::shared_ptr<const SampleData> s, const PadSource& src);
    void retire(std::shared_ptr<const SampleData> s);
    PadParams currentPadParams(int pad) const;
    juce::ValueTree padsToTree() const;
    void padsFromTree(const juce::ValueTree& t);

    PadEngine engine;
    Sequencer sequencer;
    std::array<PadSource, kNumPads> sources;
    std::array<std::shared_ptr<const SampleData>, kNumPads> owned;
    std::array<Features, kNumPads> padFeatures;
    std::array<std::vector<int>, kNumPads> similarChain;
    std::shared_ptr<const SampleData> previewOwned;
    std::vector<std::pair<std::shared_ptr<const SampleData>, juce::uint32>> retired;
    juce::CriticalSection retireLock;

    std::atomic<uint32_t> uiTriggers { 0 };
    std::atomic<float> uiVelocity[kNumPads] {};
    std::atomic<bool> previewPending { false };
    std::atomic<bool> hostPlaying { false };
    std::vector<Sequencer::Trigger> seqTriggers;
    std::vector<PadEvent> events;
    struct NoteOff { int samplesLeft; int note; };
    std::vector<NoteOff> pendingOffs;
    std::vector<float> scratchL, scratchR;
    bool wasPlaying = false;
    int currentProgram = 0;
    double sr = 48000.0;
    std::array<std::atomic<float>*, kNumPads> pLevel {}, pPan {}, pTune {}, pDecay {}, pFilter {}, pStart {}, pMute {};
    std::atomic<float>* pMaster = nullptr; std::atomic<float>* pSwing = nullptr; std::atomic<float>* pFollow = nullptr;
    std::atomic<float>* pRate = nullptr; std::atomic<float>* pVelSens = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SampleMapProcessor)
};
} // namespace sm
