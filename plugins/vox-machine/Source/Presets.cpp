#include "Presets.h"

namespace vm
{
namespace
{
using Ov = std::vector<std::pair<int, float>>;

FactoryPreset make (const char* bank, const char* name, const Ov& ov)
{
    FactoryPreset p { name, bank, defaultParamValues() };
    for (const auto& [idx, v] : ov) p.values[(size_t) idx] = v;
    return p;
}

std::vector<FactoryPreset> build()
{
    std::vector<FactoryPreset> v;
    // ---------------------------------------------------------------- Vocoder
    v.push_back (make ("Vocoder", "Classic Robot", { { P_Mode, ModeVocoder }, { P_Wave, 0 }, { P_Voices, 2 }, { P_Detune, 8 }, { P_Bands, 20 },
                                                     { P_Sibilance, 0.4f }, { P_Ensemble, 0.15f } }));
    v.push_back (make ("Vocoder", "Disco Strings Vox", { { P_Mode, ModeVocoder }, { P_Wave, 0 }, { P_Voices, 6 }, { P_Detune, 18 }, { P_Bands, 16 },
                                                         { P_Attack, 60 }, { P_Release, 600 }, { P_Ensemble, 0.7f }, { P_Width, 0.85f }, { P_EnvRelease, 70 } }));
    v.push_back (make ("Vocoder", "Crisp 40 Band", { { P_Mode, ModeVocoder }, { P_Wave, 3 }, { P_Voices, 2 }, { P_Detune, 6 }, { P_Bands, 40 },
                                                     { P_BandWidth, 0.35f }, { P_Emphasis, 0.75f }, { P_Sibilance, 0.55f }, { P_EnvAttack, 2 }, { P_EnvRelease, 25 } }));
    v.push_back (make ("Vocoder", "Lo-Fi 8 Band", { { P_Mode, ModeVocoder }, { P_Wave, 1 }, { P_Voices, 1 }, { P_Bands, 8 }, { P_BandWidth, 0.8f },
                                                    { P_Emphasis, 0.2f }, { P_Sibilance, 0.15f }, { P_Width, 0.3f } }));
    v.push_back (make ("Vocoder", "Space Pad Vocoder", { { P_Mode, ModeVocoder }, { P_Wave, 0 }, { P_Voices, 8 }, { P_Detune, 25 }, { P_Bands, 24 },
                                                         { P_Attack, 300 }, { P_Release, 2500 }, { P_EnvRelease, 220 }, { P_Ensemble, 0.6f }, { P_Width, 1.0f },
                                                         { P_Stack, 2 }, { P_StackLevel, 0.5f } }));
    v.push_back (make ("Vocoder", "Deep Formant Down", { { P_Mode, ModeVocoder }, { P_Wave, 0 }, { P_Voices, 3 }, { P_Bands, 28 }, { P_Formant, -5 },
                                                         { P_Octave, -1 }, { P_Sibilance, 0.3f } }));
    v.push_back (make ("Vocoder", "Chipmunk Formant", { { P_Mode, ModeVocoder }, { P_Wave, 1 }, { P_Voices, 2 }, { P_Bands, 24 }, { P_Formant, 6 },
                                                        { P_Octave, 1 }, { P_Sibilance, 0.45f } }));
    v.push_back (make ("Vocoder", "Long Vowel Pad", { { P_Mode, ModeVocoder }, { P_Wave, 0 }, { P_Voices, 4 }, { P_Bands, 32 }, { P_EnvRelease, 400 },
                                                    { P_Attack, 120 }, { P_Release, 1200 }, { P_Ensemble, 0.4f } }));
    v.push_back (make ("Vocoder", "Whisper Noise", { { P_Mode, ModeVocoder }, { P_Wave, 2 }, { P_Voices, 1 }, { P_Noise, 0.9f }, { P_Bands, 32 },
                                                     { P_Sibilance, 0.6f }, { P_Emphasis, 0.8f } }));
    // ---------------------------------------------------------------- Talkbox
    v.push_back (make ("Talkbox", "Funk Talkbox", { { P_Mode, ModeTalkbox }, { P_Wave, 2 }, { P_Voices, 1 }, { P_Glide, 40 }, { P_Attack, 4 },
                                                    { P_Release, 90 }, { P_Sibilance, 0.25f }, { P_Ensemble, 0.0f }, { P_Width, 0.2f } }));
    v.push_back (make ("Talkbox", "West Coast Box", { { P_Mode, ModeTalkbox }, { P_Wave, 3 }, { P_Voices, 2 }, { P_Detune, 7 }, { P_Glide, 90 },
                                                      { P_Release, 140 }, { P_Ensemble, 0.15f }, { P_Vibrato, 0.1f } }));
    v.push_back (make ("Talkbox", "Square Talker", { { P_Mode, ModeTalkbox }, { P_Wave, 1 }, { P_Voices, 1 }, { P_Glide, 25 }, { P_Sibilance, 0.3f },
                                                     { P_Width, 0.3f } }));
    v.push_back (make ("Talkbox", "Talk Bass", { { P_Mode, ModeTalkbox }, { P_Wave, 0 }, { P_Voices, 2 }, { P_Detune, 5 }, { P_Octave, -1 },
                                                 { P_Stack, 2 }, { P_StackLevel, 0.7f }, { P_Width, 0.1f }, { P_Sibilance, 0.15f } }));
    v.push_back (make ("Talkbox", "Talk Chords", { { P_Mode, ModeTalkbox }, { P_Wave, 0 }, { P_Voices, 3 }, { P_Detune, 12 }, { P_Attack, 15 },
                                                   { P_Release, 300 }, { P_Ensemble, 0.35f }, { P_Width, 0.8f } }));
    v.push_back (make ("Talkbox", "Hyper Talk Lead", { { P_Mode, ModeTalkbox }, { P_Wave, 0 }, { P_Voices, 5 }, { P_Detune, 22 }, { P_Octave, 1 },
                                                       { P_Formant, 3 }, { P_Stack, 1 }, { P_StackLevel, 0.45f }, { P_Ensemble, 0.3f }, { P_Width, 0.9f } }));
    v.push_back (make ("Talkbox", "Mouth Harp", { { P_Mode, ModeTalkbox }, { P_Wave, 2 }, { P_Voices, 1 }, { P_Octave, 0 }, { P_Formant, -2 },
                                                  { P_Sibilance, 0.1f }, { P_Vibrato, 0.0f }, { P_Width, 0.0f } }));
    // ---------------------------------------------------------------- Choir
    v.push_back (make ("Choir", "Cathedral Choir", { { P_Mode, ModeChoir }, { P_Wave, 0 }, { P_Voices, 6 }, { P_Detune, 16 }, { P_Attack, 250 },
                                                     { P_Release, 1800 }, { P_Vowel, 0 }, { P_VowelMix, 0.35f }, { P_Vibrato, 0.35f }, { P_Ensemble, 0.6f },
                                                     { P_Width, 0.9f }, { P_Stack, 2 }, { P_StackLevel, 0.4f } }));
    v.push_back (make ("Choir", "Ooh Section", { { P_Mode, ModeChoir }, { P_Wave, 3 }, { P_Voices, 6 }, { P_Detune, 12 }, { P_Attack, 180 },
                                                 { P_Release, 1200 }, { P_Vowel, 4 }, { P_VowelMix, 0.6f }, { P_Vibrato, 0.3f }, { P_Ensemble, 0.5f } }));
    v.push_back (make ("Choir", "Synth Choir Lead", { { P_Mode, ModeChoir }, { P_Wave, 0 }, { P_Voices, 4 }, { P_Detune, 14 }, { P_Attack, 20 },
                                                      { P_Release, 400 }, { P_VowelMix, 0.15f }, { P_Stack, 1 }, { P_StackLevel, 0.5f }, { P_Ensemble, 0.35f } }));
    v.push_back (make ("Choir", "Angel Octaves", { { P_Mode, ModeChoir }, { P_Wave, 0 }, { P_Voices, 8 }, { P_Detune, 20 }, { P_Attack, 400 },
                                                   { P_Release, 2500 }, { P_Vowel, 1.5f }, { P_VowelMix, 0.4f }, { P_Stack, 3 }, { P_StackLevel, 0.6f },
                                                   { P_Ensemble, 0.7f }, { P_Width, 1.0f }, { P_Formant, 2 } }));
    v.push_back (make ("Choir", "Dark Monks", { { P_Mode, ModeChoir }, { P_Wave, 3 }, { P_Voices, 5 }, { P_Detune, 10 }, { P_Octave, -1 },
                                                { P_Formant, -4 }, { P_Vowel, 3 }, { P_VowelMix, 0.5f }, { P_Attack, 300 }, { P_Release, 2000 },
                                                { P_Stack, 4 }, { P_StackLevel, 0.45f }, { P_Ensemble, 0.45f } }));
    v.push_back (make ("Choir", "Aah Pad (no mic)", { { P_Mode, ModeChoir }, { P_Wave, 0 }, { P_Voices, 6 }, { P_Detune, 15 }, { P_Attack, 350 },
                                                      { P_Release, 2000 }, { P_Vowel, 0 }, { P_VowelMix, 1.0f }, { P_Hold, 1 }, { P_Ensemble, 0.65f },
                                                      { P_Width, 0.9f }, { P_Sibilance, 0 } }));
    v.push_back (make ("Choir", "Vowel Morph Pad", { { P_Mode, ModeChoir }, { P_Wave, 3 }, { P_Voices, 6 }, { P_Detune, 18 }, { P_Attack, 500 },
                                                     { P_Release, 2500 }, { P_Vowel, 2.5f }, { P_VowelMix, 0.8f }, { P_Ensemble, 0.55f }, { P_Width, 1.0f } }));
    // ---------------------------------------------------------------- Follow voice (no MIDI needed)
    v.push_back (make ("Follow", "Auto Robot", { { P_Mode, ModeVocoder }, { P_Carrier, CarrierFollow }, { P_Chord, 0 }, { P_Scale, 0 },
                                                 { P_Voices, 2 }, { P_Bands, 24 }, { P_Sibilance, 0.45f } }));
    v.push_back (make ("Follow", "Auto Choir Minor", { { P_Mode, ModeChoir }, { P_Carrier, CarrierFollow }, { P_Key, 9 }, { P_Scale, 2 },
                                                       { P_Chord, 3 }, { P_Voices, 4 }, { P_Detune, 14 }, { P_Attack, 60 }, { P_Release, 500 },
                                                       { P_VowelMix, 0.2f }, { P_Ensemble, 0.5f }, { P_Width, 0.9f }, { P_Hold, 0 } }));
    v.push_back (make ("Follow", "Auto Choir Major", { { P_Mode, ModeChoir }, { P_Carrier, CarrierFollow }, { P_Key, 0 }, { P_Scale, 1 },
                                                       { P_Chord, 3 }, { P_Voices, 4 }, { P_Detune, 14 }, { P_Attack, 60 }, { P_Release, 500 },
                                                       { P_VowelMix, 0.2f }, { P_Ensemble, 0.5f }, { P_Width, 0.9f }, { P_Hold, 0 } }));
    v.push_back (make ("Follow", "Talkbox Autotalk", { { P_Mode, ModeTalkbox }, { P_Carrier, CarrierFollow }, { P_Key, 0 }, { P_Scale, 1 },
                                                       { P_Chord, 0 }, { P_Wave, 2 }, { P_Voices, 1 }, { P_Glide, 30 }, { P_Width, 0.2f } }));
    v.push_back (make ("Follow", "Seventh Heaven", { { P_Mode, ModeVocoder }, { P_Carrier, CarrierFollow }, { P_Key, 2 }, { P_Scale, 4 },
                                                     { P_Chord, 4 }, { P_Voices, 3 }, { P_Detune, 12 }, { P_Bands, 28 }, { P_Ensemble, 0.4f } }));
    v.push_back (make ("Follow", "Power Fifths", { { P_Mode, ModeTalkbox }, { P_Carrier, CarrierFollow }, { P_Scale, 9 }, { P_Key, 4 },
                                                   { P_Chord, 2 }, { P_Wave, 0 }, { P_Voices, 3 }, { P_Octave, -1 }, { P_Ensemble, 0.2f } }));
    // ---------------------------------------------------------------- Sidechain carrier
    v.push_back (make ("Sidechain", "Sidechain Vocoder", { { P_Mode, ModeVocoder }, { P_Carrier, CarrierSidechain }, { P_Bands, 24 },
                                                           { P_Sibilance, 0.4f }, { P_Ensemble, 0.0f }, { P_Width, 0.5f } }));
    v.push_back (make ("Sidechain", "Sidechain Talkbox", { { P_Mode, ModeTalkbox }, { P_Carrier, CarrierSidechain }, { P_Sibilance, 0.3f },
                                                           { P_Ensemble, 0.0f }, { P_Width, 0.5f } }));
    v.push_back (make ("Sidechain", "Drum Talker", { { P_Mode, ModeVocoder }, { P_Carrier, CarrierSidechain }, { P_Bands, 32 },
                                                     { P_EnvAttack, 1 }, { P_EnvRelease, 15 }, { P_Sibilance, 0.0f }, { P_Emphasis, 0.7f } }));
    return v;
}
} // namespace

const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = build();
    return presets;
}
} // namespace vm
