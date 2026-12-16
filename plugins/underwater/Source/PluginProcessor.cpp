#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout UnderwaterProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto hz = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    l.add (std::make_unique<APF> (id ("depth"), "Depth", NR (0.f, 1.f), 0.6f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("current"), "Current", NR (0.02f, 6.f, 0.001f, 0.4f), 0.3f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (id ("turbulence"), "Turbulence", NR (0.f, 1.f), 0.4f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("wobble"), "Wobble", NR (0.f, 1.f), 0.4f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("resonance"), "Resonance", NR (0.f, 1.f), 0.25f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("tone"), "Tone", NR (100.f, 18000.f, 1.f, 0.35f), 3500.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (hz)));
    l.add (std::make_unique<APF> (id ("width"), "Width", NR (0.f, 1.f), 0.8f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("mix"), "Mix", NR (0.f, 1.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("smear"), "Smear", NR (0.f, 1.f), 0.3f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Mode", juce::StringArray { "Classic", "Slowed + Reverb", "Witch-House Fog" }, 0));
    l.add (std::make_unique<APF> (id ("speed"), "Speed", NR (0.5f, 1.f, 0.001f), 0.85f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (v, 2) + "x (" + juce::String (12.f * std::log2 (v), 1) + " st)"; })));
    l.add (std::make_unique<APF> (id ("space"), "Space", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("decay"), "Decay", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (
        [] (float v, int) { return juce::String (1.f * std::pow (20.f, v), 1) + " s"; })));
    l.add (std::make_unique<APF> (id ("grit"), "Grit", NR (0.f, 1.f), 0.3f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    return l;
}

UnderwaterProcessor::UnderwaterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pDepth = apvts.getRawParameterValue ("depth"); pCurrent = apvts.getRawParameterValue ("current");
    pTurb = apvts.getRawParameterValue ("turbulence"); pWobble = apvts.getRawParameterValue ("wobble");
    pRes = apvts.getRawParameterValue ("resonance"); pTone = apvts.getRawParameterValue ("tone");
    pWidth = apvts.getRawParameterValue ("width"); pMix = apvts.getRawParameterValue ("mix");
    pSmear = apvts.getRawParameterValue ("smear"); pOut = apvts.getRawParameterValue ("output");
    pMode = apvts.getRawParameterValue ("mode"); pSpeed = apvts.getRawParameterValue ("speed");
    pSpace = apvts.getRawParameterValue ("space"); pDecay = apvts.getRawParameterValue ("decay"); pGrit = apvts.getRawParameterValue ("grit");
}

bool UnderwaterProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void UnderwaterProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    bufSize = (int) std::ceil (0.05 * rate) + 8;
    for (int c = 0; c < 2; ++c)
    {
        line[c].prepare (bufSize); line2[c].prepare (bufSize); filt[c].reset();
        vari[c].prepare (rate); vari[c].reset(); speedDrift[c].seed (0x51ed27u + (uint32_t) c * 6007u);
        fogLp[c] = dcX[c] = dcY[c] = 0.f;
        cutDrift[c].seed (0x1234567u + (uint32_t) c * 7919u); pitchDrift[c].seed (0x9abcdefu + (uint32_t) c * 104729u);
    }
    reverb.prepare (rate);
    lfoPhase = 0.f;
    latency = (int) std::round (kCentreMs * 0.001 * rate);
    setLatencySamples (latency);
    auto init = [rate] (juce::SmoothedValue<float>& s, float v, double t) { s.reset (rate, t); s.setCurrentAndTargetValue (v); };
    init (sDepth, *pDepth, 0.05); init (sMix, *pMix, 0.05); init (sOut, juce::Decibels::decibelsToGain ((float) *pOut), 0.03);
    init (sWidth, *pWidth, 0.05); init (sTone, *pTone, 0.05); init (sRes, *pRes, 0.05);
    init (sWobble, *pWobble, 0.05); init (sTurb, *pTurb, 0.05); init (sSmear, *pSmear, 0.05);
    init (sSpeed, *pSpeed, 0.15); init (sSpace, *pSpace, 0.05); init (sGrit, *pGrit, 0.05);
}

void UnderwaterProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);

    sDepth.setTargetValue (*pDepth); sMix.setTargetValue (*pMix); sWidth.setTargetValue (*pWidth);
    sOut.setTargetValue (juce::Decibels::decibelsToGain ((float) *pOut));
    sTone.setTargetValue (*pTone); sRes.setTargetValue (*pRes); sWobble.setTargetValue (*pWobble);
    sTurb.setTargetValue (*pTurb); sSmear.setTargetValue (*pSmear);
    sSpeed.setTargetValue (*pSpeed); sSpace.setTargetValue (*pSpace); sGrit.setTargetValue (*pGrit);
    const int mode = juce::jlimit (0, 2, (int) std::lround (*pMode));
    const bool fog = mode == 2;
    if (mode != 0)
    {
        // Fog: longer, darker tail. Reverb damping follows Tone.
        const float rt = std::pow (20.f, *pDecay) * (fog ? 1.5f : 1.f);
        const float dampHz = juce::jlimit (900.f, 14000.f, *pTone * (fog ? 0.9f : 1.6f));
        reverb.setParams (fog ? 0.85f : 0.6f, rt, dampHz, fog ? 0.035f : 0.02f);
    }
    const float rate = *pCurrent;
    // Integer centre delay == reported latency, so the dry path is an exact delay (Mix 0 nulls).
    const float centre = (float) latency;
    const float maxD = (float) (bufSize - 4);
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float fmax = juce::jmin (18000.f, (float) sr * 0.45f);

    auto* d0 = buf.getWritePointer (0);
    auto* d1 = ch > 1 ? buf.getWritePointer (1) : d0;
    float peak = 0.f, chk = 0.f, lastFc = *pTone, lastWob = 0.f;

    for (int i = 0; i < n; ++i)
    {
        const float depth = sDepth.getNextValue(), mix = sMix.getNextValue(), width = sWidth.getNextValue(), og = sOut.getNextValue();
        const float tone = sTone.getNextValue(), res = sRes.getNextValue(), wob = sWobble.getNextValue();
        const float turb = sTurb.getNextValue(), smear = sSmear.getNextValue();
        const float speedP = sSpeed.getNextValue(), space = sSpace.getNextValue(), grit = sGrit.getNextValue();

        lfoPhase += rate / (float) sr; if (lfoPhase >= 1.f) lfoPhase -= 1.f;
        const float q = 0.6f + res * res * 9.f;                         // 0.6 .. 9.6
        const float resComp = 1.f / (1.f + 0.35f * (q - 0.6f));         // keep level sane when resonant
        // depth macro: lowers the cutoff and deepens modulation
        const float baseFc = tone * std::exp2 (-2.5f * depth);
        const float modOct = 0.4f + 2.6f * depth;                       // octaves of cutoff motion at turb=1

        float in[2] = { d0[i], ch > 1 ? d1[i] : d0[i] }, wet[2], dry[2], raw[2] = { in[0], in[1] };
        if (mode != 0)
            for (int c = 0; c < ch; ++c)
            {
                // varispeed pitch drop, with a little speed drift ("wobble") like a slowing platter
                const float sp = juce::jmin (1.f, speedP * (1.f + 0.02f * wob * speedDrift[c].tick (0.35f, sr)));
                in[c] = vari[c].process (raw[c], sp);
            }
        for (int c = 0; c < ch; ++c)
        {
            const float ph = lfoPhase + (c == 0 ? 0.f : 0.18f * width);
            const float sine = std::sin (twoPi * ph);
            const float rw = cutDrift[c].tick (rate * 1.3f, sr);
            const float pw = pitchDrift[c].tick (rate * 1.7f, sr);

            // pitch wobble: modulated delay, depth capped so detune stays musical (<= ~35 cents).
            // Cap at 10 ms: the second tap swings 1.3x, which must stay inside the 14 ms centre
            // (a 12 ms cap let it read "negative" delay = wrapped, 50 ms-old audio = glitches).
            const float f = juce::jmax (rate, 0.05f);
            const float amp = juce::jmin (0.010f, wob * (0.4f + 0.6f * depth) * 0.02f / (twoPi * f)) * (float) sr;
            const float m1 = 0.55f * sine + 0.45f * pw * (0.4f + 0.6f * turb);
            const float m2 = 0.55f * std::sin (twoPi * (ph + 0.33f)) - 0.45f * pw * (0.4f + 0.6f * turb);
            line[c].push (in[c]);
            const float t1 = line[c].read (juce::jlimit (2.f, maxD, centre + amp * m1));
            const float t2 = line[c].read (juce::jlimit (2.f, maxD, centre + amp * m2 * 1.3f));
            if (mode == 0) dry[c] = line[c].read (centre);
            else { line2[c].push (raw[c]); dry[c] = line2[c].read (centre); }
            const float sm = (1.f - 0.5f * smear) * t1 + 0.5f * smear * t2;

            // slow random-walk low-pass
            const float mod = (0.5f * sine * 0.5f + rw * turb * 1.0f + 0.35f * sine * (1.f - turb)) * modOct;
            const float fc = juce::jlimit (60.f, fmax, baseFc * std::exp2 (mod));
            float y; filt[c].process (sm, fc, q, sr, y);
            wet[c] = y * resComp * (1.f + 0.25f * depth);
            if (c == 0) { lastFc = fc; lastWob = m1; }
        }
        if (ch < 2) { wet[1] = wet[0]; dry[1] = dry[0]; }

        if (mode != 0)
        {
            // Grit: soft saturation into the reverb send (heavier and darker in Fog), DC-blocked.
            float send[2];
            for (int c = 0; c < 2; ++c)
            {
                float x = wet[c];
                if (fog) { fogLp[c] += 0.18f * (x - fogLp[c]); x = fogLp[c] * 1.4f; }
                const float drive = 1.f + grit * (fog ? 5.f : 3.f);
                const float s = std::tanh (x * drive) / std::sqrt (drive);
                dcY[c] = s - dcX[c] + 0.995f * dcY[c]; dcX[c] = s;
                send[c] = dcY[c];
            }
            float rl, rr; reverb.process (send[0], send[1], rl, rr);
            const float dryWet = 1.f - 0.45f * space;
            const float rvGain = fog ? 1.6f : 1.3f;
            wet[0] = wet[0] * dryWet + rl * space * rvGain;
            wet[1] = wet[1] * dryWet + rr * space * rvGain;
        }

        // stereo: depth narrows the field
        const float effW = width * (1.f - 0.65f * depth);
        const float mid = 0.5f * (wet[0] + wet[1]), side = 0.5f * (wet[0] - wet[1]) * effW * 2.f;
        const float wl = mid + side, wr = mid - side;
        const float oL = (dry[0] * (1.f - mix) + wl * mix) * og, oR = (dry[1] * (1.f - mix) + wr * mix) * og;
        d0[i] = oL; if (ch > 1) d1[i] = oR;
        peak = juce::jmax (peak, std::abs (oL), std::abs (oR)); chk += oL + oR;
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        for (int c = 0; c < 2; ++c) { line[c].reset(); line2[c].reset(); filt[c].reset(); vari[c].reset(); fogLp[c] = dcX[c] = dcY[c] = 0.f; }
        reverb.reset();
        peak = 0.f;
    }
    outLevel.store (peak); cutoffHz.store (lastFc); wobbleNow.store (lastWob); resNow.store (*pRes);
}

// ---- presets & state ----
int UnderwaterProcessor::getNumPrograms() { return (int) uwp::getFactoryPresets().size(); }
const juce::String UnderwaterProcessor::getProgramName (int i) { return uwp::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void UnderwaterProcessor::setCurrentProgram (int i) { applyFactory (i); }

void UnderwaterProcessor::applyFactory (int i)
{
    auto& all = uwp::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("depth", p.depth); set ("current", p.current); set ("turbulence", p.turbulence); set ("wobble", p.wobble);
    set ("resonance", p.resonance); set ("tone", p.tone); set ("width", p.width); set ("mix", p.mix);
    set ("smear", p.smear); set ("output", p.output);
    set ("mode", (float) p.mode); set ("speed", p.speed); set ("space", p.space); set ("decay", p.decay); set ("grit", p.grit);
    currentPreset = i; currentPresetName = p.name;
}

juce::File UnderwaterProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Underwater").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray UnderwaterProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.uwpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool UnderwaterProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".uwpreset")); }
    return false;
}
bool UnderwaterProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".uwpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void UnderwaterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("presetIndex", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void UnderwaterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("presetIndex", 0));
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* UnderwaterProcessor::createEditor() { return new UnderwaterEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnderwaterProcessor(); }
