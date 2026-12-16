#include "PluginProcessor.h"

namespace gv
{
juce::String GhostVoiceProcessor::getHelpText (const juce::String& id)
{
    struct Entry { const char* id; const char* text; };
    static const Entry table[] = {
        { pid::pitch,      "Shifts the voice up or down by up to two octaves. Use small moves for subtle doubling, big moves for chipmunk or monster voices." },
        { pid::formant,    "Moves the vocal character up or down without changing the note. Positive values sound smaller and younger, negative values bigger and darker." },
        { pid::mix,        "Blends the original voice with the processed voice. Leave it at 100% for full effect, or pull it back to keep some natural voice." },
        { pid::mode,       "Transpose shifts by the Pitch knob. Quantize snaps the sung note to the Key and Scale. Robot sings a single fixed note. MIDI makes the voice follow the notes you play. Harmonizer snaps the lead to the Key and Scale and stacks chord harmonies on top." },
        { pid::drive,      "Adds warm saturation to the processed voice. A little adds presence, a lot adds grit and distortion." },
        { pid::octDown,    "Adds a copy of the voice one octave lower. Turn it up for weight and a bigger, darker sound." },
        { pid::octUp,      "Adds a copy of the voice one octave higher. Turn it up for shimmer and a choir-like top." },
        { pid::freeze,     "Captures the last slice of your voice and loops it. Short lengths stutter and chop, long lengths sustain like a pad. Click again to release." },
        { pid::pitchSnap,  "When on, the Pitch knob moves in whole semitone steps so you always land on a musical interval. Turn it off for fine detuning." },
        { pid::link,       "When on, Formant follows Pitch like a tape-speed change, so higher notes get smaller and lower notes get bigger. Turn it off to move pitch and character separately." },
        { pid::key,        "The root note of your song. Quantize mode and the harmony voices stay inside this key." },
        { pid::scale,      "The set of notes the voice is allowed to land on. Pick Chromatic for no restriction, or a scale that matches your song." },
        { pid::retune,     "How fast the voice is pulled to the target note. Fast settings sound robotic and hard-tuned, slow settings keep natural slides. Used in Quantize and MIDI modes." },
        { pid::glide,      "Time taken to slide between notes, like portamento. Longer times give smooth swoops. Used in Robot and MIDI modes." },
        { pid::robotNote,  "The single note the voice is locked to in Robot mode. Set it to the root of your track for a classic monotone vocoder-style voice." },
        { pid::range,      "Tells the pitch detector what kind of voice to expect. Low suits deep voices, High suits high voices, Wide covers everything but is a little slower." },
        { pid::sensitivity,"How readily a sound counts as a pitched voice. Raise it if notes are missed, lower it if breath and noise get shifted. Breathy or whispered parts pass through unshifted." },
        { pid::midiLatch,  "In MIDI mode, keeps the last note playing after you release the key. Handy when you cannot hold a key down." },
        { pid::harm1,      "Pitch of the first harmony voice, counted in scale steps (semitones when Scale is Chromatic). For example +2 is a third above in a major scale." },
        { pid::harm1Level, "Volume of harmony voice 1. Bring it up slowly to thicken the lead with a second singer." },
        { pid::harm2,      "Pitch of the second harmony voice, counted in scale steps (semitones when Scale is Chromatic). Try +4 for a fifth on top of a +2 third." },
        { pid::harm2Level, "Volume of harmony voice 2. Combine with harmony 1 for instant three-part chords." },
        { pid::humanize,   "Adds natural drift in pitch and timbre to the extra voices so doubles sound like different singers instead of copies." },
        { pid::width,      "Spreads the extra voices (octaves and harmonies) across the stereo field. Zero keeps them in the centre." },
        { pid::alpha,      "Warps the shape of the vocal tract in a non-linear way. Negative values sound hollow and boxy, positive values sound bright and alien." },
        { pid::bend,       "Adds inharmonic, metallic dispersion to the sound, from a gentle shimmer to bell-like and robotic textures." },
        { pid::harmonics,  "Balances the harmonic content. Negative values emphasise odd harmonics for a hollow, clarinet-like tone, positive values emphasise even harmonics for an octave-bright tone." },
        { pid::freezeLen,  "Length of the captured loop, synced to the host tempo from 1/32 note up to one bar. Short values give stutters, long values give sustained pads." },
        { pid::lowCut,     "Removes low frequencies from the processed voice. Raise it to clean up rumble and boomy low voices." },
        { pid::highCut,    "Removes high frequencies from the processed voice. Lower it to soften harsh or hissy results." },
        { pid::reverb,     "Amount of reverb applied to the processed voice. A touch makes it sit in a space, a lot makes ghostly tails." },
        { pid::reverbSize, "Size of the reverb room. Small is tight and intimate, large is long and cavernous." },
        { pid::harmChord,  "Sets both harmony voices at once from your Key and Scale: triads up or down, open voicings, fifths, sixths or octaves. Custom uses the intervals on the Layers tab. Used in Harmonizer mode." },
        { pid::harmLeadSnap, "In Harmonizer mode, snaps the lead voice to your Key and Scale (using Retune speed) so the harmonies stack on clean notes. Turn it off to keep the natural lead and just transpose it." },
        { pid::harmFormant, "Moves the formants of the harmony voices only, from deeper, more masculine singers to lighter, more feminine ones. Great for making a choir out of one voice." },
        { pid::hyper,      "Master amount of the hyperpop chain. At 0 the chain is completely off. Raise it to bring in the crush, shine and smash together." },
        { pid::hyperCrush, "Lo-fi crunch: lowers the sample rate and bit depth of the voice. Scaled by Hyper." },
        { pid::hyperShine, "Adds a bright, saturated sheen on top of the voice, the glossy hyperpop top end. Scaled by Hyper." },
        { pid::hyperSmash, "Pushes the voice hard into a clipper for that loud, flattened, in-your-face sound. Scaled by Hyper." },
        { pid::hyperSnap,  "Hard tune: forces the retune time to zero in Quantize, MIDI and Harmonizer modes for the stepped, robotic autotune sound." },
        { pid::riser,      "Switch on to start a pitch riser: the voice sweeps by the Depth amount over the ramp length, swelling reverb, drive, hyper and harmonies. Switch off to drop back. Automate or map it to a pad." },
        { pid::riserLen,   "How long the riser takes to reach the top, synced to host tempo, from one beat to eight bars." },
        { pid::riserDepth, "How far the pitch travels at the top of the riser. Positive sweeps up, negative sweeps down." },
        { pid::riserCurve, "Shape of the riser. Negative values move fast at first and settle, positive values stay low and then jump at the end." },
        { pid::riserSwell, "How much the reverb, drive, hyper chain and harmony voices open up as the riser climbs. Zero is a pure pitch sweep." },
        { pid::output,     "Final output level in decibels. Use it to match the loudness of the processed voice to the dry signal." },
        { pid::morph,      "Blends the sound from snapshot A (0%) to snapshot B (100%). Store both sounds with the A and B buttons, then move this or automate it." },
        { pid::morphOn,    "Turns A/B morphing on. When on, the Morph control decides how much of sound B is blended in." },
        { "pitchDisplay",  "Left shows the note you are singing and how many cents sharp or flat. Right shows the note the voice is moved to." },
    };
    for (auto& e : table)
        if (id == e.id)
            return e.text;
    return {};
}
} // namespace gv
