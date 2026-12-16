// Renders the editor to PNG with a sung phrase and a few beatbox hits fed through it.
// Run under xvfb-run on Linux: HtmScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void feed(HumToMidiProcessor& proc, const std::vector<float>& sig)
{
    const int bs = 256;
    juce::AudioBuffer<float> buf(2, bs);
    for (size_t pos = 0; pos < sig.size(); pos += bs) {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < bs; ++s)
                buf.setSample(c, s, pos + (size_t) s < sig.size() ? sig[pos + (size_t) s] : 0.f);
        juce::MidiBuffer midi;
        proc.processBlock(buf, midi);
        if ((pos / bs) % 8 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(5);
    }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    const double sr = 48000.0;
    HumToMidiProcessor proc;
    proc.prepareToPlay(sr, 256);
    proc.applyPreset(1);   // Melody in C major
    proc.apvts.getParameter(ids::mode)->setValueNotifyingHost(proc.apvts.getParameter(ids::mode)->convertTo0to1(2.f));
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.setRecording(true);

    // A sung phrase with vibrato and slides, then beatbox sounds
    std::vector<float> sig;
    double ph = 0;
    const float melody[] = { 60, 62, 64, 67, 65.3f, 64, 62, 60.2f };
    for (float m : melody) {
        const int n = (int) (0.32 * sr);
        for (int i = 0; i < n; ++i) {
            const double t = i / sr;
            const double mm = m + 0.25 * std::sin(2 * juce::MathConstants<double>::pi * 5.5 * t) * std::min(1.0, t * 4);
            ph += 2 * juce::MathConstants<double>::pi * 440.0 * std::pow(2.0, (mm - 69) / 12) / sr;
            double v = 0;
            for (int k = 1; k <= 6; ++k) v += std::sin(k * ph) / (k * 1.3);
            const double env = std::min(1.0, std::min(t, 0.32 - t) / 0.01);
            sig.push_back((float) (0.25 * env * v));
        }
        sig.insert(sig.end(), (size_t) (0.06 * sr), 0.f);
    }
    sig.insert(sig.end(), (size_t) (0.2 * sr), 0.f);
    for (int cls : { 0, 2, 1, 2, 0, 0, 1, 2 }) {
        std::vector<float> r;
        hm::Beatbox::makeReference(cls, sr, r, (uint32_t) (cls + 3));
        r.resize((size_t) (0.18 * sr));
        sig.insert(sig.end(), r.begin(), r.end());
    }
    sig.insert(sig.end(), (size_t) (0.3 * sr), 0.f);
    feed(proc, sig);
    proc.setRecording(false);
    feed(proc, std::vector<float>(2048, 0.f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);

    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    auto file = out.getChildFile("hum-to-midi.png");
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
    std::printf("take: %d notes\n", proc.takeNoteCount());
    ed.reset();
    return 0;
}
