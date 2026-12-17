// Renders the editor to PNG (run under xvfb-run on Linux): AlignScreenshot <outputDir>
// Writes editor-phase.png (a room mic analysed against a close mic) and editor-timing.png
// (a vocal double drifting against the lead).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>

static void snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    const double sr = 48000.0;
    AlignProcessor proc;
    auto layout = proc.getBusesLayout();
    layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
    if (! proc.setBusesLayout (layout)) std::printf ("could not enable the sidechain\n");
    proc.setRateAndBufferSizeDetails (sr, 512);
    proc.prepareToPlay (sr, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    std::mt19937 rng (5); std::normal_distribution<float> g (0.f, 1.f);

    // ---- Phase: snare close mic as reference, room mic 3.9 ms later, inverted, with room tone
    {
        const int len = (int) (3 * sr);
        std::vector<float> ref ((size_t) len);
        for (int i = 0; i < len; ++i)
        {
            const double t = std::fmod (i / sr, 0.5), env = std::exp (-t * 22.0);
            ref[(size_t) i] = (float) (0.35 * env * g (rng) + 0.5 * env * std::sin (6.2832 * 190.0 * t) + 0.25 * std::exp (-t * 8.0) * std::sin (6.2832 * 62.0 * t));
        }
        const double lag = 0.0039 * sr;
        al::Biquad lp; lp.setBandpass (sr, 900.0, 0.4);
        juce::AudioBuffer<float> buf (4, 512); juce::MidiBuffer midi;
        int pos = 0;
        auto run = [&] (int blocks)
        {
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < 512; ++i, ++pos)
                {
                    const int p = pos % len;
                    const float r = ref[(size_t) p];
                    const float m = -0.55f * al::interpAt (ref.data(), len, p - lag) + 0.3f * lp.process (0.02f * g (rng));
                    buf.setSample (0, i, m); buf.setSample (1, i, m);
                    buf.setSample (2, i, r); buf.setSample (3, i, r);
                }
                proc.processBlock (buf, midi);
                if (b % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
            }
        };
        run (40);
        proc.requestAnalyse();
        run (200);
        for (int k = 0; k < 40 && proc.ui.analyseState.load() != 4; ++k) { juce::MessageManager::getInstance()->runDispatchLoopUntil (100); run (5); }
        run (100);
        snap (*ed, out.getChildFile ("editor-phase.png"));
    }

    // ---- Timing: lead and double from the same "phrase" plan, the double wandering late then early
    {
        if (auto* p = proc.apvts.getParameter ("mode")) p->setValueNotifyingHost (1.f);
        if (auto* p = proc.apvts.getParameter ("trim")) p->setValueNotifyingHost (p->convertTo0to1 (12.f));
        std::uniform_real_distribution<double> u (0.0, 1.0);
        struct Syl { double s, l; int c; };
        std::vector<Syl> plan; double t = 0.1;
        while (t < 12.0) { const double l = 0.1 + 0.25 * u (rng); plan.push_back ({ t, l, (int) (u (rng) * 3) }); t += l + 0.05 + 0.2 * u (rng); }
        al::Biquad bl[3], bd[3];
        const double fc[3] = { 300, 1200, 4000 };
        for (int k = 0; k < 3; ++k) { bl[k].setBandpass (sr, fc[k], 1.0); bd[k].setBandpass (sr, fc[k], 1.0); }
        auto voice = [&] (double tt, al::Biquad* bp, float noise)
        {
            float y[3]; for (int k = 0; k < 3; ++k) y[k] = bp[k].process (noise);
            for (auto& s : plan)
                if (tt >= s.s && tt < s.s + s.l)
                {
                    const double ph = (tt - s.s) / s.l;
                    return (float) (std::min (1.0, ph * 12.0) * std::min (1.0, (1.0 - ph) * 5.0) * 1.2 * y[s.c]);
                }
            return 0.f;
        };
        juce::AudioBuffer<float> buf (4, 512); juce::MidiBuffer midi;
        long long n = 0;
        for (int b = 0; b < (int) (9.0 * sr / 512); ++b)
        {
            for (int i = 0; i < 512; ++i, ++n)
            {
                const double tt = n / sr;
                const double off = 0.035 * std::sin (6.2832 * tt / 7.0) + 0.008;
                const float lead = voice (tt, bl, g (rng)), dbl = 0.8f * voice (tt - off, bd, g (rng));
                buf.setSample (0, i, dbl); buf.setSample (1, i, dbl);
                buf.setSample (2, i, lead); buf.setSample (3, i, lead);
            }
            proc.processBlock (buf, midi);
            if (b % 20 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
        }
        snap (*ed, out.getChildFile ("editor-timing.png"));
    }
    ed.reset();
    return 0;
}
