// Offline test harness for Tessera: renders notes through the full processor without a host.
#include "PluginProcessor.h"
#include "dsp/DspUtil.h"
#include "dsp/SpectralWarp.h"
#include "presets/GrowlMacros.h"
#include <iostream>

using namespace tessera;

static int failures = 0;
static void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
    if (! ok) ++failures;
}

static bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (c, i);
            if (! (v == v) || std::abs (v) > 1.0e6f) return false;
        }
    return true;
}

/** Renders `seconds` of audio with a note held for `holdSeconds`. */
static juce::AudioBuffer<float> render (TesseraProcessor& p, double sr, int block, double seconds, double holdSeconds,
                                        std::initializer_list<int> notes = { 48, 55, 60, 64 }, double* cpuOut = nullptr)
{
    p.setRateAndBufferSizeDetails (sr, block);
    p.prepareToPlay (sr, block);
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total);
    juce::AudioBuffer<float> buf (2, block);
    int pos = 0;
    const int offAt = (int) (holdSeconds * sr);
    bool on = false, off = false;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    while (pos < total)
    {
        const int n = juce::jmin (block, total - pos);
        buf.setSize (2, n, false, false, true);
        juce::MidiBuffer midi;
        if (! on) { for (int nn : notes) midi.addEvent (juce::MidiMessage::noteOn (1, nn, (juce::uint8) 100), 0); on = true; }
        if (! off && pos + n > offAt) { for (int nn : notes) midi.addEvent (juce::MidiMessage::noteOff (1, nn), juce::jmax (0, offAt - pos)); off = true; }
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
        pos += n;
    }
    if (cpuOut != nullptr) *cpuOut = (juce::Time::getMillisecondCounterHiRes() - t0) / (seconds * 1000.0) * 100.0;
    return out;
}

