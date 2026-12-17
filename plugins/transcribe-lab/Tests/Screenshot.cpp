// Renders the editor to PNG (run under xvfb-run on Linux): TranscribeLabScreenshot <outputDir>
// It loads a synthetic song (C G Am F at 112 BPM, tuned 20 cents sharp), waits for the analysis,
// then plays a loop at reduced speed and captures the waveform and chord-chart views.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>

static void addTone (juce::AudioBuffer<float>& b, double sr, double start, double dur, double f, float amp, float pan, int harm)
{
    const int a = (int) (start * sr), n = (int) (dur * sr);
    for (int i = 0; i < n && a + i < b.getNumSamples(); ++i)
    {
        const double t = i / sr, env = std::min (1.0, t / 0.01) * std::exp (-1.4 * t) * std::min (1.0, (dur - t) / 0.02);
        double v = 0; for (int h = 1; h <= harm; ++h) v += std::sin (2 * tl::kPi * f * h * t + h) / h;
        b.addSample (0, a + i, (float) (amp * env * v * (1 - pan)));
        b.addSample (1, a + i, (float) (amp * env * v * (1 + pan)));
    }
}

static juce::AudioBuffer<float> song (double sr)
{
    const double bpm = 112, beat = 60 / bpm, bar = 4 * beat, lead = 0.3, cents = 20;
    const int prog[][2] = { { 0, 0 }, { 7, 0 }, { 9, 1 }, { 5, 3 }, { 2, 4 }, { 7, 2 }, { 0, 0 }, { 4, 1 } };
    const int bars = 32;
    juce::AudioBuffer<float> b (2, (int) ((lead + bars * bar + 1) * sr));
    b.clear();
    auto hz = [&] (int m) { return 440.0 * std::pow (2.0, (m - 69 + cents / 100) / 12.0); };
    std::mt19937 rng (7); std::uniform_real_distribution<float> u (-1, 1);
    const int melody[] = { 76, 74, 72, 74, 76, 76, 76, 79, 72, 71, 69, 71, 72, 74, 76, 74 };
    for (int k = 0; k < bars; ++k)
    {
        const auto* c = prog[k % 8];
        const auto& ct = tl::chordTypes()[(size_t) c[1]];
        const double t0 = lead + k * bar;
        for (int s = 0; s < 4; s += 2)
            for (int i = 0; i < ct.count; ++i) { int m = 60 + c[0] + ct.iv[i]; if (m > 72) m -= 12; addTone (b, sr, t0 + s * beat, 2 * beat, hz (m), 0.08f, -0.3f, 6); }
        for (int s = 0; s < 4; ++s) addTone (b, sr, t0 + s * beat, beat * 0.9, hz (36 + c[0]), 0.2f, 0.f, 4);
        for (int s = 0; s < 4; ++s) addTone (b, sr, t0 + s * beat, beat * 0.95, hz (melody[(k * 4 + s) % 16]), 0.06f, 0.35f, 3);
        for (int s = 0; s < 4; ++s)
        {
            const int a = (int) ((t0 + s * beat) * sr);
            double ph = 0;
            for (int i = 0; i < (int) (0.25 * sr) && a + i < b.getNumSamples(); ++i)
            { const double t = i / sr; ph += 2 * tl::kPi * (50 + 90 * std::exp (-t * 30)) / sr; const float v = (float) (0.7 * std::exp (-t * 14) * std::sin (ph)); b.addSample (0, a + i, v); b.addSample (1, a + i, v); }
            const int h = (int) ((t0 + (s + 0.5) * beat) * sr);
            for (int i = 0; i < (int) (0.04 * sr) && h + i < b.getNumSamples(); ++i) { const float v = 0.06f * (float) std::exp (-i / sr * 80) * u (rng); b.addSample (0, h + i, v); b.addSample (1, h + i, v); }
        }
    }
    return b;
}

static void pump (TranscribeProcessor& proc, int blocks)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer m;
    for (int i = 0; i < blocks; ++i)
    {
        buf.clear(); proc.processBlock (buf, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
    }
}
static void snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt; file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    TranscribeProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* editor = dynamic_cast<TranscribeEditor*> (ed.get());

    proc.loadAudio (song (44100), 44100, "Demo song");
    for (int i = 0; i < 600 && (proc.analysing() || ! proc.getAnalysis()); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    auto an = proc.getAnalysis();
    if (an) std::printf ("Analysis: %s, %.1f BPM, tuning %+.1f c, %d chord events\n", tl::keyName (an->key).c_str(), an->bpm, an->tuningCents, (int) an->chords.size());

    auto preset = [&] (const juce::String& name) { for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName (i) == name) proc.applyFactory (i); };
    preset ("Slow: 75%");
    proc.seekSeconds (17.5);
    proc.loopBars (2);
    proc.play();
    pump (proc, 160);
    snap (*ed, out.getChildFile ("editor.png"));

    preset ("Speed Trainer: 60 to 100%");
    if (auto* p = proc.apvts.getParameter ("a440")) p->setValueNotifyingHost (1.f);
    proc.pause();
    pump (proc, 2);
    proc.seekSeconds (35.0);
    proc.loopBars (4);
    proc.play();
    pump (proc, 120);
    if (editor) editor->keyPressed (juce::KeyPress ('c', juce::ModifierKeys(), 'c'));
    snap (*ed, out.getChildFile ("chord-chart.png"));
    proc.pause();
    ed.reset();
    return 0;
}
