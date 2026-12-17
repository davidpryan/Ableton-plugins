#include "HelpText.h"

namespace tessera::ui::help
{

static juce::String oscHelp (int k)
{
    auto is = [k] (PID p) { return k == idx (p) - idx (PID::oscAOn); };
    if (is (PID::oscAOn))        return "Turns this oscillator on or off. Switched-off oscillators cost no CPU.";
    if (is (PID::oscAEngine))    return "Wavetable morphs through a stack of single cycles, Sample plays an audio file pitched across the keyboard, Granular scatters tiny grains of a sample.";
    if (is (PID::oscALevel))     return "Output level of this oscillator before the filters.";
    if (is (PID::oscAPan))       return "Stereo position of this oscillator.";
    if (is (PID::oscAOctave))    return "Transposes the oscillator in whole octaves.";
    if (is (PID::oscASemi))      return "Transposes the oscillator in semitones.";
    if (is (PID::oscAFine))      return "Fine tuning in cents (hundredths of a semitone).";
    if (is (PID::oscAPos))       return "Which frame of the wavetable is playing (or where in the sample). Modulate it for movement; you can also drag inside the display.";
    if (is (PID::oscAWarpMode))  return "First warp stage: bends or distorts the waveform for new harmonics. FM/AM/RM use another source as a modulator.";
    if (is (PID::oscAWarpAmt))   return "How strongly the first warp is applied.";
    if (is (PID::oscAWarpSrc))   return "The modulator used by the FM, AM and RM warp modes. Ignored by the other modes.";
    if (is (PID::oscAWarp2Mode)) return "Second warp stage, applied after the first for stacked waveshaping.";
    if (is (PID::oscAWarp2Amt))  return "How strongly the second warp is applied.";
    if (is (PID::oscAPhase))     return "Start phase of the waveform when a note begins.";
    if (is (PID::oscARandPhase)) return "How much the start phase is randomised on every note. 100% sounds livelier, 0% is punchy and repeatable.";
    if (is (PID::oscAVoices))    return "Number of unison voices stacked on top of each other (1-16) for a thicker sound.";
    if (is (PID::oscADetune))    return "How far the unison voices are spread in pitch.";
    if (is (PID::oscABlend))     return "Balance between the centre unison voice and the outer voices.";
    if (is (PID::oscAWidth))     return "Stereo spread of the unison voices.";
    if (is (PID::oscARoute))     return "Which filter this oscillator feeds: Filter 1, Filter 2, both, or straight to the output (Direct).";
    if (is (PID::oscAGrainSize)) return "Length of each grain in the Granular engine.";
    if (is (PID::oscAGrainDens)) return "How many grains are played per second in the Granular engine.";
    if (is (PID::oscAGrainSpray)) return "Random scatter of grain start positions, for smeared textures.";
    if (is (PID::oscAKeyTrack))  return "When on the oscillator follows the keyboard pitch. Off keeps a fixed pitch for drones and noise-like sounds.";
    return "Oscillator control.";
}

static juce::String filterHelp (int k)
{
    auto is = [k] (PID p) { return k == idx (p) - idx (PID::flt1On); };
    if (is (PID::flt1On))     return "Turns this filter on or off.";
    if (is (PID::flt1Type))   return "Filter shape: low-pass, high-pass, band-pass, notch, peak, ladder, diode, formant, comb, phaser and dirty variants.";
    if (is (PID::flt1Cutoff)) return "The frequency where the filter starts to act. Modulate it with an envelope or LFO for classic sweeps.";
    if (is (PID::flt1Res))    return "Emphasis around the cutoff. High values ring and sing.";
    if (is (PID::flt1Drive))  return "Pushes the signal into the filter for saturation and grit.";
    if (is (PID::flt1Var))    return "Type-dependent control: morphs between modes, selects the vowel, or sets comb or phaser character.";
    if (is (PID::flt1Key))    return "How much the cutoff follows the note you play. 100% keeps the brightness the same across the keyboard.";
    if (is (PID::flt1Mix))    return "Blend between the dry input and the filtered signal.";
    if (is (PID::flt1Pan))    return "Stereo position of the filter output.";
    if (is (PID::flt1Level))  return "Output level of this filter.";
    return "Filter control.";
}

static juce::String envHelp (int k)
{
    auto is = [k] (PID p) { return k == idx (p) - idx (PID::env1Attack); };
    if (is (PID::env1Attack))  return "Time to rise from silence to full level after a note starts.";
    if (is (PID::env1Hold))    return "How long the envelope stays at full level before decaying.";
    if (is (PID::env1Decay))   return "Time to fall from full level to the sustain level.";
    if (is (PID::env1Sustain)) return "Level held while the key stays down.";
    if (is (PID::env1Release)) return "Time to fade out after the key is released.";
    if (is (PID::env1ACurve))  return "Bends the attack segment: negative is slow-start, positive is fast-start.";
    if (is (PID::env1DCurve))  return "Bends the decay segment from linear to exponential.";
    if (is (PID::env1RCurve))  return "Bends the release segment from linear to exponential.";
    return "Envelope control.";
}

static juce::String lfoHelp (int k)
{
    auto is = [k] (PID p) { return k == idx (p) - idx (PID::lfo1Rate); };
    if (is (PID::lfo1Rate))   return "Speed of the LFO in Hertz (used when Tempo Sync is off).";
    if (is (PID::lfo1Sync))   return "Locks the LFO speed to the song tempo using note divisions.";
    if (is (PID::lfo1Div))    return "Tempo-synced length of one LFO cycle.";
    if (is (PID::lfo1Mode))   return "Retrigger restarts the shape on every note, Free runs continuously, Envelope plays the shape once like an envelope.";
    if (is (PID::lfo1Delay))  return "Waits this long after the note starts before the LFO begins.";
    if (is (PID::lfo1Rise))   return "Fades the LFO in over this time after the delay.";
    if (is (PID::lfo1Phase))  return "Start phase of the shape (or phase offset for free-running LFOs).";
    if (is (PID::lfo1Smooth)) return "Rounds off sharp corners of the shape.";
    return "LFO control.";
}

juce::String forParam (PID p)
{
    const int i = idx (p);
    if (i >= idx (PID::oscAOn) && i < idx (PID::oscAOn) + 3 * kOscStride) return oscHelp ((i - idx (PID::oscAOn)) % kOscStride);
    if (i >= idx (PID::flt1On) && i < idx (PID::flt1On) + 2 * kFilterStride) return filterHelp ((i - idx (PID::flt1On)) % kFilterStride);
    if (i >= idx (PID::env1Attack) && i < idx (PID::env1Attack) + 4 * kEnvStride) return envHelp ((i - idx (PID::env1Attack)) % kEnvStride);
    if (i >= idx (PID::lfo1Rate) && i < idx (PID::lfo1Rate) + 8 * kLfoStride) return lfoHelp ((i - idx (PID::lfo1Rate)) % kLfoStride);

    switch ((int) p)
    {
        case (int) PID::subOn:      return "Turns the sub oscillator on or off.";
        case (int) PID::subShape:   return "Waveform of the sub oscillator.";
        case (int) PID::subOctave:  return "Octave of the sub relative to the played note.";
        case (int) PID::subLevel:   return "Level of the sub oscillator.";
        case (int) PID::subPan:     return "Stereo position of the sub oscillator.";
        case (int) PID::subRoute:   return "Which filter the sub feeds. Direct skips the filters to keep the low end clean.";
        case (int) PID::noiseOn:    return "Turns the noise generator on or off.";
        case (int) PID::noiseType:  return "Character of the noise: white, pink, brown, blue, crackle, digital, vinyl or wind.";
        case (int) PID::noiseLevel: return "Level of the noise generator.";
        case (int) PID::noisePan:   return "Stereo position of the noise.";
        case (int) PID::noiseColor: return "Tilts or tunes the noise colour. Its effect depends on the noise type.";
        case (int) PID::noiseKey:   return "When on, the noise follows the keyboard pitch.";
        case (int) PID::noiseRoute: return "Which filter the noise feeds.";
        case (int) PID::filterRouting: return "Serial sends the sound through Filter 1 then Filter 2. Parallel runs both side by side and adds them.";
        case (int) PID::masterVolume:  return "Overall output level of the synth.";
        case (int) PID::masterTune:    return "Tunes the whole instrument in cents, e.g. to match a sample.";
        case (int) PID::polyphony:     return "Maximum number of notes that can sound at once.";
        case (int) PID::monoMode:      return "Plays one note at a time. A new note steals the old one.";
        case (int) PID::legato:        return "In mono mode, overlapping notes glide and do not retrigger the envelopes.";
        case (int) PID::portaTime:     return "Time it takes to slide from one note to the next.";
        case (int) PID::portaAlways:   return "When off, glide only happens between overlapping (legato) notes.";
        case (int) PID::portaCurve:    return "Shape of the glide: negative is fast-then-slow, positive is slow-then-fast.";
        case (int) PID::bendUp:        return "Pitch wheel range upward, in semitones.";
        case (int) PID::bendDown:      return "Pitch wheel range downward, in semitones.";
        case (int) PID::velToAmp:      return "How strongly note velocity changes the loudness.";
        case (int) PID::mpeEnabled:    return "Enables MPE: per-note pitch bend, slide (CC74) and pressure from MPE controllers.";
        case (int) PID::quality:       return "Eco saves CPU, High uses oversampling and better interpolation for the cleanest top end.";
        case (int) PID::voiceSpread:   return "Adds slow random pitch and tone drift per voice, like an analogue synth.";
        case (int) PID::arpOn:         return "Turns the arpeggiator on. Held notes are played one after another.";
        case (int) PID::arpMode:       return "Order in which held notes are played.";
        case (int) PID::arpDiv:        return "Speed of the arpeggiator in note divisions of the song tempo.";
        case (int) PID::arpOctaves:    return "How many octaves the pattern climbs.";
        case (int) PID::arpGate:       return "Length of each arp note relative to the step.";
        case (int) PID::arpSwing:      return "Delays every second step for a shuffled feel.";
        case (int) PID::arpLatch:      return "Keeps the arp playing after you release the keys.";
        case (int) PID::arpVelMode:    return "As Played keeps your velocities, Full is always maximum, Accent emphasises the first step of each cycle.";
        case (int) PID::arpSteps:      return "Length of the arp pattern in steps (1-16).";
        case (int) PID::fxDistMode:    return "Type of distortion curve: tube, soft or hard clip, diode, folders, rectify, downsample and bit crush.";
        case (int) PID::fxDistDrive:   return "Amount of gain pushed into the distortion.";
        case (int) PID::fxDistTone:    return "Dark to bright tone control after the distortion.";
        case (int) PID::fxDistBias:    return "Offsets the signal before clipping for even harmonics.";
        case (int) PID::fxDistOut:     return "Output level after the distortion.";
        case (int) PID::fxCompMode:    return "Single band or three-band multiband compression.";
        case (int) PID::fxCompThresh:  return "Level above which compression starts.";
        case (int) PID::fxCompRatio:   return "How much the level over the threshold is reduced.";
        case (int) PID::fxCompAttack:  return "How quickly the compressor reacts to loud signals.";
        case (int) PID::fxCompRelease: return "How quickly the compressor lets go afterwards.";
        case (int) PID::fxCompGain:    return "Makeup gain applied after compression.";
        case (int) PID::fxCompDepth:   return "Scales how much of the calculated reduction is applied.";
        case (int) PID::fxEqLowFreq:   return "Corner frequency of the low shelf.";
        case (int) PID::fxEqLowGain:   return "Boost or cut of the low shelf.";
        case (int) PID::fxEqMidFreq:   return "Centre frequency of the mid bell.";
        case (int) PID::fxEqMidGain:   return "Boost or cut of the mid bell.";
        case (int) PID::fxEqMidQ:      return "Width of the mid bell. Higher is narrower.";
        case (int) PID::fxEqHighFreq:  return "Corner frequency of the high shelf.";
        case (int) PID::fxEqHighGain:  return "Boost or cut of the high shelf.";
        case (int) PID::fxChorusRate:  return "Speed of the chorus modulation.";
        case (int) PID::fxChorusDepth: return "Amount of pitch modulation.";
        case (int) PID::fxChorusDelay: return "Base delay time of the chorus voices.";
        case (int) PID::fxChorusFb:    return "Feeds the output back for a more intense, resonant chorus.";
        case (int) PID::fxChorusVoices:return "Number of chorus voices.";
        case (int) PID::fxChorusLpf:   return "Low-pass tone filter inside the chorus.";
        case (int) PID::fxFlangerRate: return "Speed of the flanger sweep.";
        case (int) PID::fxFlangerDepth:return "Depth of the sweep.";
        case (int) PID::fxFlangerFb:   return "Feedback amount. Negative values give a hollow tone.";
        case (int) PID::fxFlangerSpread:return "Phase difference between left and right for stereo width.";
        case (int) PID::fxPhaserRate:  return "Speed of the phaser sweep.";
        case (int) PID::fxPhaserDepth: return "Depth of the sweep.";
        case (int) PID::fxPhaserFreq:  return "Centre frequency of the phaser sweep.";
        case (int) PID::fxPhaserFb:    return "Feedback amount for a more pronounced effect.";
        case (int) PID::fxPhaserStages:return "Number of all-pass stages. More stages mean more notches.";
        case (int) PID::fxPhaserSpread:return "Stereo offset between left and right sweeps.";
        case (int) PID::fxDelayMode:   return "Stereo, ping-pong between channels, or mono delay.";
        case (int) PID::fxDelaySync:   return "Use tempo-synced note divisions instead of milliseconds.";
        case (int) PID::fxDelayDivL:   return "Left delay time as a note division.";
        case (int) PID::fxDelayDivR:   return "Right delay time as a note division.";
        case (int) PID::fxDelayTimeL:  return "Left delay time in milliseconds.";
        case (int) PID::fxDelayTimeR:  return "Right delay time in milliseconds.";
        case (int) PID::fxDelayFb:     return "How many repeats you hear.";
        case (int) PID::fxDelayLow:    return "Removes low frequencies from the repeats.";
        case (int) PID::fxDelayHigh:   return "Darkens the repeats by removing highs.";
        case (int) PID::fxDelayMod:    return "Tape-like wobble of the delay time.";
        case (int) PID::fxReverbSize:  return "Size of the virtual room.";
        case (int) PID::fxReverbDecay: return "How long the reverb tail lasts.";
        case (int) PID::fxReverbPre:   return "Gap between the dry sound and the start of the reverb.";
        case (int) PID::fxReverbDamp:  return "Absorbs high frequencies in the tail for a warmer sound.";
        case (int) PID::fxReverbLow:   return "Removes low frequencies from the reverb to keep it clean.";
        case (int) PID::fxReverbWidth: return "Stereo width of the reverb.";
        case (int) PID::fxReverbMod:   return "Slow modulation that makes the tail shimmer.";
        case (int) PID::fxReverbFreeze:return "Holds the current reverb tail indefinitely.";
        case (int) PID::fxFilterType:  return "Filter shape of the effect filter.";
        case (int) PID::fxFilterCutoff:return "Cutoff frequency of the effect filter.";
        case (int) PID::fxFilterRes:   return "Resonance of the effect filter.";
        case (int) PID::fxFilterDrive: return "Saturation inside the effect filter.";
        case (int) PID::fxFilterVar:   return "Type-dependent morph control of the effect filter.";
        case (int) PID::fxHyperRate:   return "Speed of the detuned voices' movement.";
        case (int) PID::fxHyperDetune: return "Amount of detune between the hyper voices.";
        case (int) PID::fxHyperVoices: return "Number of stacked unison voices.";
        case (int) PID::fxHyperDim:    return "Stereo dimension of the hyper voices.";
        case (int) PID::fxLofiBits:    return "Bit depth for crunchy quantisation.";
        case (int) PID::fxLofiRate:    return "Sample rate reduction for aliasing and grit.";
        case (int) PID::fxLofiNoise:   return "Adds tape or vinyl style noise.";
        case (int) PID::fxLofiWow:     return "Slow pitch wobble like a worn tape.";
        default: break;
    }

    // generic: On / Mix
    const juce::String id (spec (p).id);
    if (id.endsWith ("_on")) return "Turns this effect on or off. Bypassed effects use no CPU.";
    if (id.endsWith ("_mix")) return "Balance between the dry signal and this effect.";
    if (id.startsWith ("macro")) return "A macro: one knob that can control many parameters through the mod matrix.";
    return forGroup (spec (p).group);
}

juce::String forGroup (const juce::String& g)
{
    if (g.startsWith ("Osc")) return "One of three oscillators. Each has its own wavetable, warp, unison and filter routing.";
    if (g == "Sub")        return "A simple, clean oscillator for adding weight below the main oscillators.";
    if (g == "Noise")      return "A noise source for air, grit, texture and percussive attacks.";
    if (g.startsWith ("Filter")) return "A multi-mode filter. Use the cutoff and resonance to shape the tone.";
    if (g.startsWith ("Env"))  return "An envelope shapes a value over the life of a note. Drag it onto a knob to modulate it.";
    if (g.startsWith ("LFO"))  return "A low-frequency oscillator draws a repeating shape. Drag it onto a knob to modulate it.";
    if (g == "Macros")     return "Eight performance knobs you can assign to anything.";
    if (g == "Master")     return "Global output and quality settings.";
    if (g == "Voicing")    return "How notes are allocated, glided and bent.";
    if (g == "Arp")        return "A tempo-synced arpeggiator that plays held notes in patterns.";
    if (g == "Distortion") return "Waveshaping distortion with ten different curves.";
    if (g == "Compressor") return "Evens out the dynamics of the output.";
    if (g == "EQ")         return "Three-band equaliser: low shelf, mid bell and high shelf.";
    if (g == "Chorus")     return "Thickens the sound with detuned, delayed copies.";
    if (g == "Flanger")    return "A short swept delay with feedback for jet-like sounds.";
    if (g == "Phaser")     return "Sweeping all-pass filters for swirling movement.";
    if (g == "Delay")      return "Echoes with stereo, ping-pong and tempo-sync options.";
    if (g == "Reverb")     return "Adds space, from small rooms to endless halls.";
    if (g == "FX Filter")  return "A global filter at the end of the effect chain.";
    if (g == "Hyper")      return "A detuned multi-voice unison effect for super-wide sounds.";
    if (g == "Lo-Fi")      return "Bit reduction, sample-rate reduction and tape wobble.";
    return "Tessera parameter.";
}

juce::String forChoice (PID p, int c)
{
    const int i = idx (p);
    const bool isWarp = (i >= idx (PID::oscAOn) && i < idx (PID::oscAOn) + 3 * kOscStride)
                        && ((i - idx (PID::oscAOn)) % kOscStride == idx (PID::oscAWarpMode) - idx (PID::oscAOn)
                            || (i - idx (PID::oscAOn)) % kOscStride == idx (PID::oscAWarp2Mode) - idx (PID::oscAOn));
    if (isWarp)
    {
        static const char* t[] = {
            "No warping.", "Hard sync: the wave restarts at a faster rate for a classic sync sweep.",
            "Windowed sync: sync with a smooth window to avoid harshness.", "Bends the wave to the right.",
            "Bends the wave to the left.", "Bends the wave both ways.", "Pulse width style squeeze of the cycle.",
            "Asymmetric bend of the two halves.", "Flips the waveform upside down past the amount.",
            "Mirrors the waveform around its centre.", "Squeezes the cycle into the start of the period.",
            "Quantises the phase into steps.", "Frequency modulation by the warp source.",
            "Amplitude modulation by the warp source.", "Ring modulation by the warp source.",
            "Phase distortion: bends the phase for a synth-like timbre." };
        if (c >= 0 && c < 16) return t[c];
    }
    if (p == PID::flt1Type || p == PID::flt2Type || p == PID::fxFilterType)
    {
        static const char* t[] = { "12 dB low-pass: gentle roll-off of highs.", "24 dB low-pass: steep roll-off, the classic synth filter.",
            "12 dB high-pass.", "24 dB high-pass.", "12 dB band-pass.", "24 dB band-pass.", "Notch: cuts a narrow band.",
            "Peak: boosts a narrow band.", "Ladder low-pass with warm, creamy resonance.", "Ladder high-pass.",
            "Diode low-pass: squelchy and slightly unstable.", "Morph: sweeps from low-pass through band-pass to high-pass with the Morph knob.",
            "Formant: vowel-like resonances, Morph picks the vowel.", "Comb+: adds a delayed copy for metallic, resonant tones.",
            "Comb-: subtracts a delayed copy for hollow tones.", "Phaser: a chain of all-pass filters.",
            "Dirty low-pass: gritty and self-limiting.", "Dirty high-pass: gritty and self-limiting." };
        if (c >= 0 && c < 18) return t[c];
    }
    if (p == PID::lfo1Mode || (i >= idx (PID::lfo1Mode) && (i - idx (PID::lfo1Rate)) % kLfoStride == idx (PID::lfo1Mode) - idx (PID::lfo1Rate)))
    {
        static const char* t[] = { "Restarts the shape with every new note.", "Runs freely, shared by all voices.", "Plays the shape once, like an envelope." };
        if (c >= 0 && c < 3) return t[c];
    }
    return {};
}

juce::String forModSource (ModSource s)
{
    if (s >= ModSource::Env1 && s <= ModSource::Env4) return "An envelope. Drag onto a knob to make it follow the note's life.";
    if (s >= ModSource::Lfo1 && s <= ModSource::Lfo8) return "A drawable LFO. Drag onto a knob to make it move rhythmically.";
    if (s >= ModSource::Macro1 && s <= ModSource::Macro8) return "A macro knob. Drag onto a parameter, then turn the macro to move everything at once.";
    switch ((int) s)
    {
        case (int) ModSource::Velocity:   return "How hard the key was played.";
        case (int) ModSource::Note:       return "The key that was played: low notes 0, high notes 1.";
        case (int) ModSource::ModWheel:   return "The mod wheel (MIDI CC1).";
        case (int) ModSource::PitchBend:  return "The pitch wheel position.";
        case (int) ModSource::Aftertouch: return "Key or channel pressure.";
        case (int) ModSource::Slide:      return "MPE slide (CC74).";
        case (int) ModSource::Random:     return "A new random value for every note.";
        case (int) ModSource::Alternate:  return "Flips between -1 and +1 on every note.";
        case (int) ModSource::Expression: return "Expression pedal (MIDI CC11).";
        case (int) ModSource::Sustain:    return "Sustain pedal state.";
        case (int) ModSource::Random2:    return "A second random value per note, independent of Random.";
        case (int) ModSource::Random3:    return "A third random value per note, independent of the other two.";
        case (int) ModSource::Lift:       return "How fast the key was released (release velocity). Controllers that do not send it give a steady half.";
        case (int) ModSource::Gate:       return "1 while the key is held, 0 once it is released. Handy for switching things on only during the note.";
        case (int) ModSource::VoiceAge:   return "Rises from 0 to 1 over four seconds after the note starts, then stays at 1. A free slow envelope.";
        case (int) ModSource::Wander:     return "A smooth random drift shared by all voices, always moving. Good for slow, unpredictable movement.";
        default: return {};
    }
}

juce::String forFx (FxType t)
{
    switch ((int) t)
    {
        case (int) FxType::Hyper:       return "Hyper: detuned unison voices for instant width.";
        case (int) FxType::Distortion:  return "Distortion: ten waveshaping curves from warm tube to wild folding.";
        case (int) FxType::Flanger:     return "Flanger: a swept short delay with feedback.";
        case (int) FxType::Phaser:      return "Phaser: swept all-pass notches.";
        case (int) FxType::Chorus:      return "Chorus: thickens with modulated delays.";
        case (int) FxType::Delay:       return "Delay: stereo, ping-pong or mono echoes, free or synced.";
        case (int) FxType::Compressor:  return "Compressor: single band or multiband dynamics control.";
        case (int) FxType::Reverb:      return "Reverb: rooms, halls and infinite freeze.";
        case (int) FxType::EQ:          return "EQ: low shelf, mid bell and high shelf.";
        case (int) FxType::Filter:      return "Filter: a global filter at this point in the chain.";
        case (int) FxType::LoFi:        return "Lo-Fi: bit crush, sample-rate reduction, noise and wobble.";
        default: return {};
    }
}

juce::String forTopic (const juce::String& t)
{
    if (t == "modmatrix")  return "The mod matrix lists every modulation route. Pick a source, a destination and an amount. Aux multiplies the source by another source, Bipolar maps 0..1 to -1..1, Curve bends the response.";
    if (t == "presets")    return "Click to browse presets. Use the arrows for the previous or next preset, and Save to store your own.";
    if (t == "ab")         return "A/B compares two versions of your patch: press to swap between them, tweak freely, and swap back.";
    if (t == "scope")      return "A live oscilloscope of the synth output.";
    if (t == "meter")      return "Peak output level, left and right.";
    if (t == "voices")     return "Number of voices currently sounding.";
    if (t == "keyboard")   return "Click the keys to play. The wheels on the left send pitch bend and mod wheel.";
    if (t == "lfoeditor")  return "Double-click to add a point, drag points to move them, drag a line up or down to bend it, right-click a point to delete it.";
    if (t == "enveditor")  return "Drag the dots to set attack, hold, decay, sustain and release. Drag the small diamonds up or down to bend each curve.";
    if (t == "macros")     return "Eight macro knobs. Drag the colored handle above a macro onto any knob to assign it, and double-click a name to rename it.";
    if (t == "routing")    return "Serial: Filter 1 feeds Filter 2. Parallel: both filters process the oscillators side by side.";
    if (t == "wavetable")  return "The wavetable as a stack of frames. The bright line is the current position. Drag inside to scrub through the table.";
    if (t == "sources")    return "Drag any source tab onto a knob with a ring to modulate it. Valid targets light up while you drag.";
    if (t == "fxlist")     return "Effects run from top to bottom. Drag the handle to change the order, click a name to edit it, and use the power button to bypass.";
    if (t == "undo")       return "Undo or redo the last parameter change.";
    return {};
}

juce::String tooltipFor (PID p)
{
    return juce::String (spec (p).name) + ": " + forParam (p);
}

} // namespace tessera::ui::help
