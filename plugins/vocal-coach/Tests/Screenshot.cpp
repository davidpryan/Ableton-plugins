// Renders the editor to PNG mid-way through a sing-along (a slightly off-pitch singer), after a range-finding phrase.
// Run under xvfb-run on Linux: VcScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void feed(VocalCoachProcessor& proc, const std::vector<float>& sig)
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

static void sing(std::vector<float>& sig, double& ph, double sr, double midi, double secs, double vib = 0.0)
{
    const int n = (int) (secs * sr);
    for (int i = 0; i < n; ++i) {
        const double t = i / sr;
        const double mm = midi + vib * std::sin(2 * juce::MathConstants<double>::pi * 5.5 * t);
        ph += 2 * juce::MathConstants<double>::pi * 440.0 * std::pow(2.0, (mm - 69) / 12) / sr;
        double v = 0;
        for (int k = 1; k <= 6; ++k) v += std::sin(k * ph) / (k * 1.3);
        const double env = std::min(1.0, std::min(t, secs - t) / 0.01);
        sig.push_back((float) (0.25 * env * v));
    }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    const double sr = 48000.0;
    VocalCoachProcessor proc;
    proc.prepareToPlay(sr, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());

    // 1. Free mode: sing low to high so the range finder has data.
    proc.applyFactory(18);
    std::vector<float> sig; double ph = 0;
    for (int n = 50; n <= 69; n += 1) sing(sig, ph, sr, n, 0.5);
    sing(sig, ph, sr, 62, 0.4); sig.insert(sig.end(), (size_t) (0.5 * sr), 0.f);
    feed(proc, sig);

    // 2. Twinkle Twinkle at 88 bpm, a little flat on some notes and sharp on others.
    proc.applyFactory(12);
    proc.startRun();
    sig.clear();
    sig.insert(sig.end(), (size_t) (4 * 60.0 / 88 * sr), 0.f);   // count-in
    const int root = 57; const float off[] = { 0.f, 0.05f, 0.f, -0.1f, 0.35f, 0.f, -0.45f, 0.f, 0.f, 0.f, 0.f, 0.5f };
    const int semis[] = { 0, 0, 7, 7, 9, 9, 7, 5, 5, 4, 4, 2 };
    const double beat = 60.0 / 88;
    for (int i = 0; i < 12; ++i) {
        const double dur = (i == 6 ? 2.0 : 1.0) * beat;
        sing(sig, ph, sr, root + semis[i] + off[i], dur, 0.12);
    }
    feed(proc, sig);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);

    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    auto file = out.getChildFile("vocal-coach.png");
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
    std::printf("accuracy %.2f over %d frames\n", proc.core.accuracy.load(), proc.core.scoredFrames.load());
    ed.reset();
    return 0;
}
