#include "ParamLayout.h"

namespace cmp
{
juce::String formatValue (int i, float v)
{
    const auto& d = kParamDefs[i];
    if (d.kind == K_CHOICE)
    {
        const auto c = splitChoices (d.choices);
        return juce::String (c[(size_t) juce::jlimit (0, (int) c.size() - 1, (int) (v + 0.5f))]);
    }
    if (d.kind == K_BOOL) return v > 0.5f ? "On" : "Off";
    if (d.kind == K_INT) return juce::String ((int) (v + 0.5f));
    if (i == cpRatio) return v >= 99.5f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x9e:1")) : juce::String (v, v < 10.f ? 2 : 1) + ":1";
    if (i == fetAttack || i == fetRelease) return juce::String (v, 1);
    if (i >= mb1Ratio && i <= mb8Sc && (i - mb1Ratio) % kBandStride == 0) return juce::String (v, v < 10.f ? 2 : 1) + ":1";
    if (i == opPeak) return juce::String (v, 0);
    if (i == cpLookahead && v < 0.05f) return "Off";
    const juce::String unit (d.unit);
    if (unit == " Hz") return v >= 1000.f ? juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : juce::String (v, v < 100.f ? 1 : 0) + " Hz";
    if (unit == " ms") return v < 1.f ? juce::String (v, 2) + " ms" : (v < 100.f ? juce::String (v, 1) + " ms" : (v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (v, 0) + " ms"));
    if (unit == " dB") return juce::String (v, 1) + " dB";
    if (unit == " %")  return juce::String (v, 0) + " %";
    return juce::String (v, 1);
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& d = kParamDefs[i];
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case K_FLOAT:
            {
                juce::NormalisableRange<float> r (d.mn, d.mx);
                if (d.centre > 0.f) r.setSkewForCentre (d.centre);
                auto attr = juce::AudioParameterFloatAttributes()
                    .withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })
                    .withValueFromStringFunction ([i] (const juce::String& t)
                    {
                        auto s = t.trim(); float mult = 1.f;
                        if (s.endsWithIgnoreCase ("khz") || (s.endsWithIgnoreCase ("k") && ! s.endsWithIgnoreCase ("ms"))) mult = 1000.f;
                        if (s.endsWithIgnoreCase ("s") && ! s.endsWithIgnoreCase ("ms") && ! s.endsWithIgnoreCase ("hz") && juce::String (kParamDefs[i].unit) == " ms") mult = 1000.f;
                        if (s.contains (juce::CharPointer_UTF8 ("\xe2\x88\x9e"))) return kParamDefs[i].mx;
                        return juce::jlimit (kParamDefs[i].mn, kParamDefs[i].mx, (float) s.getFloatValue() * mult);
                    });
                params.push_back (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, attr));
                break;
            }
            case K_BOOL:   params.push_back (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f)); break;
            case K_INT:    params.push_back (std::make_unique<juce::AudioParameterInt> (pid, d.name, (int) d.mn, (int) d.mx, (int) d.def)); break;
            default:
            {
                juce::StringArray names;
                for (auto& s : splitChoices (d.choices)) names.add (s);
                params.push_back (std::make_unique<juce::AudioParameterChoice> (pid, d.name, names, (int) d.def));
            }
        }
    }
    return { params.begin(), params.end() };
}