static void writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::String& name)
{
    auto dir = juce::File ("/tmp/tessera-test-out");
    dir.createDirectory();
    auto f = dir.getChildFile (name + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    if (auto os = f.createOutputStream())
    {
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
        if (w != nullptr) { os.release(); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const bool renderAll = argc > 1 && juce::String (argv[1]) == "--presets";

    // processors are large (voice pool), so keep them off the stack (Windows has a 1 MB main-thread stack)
    auto pOwner = std::make_unique<TesseraProcessor>();
    auto& p = *pOwner;
    std::cout << "sizeof(TesseraProcessor) = " << sizeof (TesseraProcessor) << " bytes" << std::endl;
    std::cout << "Tessera test harness: " << kNumParams << " parameters, "
              << FactoryTables::getNames().size() << " factory wavetables, "
              << getFactoryPresets().size() << " factory presets" << std::endl;

    // 1. init patch renders, finite, not silent, silent after release
    {
        auto out = render (p, 48000.0, 512, 3.0, 1.0);
        check (allFinite (out), "init patch output finite");
        const float peak = out.getMagnitude (0, 0, 48000);
        check (peak > 0.05f && peak < 4.0f, "init patch level sane (peak " + juce::String (peak, 3) + ")");
        check (out.getMagnitude (0, (int) (2.5 * 48000), (int) (0.5 * 48000)) < 1.0e-3f, "silent after release");
        writeWav (out, 48000.0, "init");
    }

    // 2. sample rates and block sizes
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 32, 333, 2048 })
        {
            auto out = render (p, sr, block, 0.5, 0.3);
            check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.01f,
                   "sr " + juce::String (sr) + " block " + juce::String (block));
        }

    // 3. every factory preset renders cleanly
    auto& pm = p.getPresetManager();
    double worstCpu = 0.0; juce::String worstName;
    for (int i = 0; i < (int) pm.getPresets().size(); ++i)
    {
        const auto& info = pm.getPresets()[(size_t) i];
        if (! info.isFactory) continue;
        pm.load (info);
        double cpu = 0.0;
        auto out = render (p, 48000.0, 256, 2.5, 1.2, { 48, 60, 63, 67 }, &cpu);
        const float peak = out.getMagnitude (0, out.getNumSamples());
        const bool ok = allFinite (out) && peak > 0.005f && peak < 8.0f;
        check (ok, "preset " + info.category + "/" + info.name + " peak " + juce::String (peak, 2) + " cpu " + juce::String (cpu, 1) + "%");
        if (cpu > worstCpu) { worstCpu = cpu; worstName = info.name; }
        if (renderAll) writeWav (out, 48000.0, "preset_" + juce::File::createLegalFileName (info.name));
    }
    std::cout << "  heaviest preset: " << worstName << " at " << worstCpu << "% of one core (4 notes)" << std::endl;

    // 4. state round trip
    {
        pm.loadByIndex (juce::jmin (1, (int) pm.getPresets().size() - 1));
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        auto qOwner = std::make_unique<TesseraProcessor>();
        auto& q = *qOwner;
        q.setStateInformation (mb.getData(), (int) mb.getSize());
        bool same = true;
        for (const auto& s : paramSpecs())
            if (std::abs (p.getParams().get (s.pid) - q.getParams().get (s.pid)) > 1.0e-4f) { same = false; std::cout << "    differs: " << s.id << std::endl; }
        check (same, "state round trip restores every parameter");
        check (p.getModMatrix().getNumUsedSlots() == q.getModMatrix().getNumUsedSlots(), "state round trip restores mod matrix");
    }

    // 5. stress: 32 voices, 16 unison, 3 oscillators, all FX
    {
        pm.loadInit();
        for (int o = 0; o < 3; ++o)
        {
            p.setParameterPlain (oscParam (o, PID::oscAOn), 1);
            p.setParameterPlain (oscParam (o, PID::oscAVoices), 16);
            p.setParameterPlain (oscParam (o, PID::oscAWarpMode), (float) WarpMode::Sync);
            p.setParameterPlain (oscParam (o, PID::oscAWarpAmt), 0.4f);
        }
        p.setParameterPlain (PID::flt1On, 1);
        p.setParameterPlain (PID::polyphony, 32);
        double cpu = 0.0;
        auto out = render (p, 48000.0, 512, 1.0, 0.8, { 36, 40, 43, 47, 48, 52, 55, 59, 60, 64, 67, 71, 72, 76, 79, 83 }, &cpu);
        check (allFinite (out), "stress patch finite");
        std::cout << "  stress (16 notes x 3 osc x 16 unison = 768 oscillators): " << cpu << "% of one core" << std::endl;
    }

    // 6. switching an effect on/off crossfades (no click), and NaNs never get into effect state
    {
        FxRack rack;
        rack.prepare (48000.0, 64);
        std::vector<float> v ((size_t) kNumParams);
        for (const auto& sp : paramSpecs()) v[(size_t) idx (sp.pid)] = sp.defaultValue;
        v[(size_t) idx (PID::fxCompOn)] = 1.0f;
        v[(size_t) idx (PID::fxCompThresh)] = 0.0f;
        v[(size_t) idx (PID::fxCompGain)] = 12.0f;
        juce::AudioBuffer<float> b (2, 32);
        FxContext fc;
        float prev = 0.0f, jump = 0.0f, last = 0.0f;
        auto runBlocks = [&] (int blocks, bool measure)
        {
            for (int k = 0; k < blocks; ++k)
            {
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 32; ++i) b.setSample (c, i, 0.5f);
                rack.process (b, 32, v.data(), fc);
                for (int i = 0; i < 32; ++i)
                {
                    const float x = b.getSample (0, i);
                    if (measure) jump = std::max (jump, std::abs (x - prev));
                    prev = x; last = x;
                }
            }
        };
        runBlocks (200, false);
        const float wet = last;
        v[(size_t) idx (PID::fxCompOn)] = 0.0f;
        runBlocks (40, true);
        check (wet > 1.0f && std::abs (last - 0.5f) < 1.0e-4f && jump < 0.02f,
               "fx off crossfades (wet " + juce::String (wet, 2) + ", max step " + juce::String (jump, 4) + ")");
        v[(size_t) idx (PID::fxCompOn)] = 1.0f;
        v[(size_t) idx (PID::fxReverbOn)] = 1.0f;
        b.setSample (0, 5, std::numeric_limits<float>::quiet_NaN());
        rack.process (b, 32, v.data(), fc);
        runBlocks (100, false);
        bool finite = true;
        for (int i = 0; i < 32; ++i) finite &= isFiniteSafe (b.getSample (0, i)) && isFiniteSafe (b.getSample (1, i));
        check (finite && std::abs (last) > 0.1f, "NaN input is scrubbed before the effects");
    }


    // 7. wave 2: spectral analysis/synthesis reproduces the wavetable, and each spectral warp behaves
    {
        auto table = FactoryTables::createByName ("Analog Saw");
        check (table != nullptr, "factory table available for spectral tests");
        if (table != nullptr)
        {
            // round trip: synthesise(analyse(frame)) matches the 1024-sample decimation of the source frame (band-limited saw)
            spectral::Spectrum sp = table->getSpectrum (0);
            std::array<float, spectral::kCycle + spectral::kGuard> cyc {};
            spectral::synthesise (sp, 40, cyc.data());
            const auto& src = table->getSourceFrames()[0];
            // compare against a mip with 40 harmonics at the same phase: correlate with source frame
            double dot = 0, a2 = 0, b2 = 0;
            for (int i = 0; i < spectral::kCycle; ++i) { const double a = cyc[(size_t) i], b = src[(size_t) (i * 2)]; dot += a * b; a2 += a * a; b2 += b * b; }
            const double corr = dot / std::sqrt (a2 * b2 + 1.0e-20);
            check (corr > 0.97, "spectral round trip matches the wavetable frame (correlation " + juce::String (corr, 4) + ")");

            // every spectral warp keeps its energy and produces finite output
            bool allOk = true;
            for (int m = (int) WarpMode::HarmStretch; m <= (int) WarpMode::SpecFold; ++m)
                for (float a : { 0.0f, 0.3f, 1.0f })
                {
                    spectral::Spectrum w = table->getSpectrum (10);
                    spectral::apply ((WarpMode) m, a, w);
                    std::array<float, spectral::kCycle + spectral::kGuard> out {};
                    spectral::synthesise (w, 200, out.data());
                    float pk = 0;
                    for (float v : out) { if (! (v == v)) allOk = false; pk = std::max (pk, std::abs (v)); }
                    if (pk > 20.0f) allOk = false;
                }
            check (allOk, "all 10 spectral warps finite and bounded at amounts 0, 0.3, 1");
        }
    }

    // 8. wave 2: spectral warps change the sound, stay finite on all three oscillators and under modulation
    {
        pm.loadInit();
        auto base = render (p, 48000.0, 256, 1.0, 0.8, { 48, 60 });
        const float baseRms = base.getRMSLevel (0, 4800, 24000);
        int different = 0;
        for (int m = (int) WarpMode::HarmStretch; m <= (int) WarpMode::SpecFold; ++m)
        {
            pm.loadInit();
            p.setParameterPlain (PID::oscAWarpMode, (float) m);
            p.setParameterPlain (PID::oscAWarpAmt, 0.7f);
            p.setParameterPlain (PID::oscAWarp2Mode, (float) m);
            p.setParameterPlain (PID::oscAWarp2Amt, 0.4f);
            p.getModMatrix().addRoute (ModSource::Lfo1, PID::oscAWarpAmt, 0.5f);
            p.getModMatrix().addRoute (ModSource::Wander, PID::oscAPos, 0.5f, true);
            auto out = render (p, 48000.0, 256, 1.0, 0.8, { 48, 60 });
            const bool fine = allFinite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.005f && out.getMagnitude (0, out.getNumSamples()) < 6.0f;
            check (fine, "spectral warp " + Choices::WarpModes[m] + " renders (peak " + juce::String (out.getMagnitude (0, out.getNumSamples()), 2) + ")");
            double diff = 0;
            for (int i = 4800; i < 24000; ++i) diff += std::abs (out.getSample (0, i) - base.getSample (0, i));
            if (diff / 19200.0 > 0.01 * baseRms) ++different;
        }
        check (different == 10, "all 10 spectral warps audibly change the sound (" + juce::String (different) + " of 10)");

        // block-size independence of the spectral path (rebuild cadence must not depend on host buffer size)
        pm.loadInit();
        p.setParameterPlain (PID::oscAWarpMode, (float) WarpMode::HarmShift);
        p.setParameterPlain (PID::oscAWarpAmt, 0.5f);
        auto o1 = render (p, 48000.0, 64, 0.5, 0.4, { 57 });
        auto o2 = render (p, 48000.0, 1024, 0.5, 0.4, { 57 });
        check (allFinite (o1) && allFinite (o2) && std::abs (o1.getRMSLevel (0, 4800, 14400) - o2.getRMSLevel (0, 4800, 14400)) < 0.05f * o1.getRMSLevel (0, 4800, 14400) + 1.0e-4f,
               "spectral warp level does not depend on the block size");

        // unison + 96 kHz + all three oscillators
        pm.loadInit();
        for (int o = 0; o < 3; ++o)
        {
            p.setParameterPlain (oscParam (o, PID::oscAOn), 1);
            p.setParameterPlain (oscParam (o, PID::oscAVoices), 7);
            p.setParameterPlain (oscParam (o, PID::oscAWarpMode), (float) (WarpMode::HarmStretch) + (float) o);
            p.setParameterPlain (oscParam (o, PID::oscAWarpAmt), 0.6f);
        }
        double cpu = 0.0;
        auto out = render (p, 96000.0, 333, 1.0, 0.8, { 36, 48, 60, 72, 84 }, &cpu);
        check (allFinite (out), "spectral warps finite with unison on 3 oscillators at 96 kHz (cpu " + juce::String (cpu, 1) + "%)");
    }

    // 9. wave 2: new mod sources and growl macros
    {
        for (int s = (int) ModSource::Random2; s < kNumModSources; ++s)
            check (modSourceName ((ModSource) s).isNotEmpty() && modSourceShortName ((ModSource) s) != "-",
                   "mod source " + juce::String (s) + " has a name (" + modSourceName ((ModSource) s) + ")");
        for (int s = (int) ModSource::Random2; s < kNumModSources; ++s)
        {
            pm.loadInit();
            p.getModMatrix().addRoute ((ModSource) s, PID::flt1Cutoff, 0.5f);
            p.setParameterPlain (PID::flt1On, 1);
            p.setParameterPlain (PID::flt1Cutoff, 2000.0f);
            auto out = render (p, 48000.0, 256, 1.0, 0.5, { 52 });
            check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.01f, "route from " + modSourceName ((ModSource) s) + " renders");
        }
        // Gate and Age behave: gate opens a filter only while held
        {
            pm.loadInit();
            p.setParameterPlain (PID::flt1On, 1);
            p.setParameterPlain (PID::flt1Type, (float) FilterType::LP24);
            p.setParameterPlain (PID::flt1Cutoff, 300.0f);
            p.setParameterPlain (PID::env1Release, 1.5f);
            p.getModMatrix().addRoute (ModSource::Gate, PID::flt1Cutoff, 0.6f);
            auto out = render (p, 48000.0, 256, 1.5, 0.5, { 72 });
            const float held = out.getRMSLevel (0, 12000, 9600), released = out.getRMSLevel (0, 36000, 9600);
            check (allFinite (out) && held > released * 1.5f, "Gate source opens the filter only while the key is held (" + juce::String (held, 3) + " vs " + juce::String (released, 3) + ")");
        }
        for (int st = 0; st < growl::numStyles(); ++st)
        {
            pm.loadInit();
            p.setParameterPlain (PID::oscAWarpMode, (float) growl::style (st).recommendedWarp);
            p.setParameterPlain (PID::flt1On, 1);
            p.setParameterPlain (PID::flt1Cutoff, 1500.0f);
            int routes = 0;
            growl::forEachRoute (st, 0, 0, [&] (PID d, float a) { p.getModMatrix().addRoute (ModSource::Macro1, d, a); ++routes; });
            check (routes >= 4, juce::String ("growl style ") + growl::style (st).name + " has " + juce::String (routes) + " routes");
            p.setParameterPlain (PID::macro1, 1.0f);
            auto out = render (p, 48000.0, 256, 1.0, 0.7, { 36, 43 });
            check (allFinite (out) && out.getMagnitude (0, out.getNumSamples()) > 0.01f && out.getMagnitude (0, out.getNumSamples()) < 8.0f,
                   juce::String ("growl style ") + growl::style (st).name + " at full macro renders");
        }
        check (getFactoryPresets().size() >= 119, "wave 2 growl presets present (" + juce::String ((int) getFactoryPresets().size()) + " presets)");
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILURE(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
