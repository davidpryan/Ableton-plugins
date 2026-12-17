#include "PresetManager.h"

namespace mist
{
const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = []
    {
        std::vector<FactoryPreset> p;
        auto add = [&p] (const char* n, const char* c, ValueList v)
        {
            p.push_back ({ n, c, std::move (v), {} });
        };
        // Morph preset: morphOn = 1 and four corner override lists (A top-left, B top-right, C bottom-left, D bottom-right).
        auto addM = [&p] (const char* n, const char* c, ValueList v, ValueList A, ValueList B, ValueList C, ValueList D)
        {
            v.push_back ({ "morphOn", 1.0f });
            p.push_back ({ n, c, std::move (v), { std::move (A), std::move (B), std::move (C), std::move (D) } });
        };

        // The first entry is always the Init preset (every parameter at its default).
        add ("Init", "Init", {});

        // ------------------------------------------------------------------ Clouds (mode 0)
        const char* CL = "Clouds";
        add ("Night Bus Haze", CL, { {"mode",0}, {"mix",.5f}, {"grainSize",180}, {"density",30}, {"spray",.4f}, {"position",.25f}, {"reverb",.5f}, {"reverbDecay",4}, {"spread",.7f}, {"highCut",9000} });
        add ("Warm Static", CL, { {"mode",0}, {"mix",.45f}, {"grainSize",60}, {"density",90}, {"spray",.25f}, {"position",.1f}, {"jitter",.7f}, {"grainFilter",1}, {"grainCutoff",2500}, {"reverb",.2f} });
        add ("Paper Lanterns", CL, { {"mode",0}, {"mix",.5f}, {"grainSize",220}, {"density",14}, {"spray",.5f}, {"pitch",12}, {"pitchScatter",5}, {"pitchQuant",6}, {"spread",.9f}, {"reverb",.45f}, {"reverbDecay",6} });
        add ("Slow Rain On Glass", CL, { {"mode",0}, {"mix",.55f}, {"grainSize",25}, {"density",45}, {"spray",.6f}, {"position",.5f}, {"pitch",7}, {"pitchScatter",3}, {"grainFilter",3}, {"grainCutoff",3500}, {"window",4}, {"reverb",.4f} });
        add ("Tidal Pull", CL, { {"mode",0}, {"mix",.55f}, {"grainSize",350}, {"density",8}, {"spray",.3f}, {"position",.7f}, {"pitch",-12}, {"feedback",.35f}, {"reverb",.4f}, {"lowCut",60} });
        add ("Choir In The Wires", CL, { {"mode",0}, {"mix",.5f}, {"grainSize",260}, {"density",22}, {"pitch",0}, {"pitchScatter",7}, {"pitchQuant",5}, {"grainDetune",25}, {"spread",1}, {"reverb",.4f}, {"reverbDecay",5} });
        add ("Fog Machine", CL, { {"mode",0}, {"mix",.6f}, {"grainSize",400}, {"density",40}, {"spray",.8f}, {"feedback",.5f}, {"window",1}, {"highCut",6000}, {"reverb",.55f}, {"reverbDecay",8}, {"width",1.5f} });
        addM ("Weather Front", CL, { {"mode",0}, {"mix",.55f}, {"grainSize",150}, {"density",30}, {"spray",.3f}, {"reverb",.4f}, {"spread",.8f} },
              { {"grainSize",40}, {"density",120}, {"spray",.1f}, {"pitch",0}, {"grainCutoff",6000} },
              { {"grainSize",400}, {"density",8}, {"spray",.7f}, {"pitch",-12}, {"feedback",.4f} },
              { {"grainSize",120}, {"density",60}, {"spray",.9f}, {"pitch",12}, {"pitchScatter",8}, {"reverseProb",.5f} },
              { {"grainSize",250}, {"density",18}, {"spray",.2f}, {"pitch",7}, {"grainDetune",40}, {"reverb",.7f} });

        // ------------------------------------------------------------------ Textures
        const char* TX = "Textures";
        add ("Tape Dust", TX, { {"mode",0}, {"mix",.4f}, {"grainSize",12}, {"density",160}, {"spray",.15f}, {"jitter",1}, {"grainDrive",.5f}, {"grainFilter",2}, {"grainCutoff",4000}, {"grainRes",.5f} });
        add ("Shattered Vocal Bed", TX, { {"mode",0}, {"mix",.55f}, {"grainSize",90}, {"density",35}, {"spray",.55f}, {"reverseProb",.35f}, {"pitchScatter",12}, {"pitchQuant",4}, {"spread",1}, {"reverb",.35f} });
        add ("Moth Wings", TX, { {"mode",0}, {"mix",.5f}, {"grainSize",30}, {"density",70}, {"spray",.4f}, {"pitch",19}, {"pitchScatter",4}, {"window",4}, {"grainFilter",3}, {"grainCutoff",5000}, {"reverb",.3f} });
        add ("Basement Hum", TX, { {"mode",0}, {"mix",.5f}, {"grainSize",300}, {"density",20}, {"spray",.2f}, {"pitch",-24}, {"feedback",.4f}, {"grainFilter",1}, {"grainCutoff",500}, {"grainDrive",.3f}, {"lowCut",30} });
        add ("Spectral Moss", TX, { {"mode",2}, {"mix",.6f}, {"blur",.8f}, {"drift",.5f}, {"resonance",.35f}, {"resRoot",45}, {"resChord",4}, {"resSharpness",.6f}, {"tilt",-.3f}, {"reverb",.3f} });
        addM ("Texture Atlas", TX, { {"mode",0}, {"mix",.5f}, {"grainSize",100}, {"density",50}, {"spray",.4f}, {"spread",.8f}, {"reverb",.3f}, {"grainFilter",2} },
              { {"grainCutoff",300}, {"grainFilterRand",.2f}, {"grainRes",.7f}, {"grainSize",300}, {"density",12} },
              { {"grainCutoff",9000}, {"grainFilterRand",.8f}, {"grainRes",.2f}, {"grainSize",20}, {"density",150}, {"grainDrive",.6f} },
              { {"grainCutoff",1200}, {"grainFilterRand",.4f}, {"pitch",-7}, {"pitchScatter",5}, {"reverseProb",.6f} },
              { {"grainCutoff",3000}, {"grainFilterRand",1}, {"grainDetune",60}, {"pitch",12}, {"spray",.9f} });
        addM ("Glass Tide Pools", TX, { {"mode",0}, {"mix",.5f}, {"grainSize",80}, {"density",40}, {"pitchQuant",6}, {"spread",.9f}, {"reverb",.4f}, {"window",1} },
              { {"pitch",12}, {"pitchScatter",12}, {"position",.1f}, {"spray",.2f} },
              { {"pitch",24}, {"pitchScatter",5}, {"position",.3f}, {"spray",.6f}, {"grainSize",30} },
              { {"pitch",-12}, {"pitchScatter",7}, {"position",.6f}, {"spray",.4f}, {"grainSize",200} },
              { {"pitch",0}, {"pitchScatter",24}, {"position",.9f}, {"spray",.9f}, {"reverseProb",.5f} });
        add ("Static Garden", TX, { {"mode",0}, {"mix",.45f}, {"grainSize",45}, {"density",110}, {"spray",.7f}, {"jitter",.9f}, {"grainDetune",50}, {"spread",1}, {"highCut",12000} });

        // ------------------------------------------------------------------ Echo / Crystal (mode 1)
        const char* EC = "Echo/Crystal";
        add ("Crystal Stairs", EC, { {"mode",1}, {"mix",.5f}, {"echoTime",420}, {"splice",150}, {"echoPitch",12}, {"echoReverse",1}, {"recycle",.6f}, {"echoTone",.65f}, {"echoSpread",.6f}, {"reverb",.3f} });
        add ("Backwards Lullaby", EC, { {"mode",1}, {"mix",.45f}, {"echoTime",650}, {"splice",260}, {"echoPitch",0}, {"echoReverse",1}, {"recycle",.5f}, {"echoTone",.4f}, {"echoSpread",.8f}, {"reverb",.35f} });
        add ("Falling Octaves", EC, { {"mode",1}, {"mix",.5f}, {"echoTime",480}, {"splice",180}, {"echoPitch",-12}, {"echoReverse",0}, {"recycle",.55f}, {"echoTone",.35f}, {"echoDrift",.2f} });
        add ("Fifth Of Ice", EC, { {"mode",1}, {"mix",.45f}, {"echoTime",375}, {"splice",120}, {"echoPitch",7}, {"echoPitch2",12}, {"echoPitch2Mix",.5f}, {"echoReverse",1}, {"recycle",.5f}, {"echoSpread",.7f} });
        add ("Tape Ghosts", EC, { {"mode",1}, {"mix",.4f}, {"echoTime",520}, {"splice",90}, {"echoPitch",0}, {"echoReverse",0}, {"recycle",.65f}, {"echoTone",.3f}, {"echoJitter",.4f}, {"echoDrift",.5f} });
        addM ("Prism Delay", EC, { {"mode",1}, {"mix",.5f}, {"echoTime",400}, {"splice",150}, {"echoReverse",1}, {"echoSpread",.6f}, {"reverb",.3f} },
              { {"echoPitch",12}, {"recycle",.6f}, {"echoTone",.8f}, {"echoPitch2",19}, {"echoPitch2Mix",.4f} },
              { {"echoPitch",-12}, {"recycle",.5f}, {"echoTone",.3f}, {"echoPitch2",-5}, {"echoPitch2Mix",.3f} },
              { {"echoPitch",7}, {"recycle",.75f}, {"echoTone",.5f}, {"echoJitter",.5f}, {"echoDrift",.5f} },
              { {"echoPitch",0}, {"recycle",.3f}, {"echoTone",.6f}, {"splice",40}, {"echoPitch2",12}, {"echoPitch2Mix",.7f} });
        addM ("Time Folds", EC, { {"mode",1}, {"mix",.5f}, {"echoPitch",5}, {"echoReverse",1}, {"recycle",.55f}, {"echoSpread",.7f}, {"reverb",.25f} },
              { {"echoTime",150}, {"splice",40}, {"echoTone",.7f} },
              { {"echoTime",900}, {"splice",300}, {"echoTone",.4f} },
              { {"echoTime",1600}, {"splice",450}, {"echoTone",.25f}, {"echoDrift",.4f} },
              { {"echoTime",60}, {"splice",15}, {"echoTone",.9f}, {"echoJitter",.7f} });

        // ------------------------------------------------------------------ Freeze / Pads (mode 2)
        const char* FP = "Freeze/Pads";
        add ("Frozen Choir", FP, { {"mode",2}, {"mix",.6f}, {"blur",.6f}, {"resonance",.55f}, {"resRoot",48}, {"resChord",4}, {"resSharpness",.55f}, {"freezeFade",900}, {"drift",.4f}, {"reverb",.4f}, {"reverbDecay",6} });
        add ("Held Breath", FP, { {"mode",2}, {"mix",.55f}, {"blur",.45f}, {"freezeFade",1500}, {"drift",.3f}, {"tilt",-.2f}, {"specGate",.2f}, {"reverb",.3f} });
        add ("Glass Cathedral", FP, { {"mode",2}, {"mix",.55f}, {"blur",.7f}, {"specShift",12}, {"resonance",.4f}, {"resRoot",60}, {"resChord",6}, {"tilt",.3f}, {"reverb",.5f}, {"reverbDecay",10}, {"reverbSize",.9f} });
        add ("Sunken Organ", FP, { {"mode",2}, {"mix",.6f}, {"blur",.5f}, {"specShift",-12}, {"resonance",.6f}, {"resRoot",36}, {"resChord",2}, {"resSharpness",.7f}, {"tilt",-.4f}, {"drift",.5f} });
        add ("Aurora Pad", FP, { {"mode",2}, {"mix",.65f}, {"blur",.85f}, {"resonance",.45f}, {"resRoot",57}, {"resChord",7}, {"resSharpness",.45f}, {"drift",.7f}, {"tilt",.15f}, {"reverb",.45f}, {"width",1.6f} });
        addM ("Ghost Chord Choir", FP, { {"mode",2}, {"mix",.6f}, {"blur",.55f}, {"resonance",.65f}, {"resRoot",48}, {"resSharpness",.6f}, {"freezeFade",800}, {"drift",.4f}, {"reverb",.4f} },
              { {"resChord",3}, {"specShift",0}, {"tilt",.2f} },
              { {"resChord",4}, {"specShift",0}, {"tilt",-.1f}, {"resRoot",51} },
              { {"resChord",6}, {"specShift",7}, {"tilt",.4f}, {"blur",.8f} },
              { {"resChord",7}, {"specShift",-12}, {"tilt",-.5f}, {"blur",.9f}, {"resonance",.85f} });
        addM ("Slow Dissolve", FP, { {"mode",2}, {"mix",.6f}, {"freezeFade",1200}, {"drift",.4f}, {"reverb",.4f} },
              { {"blur",.1f}, {"specGate",0}, {"tilt",0}, {"resonance",0} },
              { {"blur",.5f}, {"specGate",.3f}, {"tilt",.3f}, {"resonance",.3f}, {"resRoot",55} },
              { {"blur",.8f}, {"specGate",.1f}, {"tilt",-.3f}, {"resonance",.5f}, {"resRoot",43}, {"resChord",4} },
              { {"blur",1}, {"specGate",.6f}, {"tilt",.1f}, {"specShift",12}, {"resonance",.7f} });
        add ("Thaw", FP, { {"mode",2}, {"mix",.5f}, {"freeze",1}, {"blur",.35f}, {"freezeFade",2500}, {"drift",.25f}, {"specGate",.15f}, {"reverb",.35f} });

        // ------------------------------------------------------------------ Rhythmic
        const char* RH = "Rhythmic";
        add ("Sixteenth Sparks", RH, { {"mode",0}, {"mix",.5f}, {"grainSize",35}, {"densitySync",1}, {"densityDiv",4}, {"jitter",0}, {"spray",.1f}, {"pitch",12}, {"window",4}, {"reverb",.2f} });
        add ("Triplet Shuffle", RH, { {"mode",0}, {"mix",.5f}, {"grainSize",70}, {"densitySync",1}, {"densityDiv",5}, {"jitter",.05f}, {"spray",.2f}, {"reverseProb",.3f}, {"spread",.8f}, {"window",4} });
        add ("Stutter Gate", RH, { {"mode",0}, {"mix",.6f}, {"grainSize",120}, {"densitySync",1}, {"densityDiv",6}, {"jitter",0}, {"spray",0}, {"position",.05f}, {"window",3}, {"reverb",.15f} });
        add ("Bouncing Light", RH, { {"mode",1}, {"mix",.45f}, {"echoSync",1}, {"echoDiv",7}, {"splice",90}, {"echoPitch",12}, {"echoReverse",0}, {"recycle",.55f}, {"echoSpread",1}, {"echoTone",.7f} });
        add ("Dotted Reversal", RH, { {"mode",1}, {"mix",.5f}, {"echoSync",1}, {"echoDiv",7}, {"splice",200}, {"echoPitch",0}, {"echoReverse",1}, {"recycle",.5f}, {"echoSpread",.7f} });
        addM ("Pulse Engine", RH, { {"mode",0}, {"mix",.55f}, {"densitySync",1}, {"densityDiv",4}, {"jitter",0}, {"window",4}, {"spread",.7f}, {"reverb",.2f} },
              { {"grainSize",30}, {"spray",0}, {"pitch",0}, {"reverseProb",0} },
              { {"grainSize",60}, {"spray",.2f}, {"pitch",12}, {"reverseProb",.2f}, {"jitter",.2f} },
              { {"grainSize",150}, {"spray",.1f}, {"pitch",-12}, {"reverseProb",.5f}, {"density",8} },
              { {"grainSize",20}, {"spray",.6f}, {"pitch",7}, {"reverseProb",1}, {"jitter",.6f}, {"grainFilter",3}, {"grainCutoff",4000} });

        // ------------------------------------------------------------------ Sample (load a file to hear these)
        const char* SM = "Sample";
        add ("Slow Scan", SM, { {"mode",0}, {"source",1}, {"mix",.8f}, {"grainSize",200}, {"density",25}, {"position",0}, {"scan",.05f}, {"spray",.1f}, {"spread",.8f}, {"reverb",.3f} });
        add ("Frozen Frame", SM, { {"mode",0}, {"source",1}, {"mix",.85f}, {"grainSize",160}, {"density",35}, {"position",.4f}, {"scan",0}, {"spray",.05f}, {"jitter",.5f}, {"reverb",.35f} });
        add ("Reverse Scan", SM, { {"mode",0}, {"source",1}, {"mix",.85f}, {"grainSize",100}, {"density",40}, {"position",1}, {"scan",-.5f}, {"spray",.1f}, {"reverseProb",.3f} });
        add ("Sample Shimmer", SM, { {"mode",0}, {"source",1}, {"mix",.8f}, {"grainSize",120}, {"density",30}, {"scan",.1f}, {"pitch",12}, {"pitchScatter",7}, {"pitchQuant",6}, {"spread",1}, {"reverb",.5f} });
        addM ("Sample Playground", SM, { {"mode",0}, {"source",1}, {"mix",.85f}, {"scan",.1f}, {"spread",.8f}, {"reverb",.3f} },
              { {"grainSize",300}, {"density",12}, {"position",0}, {"spray",.05f}, {"pitch",0} },
              { {"grainSize",60}, {"density",80}, {"position",.5f}, {"spray",.4f}, {"pitch",12}, {"scan",1} },
              { {"grainSize",400}, {"density",20}, {"position",.8f}, {"spray",.2f}, {"pitch",-12}, {"scan",-.2f} },
              { {"grainSize",25}, {"density",150}, {"position",.3f}, {"spray",.9f}, {"pitchScatter",12}, {"reverseProb",.5f}, {"scan",0} });

        // ------------------------------------------------------------------ 1.1: Spectral FX (bin effects, mode 2)
        const char* SF = "Spectral FX";
        add ("Bin Scatter", SF, { {"mode",2}, {"mix",.6f}, {"blur",.2f}, {"binFx",1}, {"binMix",.8f}, {"binChar",.5f}, {"binMotion",.55f}, {"reverb",.3f} });
        add ("Spectral Echoes", SF, { {"mode",2}, {"mix",.55f}, {"blur",.05f}, {"binFx",2}, {"binMix",.6f}, {"binChar",.45f}, {"binMotion",.7f}, {"binFeedback",.6f}, {"reverb",.25f} });
        add ("Moving Comb", SF, { {"mode",2}, {"mix",.7f}, {"blur",.1f}, {"binFx",3}, {"binMix",.85f}, {"binChar",.35f}, {"binMotion",.5f}, {"tilt",.1f}, {"reverb",.2f} });
        add ("Robot Choir", SF, { {"mode",2}, {"mix",.65f}, {"blur",.15f}, {"binFx",4}, {"binMix",.9f}, {"binChar",.2f}, {"resonance",.4f}, {"resRoot",48}, {"resChord",3}, {"reverb",.3f} });
        add ("Whisper Wash", SF, { {"mode",2}, {"mix",.6f}, {"blur",.5f}, {"binFx",5}, {"binMix",.85f}, {"binChar",.4f}, {"reverb",.4f}, {"reverbDecay",5} });
        add ("Spectral Crush", SF, { {"mode",2}, {"mix",.6f}, {"blur",0}, {"binFx",6}, {"binMix",1}, {"binChar",.5f}, {"binMotion",.3f}, {"reverb",.1f} });
        addM ("Bin Weather", SF, { {"mode",2}, {"mix",.6f}, {"blur",.1f}, {"binFx",2}, {"binMix",.6f}, {"reverb",.3f} },
              { {"binChar",.15f}, {"binMotion",0}, {"binFeedback",.2f} },
              { {"binChar",.8f}, {"binMotion",1}, {"binFeedback",.75f}, {"binMix",.8f} },
              { {"binChar",.4f}, {"binMotion",.5f}, {"binFeedback",.5f}, {"specShift",12} },
              { {"binChar",1}, {"binMotion",.3f}, {"binFeedback",.85f}, {"blur",.5f} });

        // ------------------------------------------------------------------ 1.1: Fragments (fragment sequencer, mode 0)
        const char* FR = "Fragments";
        add ("Slice Shuffle", FR, { {"mode",0}, {"mix",.7f}, {"fragOn",1}, {"fragOrder",4}, {"fragSteps",16}, {"fragSlices",8}, {"fragRange",.5f}, {"fragSwing",.3f}, {"grainSize",110}, {"density",40}, {"spray",0}, {"jitter",.1f}, {"window",3}, {"spread",.3f}, {"reverb",.15f} });
        add ("Octave Stairs", FR, { {"mode",0}, {"mix",.6f}, {"fragOn",1}, {"fragOrder",0}, {"fragPitch",1}, {"fragSteps",8}, {"fragSlices",4}, {"fragRange",.3f}, {"grainSize",90}, {"density",50}, {"spray",.02f}, {"window",3}, {"reverb",.25f} });
        add ("Drunk Tape", FR, { {"mode",0}, {"mix",.6f}, {"fragOn",1}, {"fragOrder",5}, {"fragProb",.85f}, {"fragSwing",.55f}, {"fragSlices",12}, {"fragRange",.8f}, {"grainSize",140}, {"density",30}, {"spray",.03f}, {"grainDetune",20}, {"grainFilter",1}, {"grainCutoff",5000}, {"reverb",.2f} });
        add ("Arp Fragments", FR, { {"mode",0}, {"mix",.6f}, {"fragOn",1}, {"fragOrder",2}, {"fragPitch",3}, {"fragSteps",8}, {"fragSlices",6}, {"fragRange",.4f}, {"fragGate",.6f}, {"grainSize",70}, {"density",60}, {"spray",0}, {"window",4}, {"spread",.6f}, {"reverb",.3f} });
        add ("Stutter Chance", FR, { {"mode",0}, {"mix",.65f}, {"fragOn",1}, {"fragOrder",3}, {"fragDiv",2}, {"fragProb",.6f}, {"fragGate",.35f}, {"fragSteps",16}, {"fragSlices",16}, {"fragRange",.25f}, {"grainSize",40}, {"density",120}, {"spray",0}, {"window",4} });
        add ("Fifth Chopper", FR, { {"mode",0}, {"mix",.6f}, {"fragOn",1}, {"fragOrder",1}, {"fragPitch",2}, {"fragDiv",6}, {"fragSteps",4}, {"fragSlices",4}, {"fragRange",.6f}, {"fragGate",.9f}, {"grainSize",200}, {"density",25}, {"spray",.02f}, {"window",1}, {"reverb",.35f} });
        add ("Sample Slicer", FR, { {"mode",0}, {"source",1}, {"mix",.9f}, {"fragOn",1}, {"fragOrder",3}, {"fragSteps",16}, {"fragSlices",16}, {"fragRange",1}, {"position",0}, {"grainSize",100}, {"density",45}, {"spray",0}, {"jitter",0}, {"window",3}, {"reverb",.15f} });

        // ------------------------------------------------------------------ 1.1: Spectral Sampler (mode 2; load a sample or capture the input)
        const char* SS = "Spectral Sampler";
        add ("Time Stretch Pad", SS, { {"mode",2}, {"mix",.9f}, {"spSource",1}, {"spPlay",1}, {"spSpeed",.25f}, {"blur",.3f}, {"reverb",.4f}, {"reverbDecay",6} });
        add ("Frozen Moment", SS, { {"mode",2}, {"mix",.9f}, {"spSource",1}, {"spPlay",1}, {"spSpeed",0}, {"spStart",.3f}, {"spScatter",.15f}, {"blur",.4f}, {"reverb",.35f} });
        add ("Spectral Reverse", SS, { {"mode",2}, {"mix",.9f}, {"spSource",1}, {"spPlay",1}, {"spSpeed",-1}, {"blur",.1f}, {"reverb",.3f} });
        add ("Capture And Stretch", SS, { {"mode",2}, {"mix",.85f}, {"spSource",0}, {"spPlay",1}, {"spSpeed",.5f}, {"blur",.2f}, {"reverb",.35f} });
        add ("Cross Voice", SS, { {"mode",2}, {"mix",.85f}, {"spSource",1}, {"spPlay",1}, {"spSpeed",.5f}, {"spCross",.85f}, {"blur",.1f}, {"reverb",.2f} });
        add ("Scatter Cloud", SS, { {"mode",2}, {"mix",.9f}, {"spSource",1}, {"spPlay",1}, {"spSpeed",.1f}, {"spScatter",.7f}, {"binFx",5}, {"binMix",.3f}, {"blur",.3f}, {"reverb",.45f} });
        return p;
    }();
    return presets;
}
} // namespace mist