juce::String getParamHelp (int i)
{
    switch (i)
    {
        case cpThresh:   return "Level above which compression starts.";
        case cpRatio:    return "How hard signals above the threshold are squashed. The far right is limiting.";
        case cpAttack:   return "How fast the compressor clamps down on a loud signal.";
        case cpRelease:  return "How fast gain recovers after the signal drops.";
        case cpMakeup:   return "Output gain after compression.";
        case cpKnee:     return "Width of the transition around the threshold. 0 is a hard knee.";
        case cpStyle:    return "Compressor character. Opto and Bus replace the controls with a leveling and a bus-glue layout.";
        case cpEnable:   return "Turn the compressor section on or off.";
        case cpAutoRel:  return "Program-dependent release: fast on peaks, slow on sustained material.";
        case cpAutoGain: return "Automatically compensates for the gain lost to compression.";
        case cpMix:      return "Parallel compression: blend between dry and compressed signal.";
        case cpRange:    return "Limits the maximum gain reduction.";
        case cpLookahead:return "Looks ahead so the compressor reacts before a transient arrives. Adds latency.";
        case cpLink:     return "How much the two channels share gain reduction. 100% keeps the stereo image fixed.";
        case cpChar:     return "Amount of the style's built-in saturation.";
        case cpDetect:   return "Level detection: style default, peak or RMS.";
        case cpScExt:    return "Use the plug-in's sidechain input as the detector.";
        case cpScHp:     return "High-pass filter on the detector so bass does not pump the mix.";
        case cpScLp:     return "Low-pass filter on the detector.";
        case cpScListen: return "Listen to the filtered detector signal.";
        case opPeak:     return "How much of the signal drives the compressor. Turn up for more gain reduction.";
        case opLimit:    return "Compress (gentle, about 3:1) or Limit (hard, about 12:1).";
        case opNoise:    return "Adds the subtle hiss of vintage tube electronics.";
        case busRatio:   return "Bus compressor ratio steps.";
        case busAttack:  return "Bus compressor attack steps.";
        case busRelease: return "Bus compressor release steps. Auto is program-dependent.";
        case trEnable:   return "Turn the transient shaper on or off.";
        case trAttack:   return "Boost or cut the attack of every hit.";
        case trSustain:  return "Boost or cut the body and tail after the attack.";
        case trSpeed:    return "How quickly the shaper tracks the signal. Faster suits drums, slower suits sustained sounds.";
        case trScExt:    return "Detect transients on the sidechain input instead.";
        case trOut:      return "Transient shaper output gain.";
        case ckEnable:   return "Turn the clipper on or off.";
        case ckDrive:    return "Push the signal into the clipper.";
        case ckCeiling:  return "Maximum output level of the clipper.";
        case ckShape:    return "Clipping curve: Hard, Soft, Cubic, Tube and Diode (asymmetric), or Fold.";
        case ckKnee:     return "Blend between a hard clip and the chosen curve.";
        case ckOS:       return "Oversampling reduces aliasing from clipping. Higher settings add latency.";
        case ckMix:      return "Parallel clipping: blend between dry and clipped signal.";
        case mbEnable:   return "Turn the multiband compressor on or off.";
        case mbBands:    return "Number of bands (2 to 8).";
        case mbKnee:     return "Knee width for all bands.";
        case mix:        return "Master dry/wet mix for the whole chain.";
        case inGain:     return "Input gain before any processing.";
        case outGain:    return "Output gain after all processing.";
        case msMode:     return "Process Mid and Side instead of Left and Right.";
        case bypass:     return "Bypass the whole plug-in (latency stays compensated).";
        case cpModel:    return "Compressor model. Style uses the classic styles; FET, Vari-Mu, OTT and Drum Punch are separate engines.";
        case fetInput:   return "FET: drives the signal into the fixed threshold. More input means more compression. Level is compensated.";
        case fetOutput:  return "FET: output (make-up) gain.";
        case fetAttack:  return "FET attack, 1 (slowest, 800 us) to 7 (fastest, 20 us), like the original's reversed knob.";
        case fetRelease: return "FET release, 1 (slowest, 1.1 s) to 7 (fastest, 50 ms).";
        case fetRatio:   return "FET ratio buttons. All is the all-buttons-in mode: over-compression, a spiky attack and extra grit.";
        case vmThresh:   return "Vari-Mu threshold. The ratio rises the harder you push past it.";
        case vmTime:     return "Vari-Mu time constant. 1 to 4 get slower; 5 and 6 are program-dependent.";
        case vmDrive:    return "Vari-Mu tube colour. It grows with gain reduction.";
        case vmOutput:   return "Vari-Mu output (make-up) gain.";
        case ottDepth:   return "OTT: blend between unprocessed (0%) and fully compressed (100%).";
        case ottTime:    return "OTT: scales attack and release. Lower is faster and more aggressive.";
        case ottUp:      return "OTT: amount of upward compression (lifts quiet detail).";
        case ottDown:    return "OTT: amount of downward compression (pushes loud parts down).";
        case ottIn:      return "OTT: input gain into the three bands.";
        case ottOut:     return "OTT: output gain.";
        case ottLow:     return "OTT: low band output gain.";
        case ottMid:     return "OTT: mid band output gain.";
        case ottHigh:    return "OTT: high band output gain.";
        case ottX1:      return "OTT: low/mid crossover.";
        case ottX2:      return "OTT: mid/high crossover.";
        case dpPunch:    return "Drum Punch: lifts the attack of every hit through the compressor.";
        case dpBody:     return "Drum Punch: lifts (or cuts) the ring and body after each hit.";
        case dpCrush:    return "Drum Punch: blends in a heavily squashed parallel copy (New York compression)."; 
        default: break;
    }
    if (i >= mbX1 && i <= mbX7) return "Crossover frequency between bands. Drag the lines in the display.";
    if (i >= mb1Thr && i <= mb8Sc)
    {
        switch ((i - mb1Thr) % kBandStride)
        {
            case BF_Thr:   return "Band threshold.";
            case BF_Ratio: return "Band ratio. In Expand mode it sets how fast quiet signals fall away.";
            case BF_Mode:  return "Compress turns loud signals down, Expand turns quiet ones down, Upward lifts quiet ones.";
            case BF_Att:   return "Band attack time.";
            case BF_Rel:   return "Band release time.";
            case BF_Gain:  return "Band output gain.";
            case BF_Range: return "Maximum gain change this band may apply.";
            case BF_Solo:  return "Listen to this band only.";
            case BF_Byp:   return "Bypass this band's dynamics and gain.";
            case BF_Sc:    return "Drive this band from the sidechain input.";
            default: break;
        }
    }
    return {};
}
}
