// Offline test harness for Tessera: renders notes through the full processor without a host.
#include "PluginProcessor.h"
#include "dsp/DspUtil.h"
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

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILURE(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
