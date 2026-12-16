#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/Garden.h"
#include "Engine/Matcher.h"
#include "Engine/SynthEngine.h"
#include "Presets.h"
#include <mutex>

class SeedSynthProcessor;

// Runs sound matching on a background thread so the audio and the UI never wait for it.
class MatchWorker : public juce::Thread
{
public:
    MatchWorker() : juce::Thread("Seed Synth match") {}
    ~MatchWorker() override { stopThread(4000); }

    bool loadTarget(const std::vector<float>& mono, double sampleRate);
    void begin(const seed::Genome& start, std::vector<seed::Genome> extras, const seed::MatchConfig& cfg);
    void cancel() { signalThreadShouldExit(); }

    std::atomic<float> progress { 0 }, bestPercent { 0 };
    std::atomic<bool> busy { false }, resultReady { false };

    // valid while not busy
    std::vector<float> targetAudio;
    float targetNote = 60, targetSeconds = 0;
    bool targetPitched = false;
    seed::Genome bestGenome {};
    std::vector<seed::Genome> results;

private:
    void run() override;
    seed::Matcher matcher;
    seed::Genome startGenome {};
    std::vector<seed::Genome> extraGenomes;
    seed::MatchConfig config;
};

class SeedSynthProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::Timer
{
public:
    SeedSynthProcessor();
    ~SeedSynthProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return (int) seed::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- parameters
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* geneParam(int g) const { return geneParams[(size_t) g]; }
    seed::Genome currentGenome() const;
    bool isTonal() const { return tonalParam->load() > 0.5f; }
    void applyGenome(const seed::Genome& g);
    void setGene(int gene, float value01);

    // ---- garden (message thread only)
    seed::Garden& getGarden() { return garden; }
    int getSelected() const { return selected; }   // -1 = the seed, 0..7 = a branch
    seed::Genome genomeOf(int node) const { return node < 0 ? garden.getSeed() : garden.child(node); }
    void selectNode(int node, bool audition);
    void setBranchLength(int branch, float length);
    void plantCurrent();
    void plantNode(int node);
    void crossbreed(int a, int b);
    void newBranches();
    void randomSeed();
    void undo();
    void redo();
    void setLocked(seed::Group g, bool locked);
    void setMutation(float m);
    bool auditionOnClick = true;

    // ---- presets
    void applyFactoryPreset(int index);
    juce::String getPresetName() const { return presetName; }
    static juce::File userPresetDirectory();
    juce::Array<juce::File> userPresetFiles() const;
    bool saveUserPreset(const juce::File& file);
    bool loadUserPreset(const juce::File& file);

    // ---- sound matching
    bool loadMatchTarget(const juce::File& file, juce::String& error);
    void startMatch();
    void stopMatch() { worker.cancel(); }
    bool isMatching() const { return worker.busy.load(); }
    float getMatchProgress() const { return worker.progress.load(); }
    float getMatchPercent() const { return worker.bestPercent.load(); }
    bool hasMatchTarget() const { return !worker.targetAudio.empty(); }
    const std::vector<float>& getMatchTargetAudio() const { return worker.targetAudio; }
    juce::String getMatchTargetInfo() const;
    float getLastMatchPercent() const { return lastMatchPercent; }

    // ---- activity
    juce::MidiKeyboardState keyboardState;
    void previewNode() { previewRequest.store(previewNote()); }
    int getActiveVoices() const { return activeVoices.load(); }
    float getOutputLevel() const { return outputLevel.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    int previewNote() const;
    void applySeedAndNotify();

    std::vector<juce::RangedAudioParameter*> geneParams;
    std::vector<std::atomic<float>*> geneRaw;
    std::atomic<float>* tonalParam = nullptr;
    std::atomic<float>* volumeParam = nullptr;
    std::atomic<float>* velocityParam = nullptr;

    seed::SynthEngine engine;
    std::vector<float> monoScratch;
    seed::Garden garden;
    int selected = -1;
    int currentFactory = 0;
    juce::String presetName { "First Seed" };

    MatchWorker worker;
    juce::File matchFile;
    juce::String matchFileName;
    float lastMatchPercent = -1;

    std::atomic<int> previewRequest { -1 };
    int previewPlaying = -1, previewSamplesLeft = 0;
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> outputLevel { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SeedSynthProcessor)
};
