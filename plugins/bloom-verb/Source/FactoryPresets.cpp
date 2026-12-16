#include "PresetManager.h"

namespace bloom
{
    const std::vector<FactoryPreset>& getFactoryPresets()
    {
        static const std::vector<FactoryPreset> presets = []
        {
            std::vector<FactoryPreset> p;
            auto add = [&p] (const char* n, const char* c, std::vector<std::pair<const char*, float>> v)
            {
                p.push_back ({ n, c, std::move (v) });
            };

            // ---------------- Shimmer (mode 0) ----------------
            const char* S = "Shimmer";
            add ("Octave Cloud", S, { {"mode",0}, {"mix",.3f}, {"decay",6}, {"size",.7f}, {"predelay",30}, {"shim1",.4f}, {"pitch1",12}, {"shimTone",7000}, {"output",-1} });
            add ("Angel Choir", S, { {"mode",0}, {"mix",.35f}, {"decay",8}, {"size",.8f}, {"predelay",40}, {"shim1",.5f}, {"shim2",.3f}, {"pitch1",12}, {"pitch2",19}, {"modDepth",.5f}, {"output",-2} });
            add ("Fifth And Octave", S, { {"mode",0}, {"mix",.3f}, {"decay",7}, {"size",.7f}, {"shim1",.45f}, {"shim2",.35f}, {"pitch1",12}, {"pitch2",7}, {"lowCut",150}, {"output",-2} });
            add ("Dark Octave Down", S, { {"mode",0}, {"mix",.35f}, {"decay",9}, {"size",.75f}, {"shim1",.55f}, {"pitch1",-12}, {"shimTone",2500}, {"hiDamp",4500}, {"bassMult",1.2f}, {"output",-1} });
            add ("Sub Shimmer Bed", S, { {"mode",0}, {"mix",.3f}, {"decay",12}, {"size",.8f}, {"shim1",.5f}, {"shim2",.4f}, {"pitch1",-12}, {"pitch2",-5}, {"shimTone",2000}, {"hiDamp",3500}, {"output",-2} });
            add ("Frozen Halo", S, { {"mode",0}, {"mix",.45f}, {"decay",20}, {"size",.9f}, {"shim1",.5f}, {"pitch1",12}, {"freeze",1}, {"modDepth",.6f}, {"width",1.6f}, {"output",-3} });
            add ("Eternal Drone", S, { {"mode",0}, {"mix",.5f}, {"decay",40}, {"size",1.0f}, {"shim1",.6f}, {"shim2",.4f}, {"pitch1",12}, {"pitch2",7}, {"freeze",1}, {"modDepth",.7f}, {"modRate",.2f}, {"output",-4} });
            add ("Glass Keys", S, { {"mode",0}, {"mix",.25f}, {"decay",4}, {"size",.5f}, {"predelay",15}, {"shim1",.35f}, {"pitch1",12}, {"shimTone",10000}, {"hiDamp",12000}, {"lowCut",200} });
            add ("Vocal Ascension", S, { {"mode",0}, {"mix",.28f}, {"decay",5}, {"size",.65f}, {"predelay",60}, {"shim1",.4f}, {"pitch1",12}, {"duck",.5f}, {"lowCut",180}, {"highCut",14000}, {"output",-1} });
            add ("Double Octave Sky", S, { {"mode",0}, {"mix",.3f}, {"decay",10}, {"size",.85f}, {"shim1",.4f}, {"shim2",.3f}, {"pitch1",12}, {"pitch2",24}, {"shimTone",9000}, {"output",-2} });
            add ("Slow Bloom Pad", S, { {"mode",0}, {"mix",.4f}, {"decay",10}, {"size",.8f}, {"shim1",.5f}, {"pitch1",12}, {"bloom",.6f}, {"modDepth",.5f}, {"output",-2} });
            add ("Minor Third Glow", S, { {"mode",0}, {"mix",.3f}, {"decay",6}, {"size",.7f}, {"shim1",.4f}, {"shim2",.3f}, {"pitch1",12}, {"pitch2",3}, {"shimTone",5000} });
            add ("Shimmer Wash (Send)", S, { {"mode",0}, {"mix",1.0f}, {"decay",9}, {"size",.8f}, {"predelay",25}, {"shim1",.45f}, {"pitch1",12}, {"lowCut",200}, {"highCut",12000}, {"output",-4} });
            add ("Ducked Guitar Shine", S, { {"mode",0}, {"mix",.35f}, {"decay",6}, {"size",.7f}, {"shim1",.45f}, {"pitch1",12}, {"pitch2",7}, {"shim2",.2f}, {"duck",.6f}, {"modDepth",.5f}, {"output",-1} });

            // ---------------- Vintage (mode 1) ----------------
            const char* V = "Vintage";
            add ("Studio Plate", V, { {"mode",1}, {"mix",.25f}, {"decay",2.2f}, {"size",.5f}, {"predelay",15}, {"vintType",0}, {"age",.2f}, {"lowCut",120} });
            add ("Bright Vocal Plate", V, { {"mode",1}, {"mix",.22f}, {"decay",1.8f}, {"size",.45f}, {"predelay",25}, {"vintType",0}, {"hiDamp",14000}, {"lowCut",200}, {"duck",.3f} });
            add ("Snare Plate Crack", V, { {"mode",1}, {"mix",.3f}, {"decay",1.4f}, {"size",.4f}, {"vintType",0}, {"age",.3f}, {"lowCut",300}, {"highCut",16000} });
            add ("Echo Chamber", V, { {"mode",1}, {"mix",.3f}, {"decay",2.8f}, {"size",.55f}, {"predelay",20}, {"vintType",1}, {"age",.4f}, {"hiDamp",6500} });
            add ("Concrete Chamber", V, { {"mode",1}, {"mix",.28f}, {"decay",3.5f}, {"size",.65f}, {"vintType",1}, {"diffusion",.6f}, {"hiDamp",8000}, {"lowCut",100} });
            add ("Seventies Hall", V, { {"mode",1}, {"mix",.3f}, {"decay",3.8f}, {"size",.7f}, {"predelay",30}, {"vintType",2}, {"age",.5f}, {"modDepth",.5f}, {"hiDamp",6000} });
            add ("Eighties Hall", V, { {"mode",1}, {"mix",.32f}, {"decay",4.5f}, {"size",.75f}, {"predelay",35}, {"vintType",3}, {"age",.35f}, {"modDepth",.35f}, {"hiDamp",10000}, {"output",-1} });
            add ("Tape Worn Hall", V, { {"mode",1}, {"mix",.35f}, {"decay",5}, {"size",.7f}, {"vintType",2}, {"age",.9f}, {"hiDamp",3500}, {"modDepth",.6f}, {"modRate",.2f} });
            add ("Big Gated Era Hall", V, { {"mode",1}, {"mix",.4f}, {"decay",2.5f}, {"size",.8f}, {"vintType",3}, {"age",.2f}, {"diffusion",.9f}, {"highCut",15000}, {"duck",.2f}, {"output",-1} });

            // ---------------- Natural (mode 2) ----------------
            const char* N = "Natural";
            add ("Tight Booth", N, { {"mode",2}, {"mix",.15f}, {"decay",.4f}, {"size",.2f}, {"roomType",0}, {"erLevel",.6f}, {"predelay",5} });
            add ("Wooden Room", N, { {"mode",2}, {"mix",.2f}, {"decay",.9f}, {"size",.35f}, {"roomType",0}, {"erLevel",.5f}, {"hiDamp",7000} });
            add ("Drum Room", N, { {"mode",2}, {"mix",.3f}, {"decay",1.2f}, {"size",.5f}, {"roomType",0}, {"erLevel",.7f}, {"lowCut",80}, {"width",1.3f} });
            add ("Live Studio", N, { {"mode",2}, {"mix",.22f}, {"decay",1.6f}, {"size",.5f}, {"predelay",12}, {"roomType",1}, {"erLevel",.5f} });
            add ("Vocal Booth Air", N, { {"mode",2}, {"mix",.18f}, {"decay",1.1f}, {"size",.4f}, {"predelay",10}, {"roomType",1}, {"erLevel",.4f}, {"lowCut",150}, {"hiDamp",12000} });
            add ("Recital Hall", N, { {"mode",2}, {"mix",.3f}, {"decay",2.6f}, {"size",.65f}, {"predelay",25}, {"roomType",2}, {"erLevel",.5f} });
            add ("Concert Hall", N, { {"mode",2}, {"mix",.32f}, {"decay",3.4f}, {"size",.8f}, {"predelay",35}, {"roomType",2}, {"erLevel",.45f}, {"bassMult",1.1f} });
            add ("Orchestral Stage", N, { {"mode",2}, {"mix",.35f}, {"decay",3.0f}, {"size",.85f}, {"predelay",40}, {"roomType",2}, {"erLevel",.6f}, {"width",1.4f}, {"output",-1} });
            add ("Stone Church", N, { {"mode",2}, {"mix",.35f}, {"decay",6.5f}, {"size",.85f}, {"predelay",45}, {"roomType",3}, {"erLevel",.4f}, {"hiDamp",6500}, {"output",-1} });
            add ("Cathedral Choir", N, { {"mode",2}, {"mix",.4f}, {"decay",9.5f}, {"size",1.0f}, {"predelay",50}, {"roomType",3}, {"erLevel",.35f}, {"hiDamp",5000}, {"modDepth",.3f}, {"output",-2} });

            // ---------------- Space (mode 3) ----------------
            const char* Sp = "Space";
            add ("Deep Space", Sp, { {"mode",3}, {"mix",.4f}, {"decay",15}, {"size",.9f}, {"predelay",50}, {"modDepth",.5f}, {"output",-2} });
            add ("Infinite Hall", Sp, { {"mode",3}, {"mix",.45f}, {"decay",30}, {"size",1.0f}, {"predelay",30}, {"hiDamp",6000}, {"width",1.5f}, {"output",-3} });
            add ("Gravity Well", Sp, { {"mode",3}, {"mix",.4f}, {"decay",18}, {"size",.9f}, {"gravity",.7f}, {"bassMult",1.5f}, {"hiDamp",5000}, {"output",-2} });
            add ("Anti-Gravity Rise", Sp, { {"mode",3}, {"mix",.4f}, {"decay",16}, {"size",.85f}, {"gravity",-.7f}, {"hiDamp",14000}, {"modDepth",.5f}, {"output",-2} });
            add ("Freeze Field", Sp, { {"mode",3}, {"mix",.5f}, {"decay",45}, {"size",1.0f}, {"freeze",1}, {"modDepth",.6f}, {"width",1.7f}, {"output",-4} });
            add ("Nebula Bloom", Sp, { {"mode",3}, {"mix",.45f}, {"decay",20}, {"size",.9f}, {"bloom",.7f}, {"modDepth",.6f}, {"modRate",.2f}, {"output",-3} });
            add ("Cavern Of Light", Sp, { {"mode",3}, {"mix",.4f}, {"decay",12}, {"size",.8f}, {"predelay",80}, {"hiDamp",16000}, {"diffusion",.9f}, {"output",-2} });
            add ("Black Hole Kill Switch", Sp, { {"mode",3}, {"mix",.55f}, {"decay",60}, {"size",1.0f}, {"gravity",.5f}, {"hiDamp",4000}, {"kill",0}, {"output",-4} });
            add ("Orbital Wash (Send)", Sp, { {"mode",3}, {"mix",1.0f}, {"decay",14}, {"size",.9f}, {"predelay",40}, {"lowCut",200}, {"highCut",13000}, {"output",-4} });
            add ("Vast Ambience", Sp, { {"mode",3}, {"mix",.3f}, {"decay",8}, {"size",.8f}, {"predelay",35}, {"duck",.4f}, {"modDepth",.4f}, {"output",-1} });

            // ---------------- Convolution (mode 4) ----------------
            const char* C = "Convolution";
            add ("Real Hall", C, { {"mode",4}, {"mix",.3f}, {"irSelect",0}, {"predelay",20} });
            add ("Grand Hall", C, { {"mode",4}, {"mix",.32f}, {"irSelect",1}, {"predelay",30}, {"lowCut",80}, {"output",-1} });
            add ("Stone Cathedral", C, { {"mode",4}, {"mix",.35f}, {"irSelect",2}, {"predelay",40}, {"hiDamp",7000}, {"output",-2} });
            add ("Classic Plate IR", C, { {"mode",4}, {"mix",.25f}, {"irSelect",3}, {"irLength",.6f}, {"lowCut",150} });
            add ("Chamber IR", C, { {"mode",4}, {"mix",.28f}, {"irSelect",4}, {"irLength",.7f} });
            add ("Small Room IR", C, { {"mode",4}, {"mix",.2f}, {"irSelect",5}, {"irLength",.5f}, {"lowCut",100} });
            add ("Dark Cloud IR", C, { {"mode",4}, {"mix",.4f}, {"irSelect",6}, {"irStretch",1.5f}, {"hiDamp",5000}, {"output",-2} });
            add ("Stretched Hall", C, { {"mode",4}, {"mix",.35f}, {"irSelect",1}, {"irStretch",2.0f}, {"predelay",50}, {"output",-2} });
            add ("Compressed Cathedral", C, { {"mode",4}, {"mix",.3f}, {"irSelect",2}, {"irStretch",.6f}, {"irLength",.5f}, {"width",1.3f} });

            // ---------------- Reverse (mode 5) ----------------
            const char* R = "Reverse";
            add ("Reverse Swell", R, { {"mode",5}, {"mix",.35f}, {"decay",4}, {"swellTime",1200}, {"swellShape",.5f}, {"swellSync",0} });
            add ("Slow Rise", R, { {"mode",5}, {"mix",.4f}, {"decay",6}, {"swellTime",3000}, {"swellShape",.7f}, {"hiDamp",7000}, {"output",-1} });
            add ("Quarter Note Rise", R, { {"mode",5}, {"mix",.35f}, {"decay",3}, {"swellSync",1}, {"swellDiv",1}, {"swellShape",.5f} });
            add ("Half Note Reverse", R, { {"mode",5}, {"mix",.35f}, {"decay",4}, {"swellSync",1}, {"swellDiv",2}, {"swellShape",.6f} });
            add ("One Bar Ascent", R, { {"mode",5}, {"mix",.4f}, {"decay",6}, {"swellSync",1}, {"swellDiv",3}, {"swellShape",.7f}, {"output",-1} });
            add ("Two Bar Tide", R, { {"mode",5}, {"mix",.45f}, {"decay",10}, {"swellSync",1}, {"swellDiv",4}, {"swellShape",.8f}, {"width",1.5f}, {"output",-2} });
            add ("Eighth Note Flutter", R, { {"mode",5}, {"mix",.3f}, {"decay",2}, {"swellSync",1}, {"swellDiv",0}, {"swellShape",.3f}, {"lowCut",200} });
            add ("Vocal Pre-Verb", R, { {"mode",5}, {"mix",.25f}, {"decay",3}, {"swellTime",600}, {"swellShape",.4f}, {"lowCut",200}, {"highCut",14000}, {"duck",.3f} });

            // ================= Wave 2 classics =================
            // ---------------- Plate (mode 6) ----------------
            const char* Pl = "Plate";
            add ("Gold Foil Vocal", Pl, { {"mode",6}, {"mix",.22f}, {"decay",2.0f}, {"size",.5f}, {"predelay",30}, {"character",.7f}, {"lowCut",180}, {"duck",.25f} });
            add ("Steel Snare Plate", Pl, { {"mode",6}, {"mix",.3f}, {"decay",1.5f}, {"size",.4f}, {"predelay",5}, {"character",.85f}, {"lowCut",250}, {"diffusion",.9f} });
            add ("Dark Sixties Plate", Pl, { {"mode",6}, {"mix",.28f}, {"decay",3.2f}, {"size",.6f}, {"predelay",15}, {"character",.15f}, {"hiDamp",5500}, {"modDepth",.2f} });
            add ("Long Ballad Plate", Pl, { {"mode",6}, {"mix",.3f}, {"decay",4.5f}, {"size",.75f}, {"predelay",45}, {"character",.55f}, {"lowCut",150}, {"modDepth",.35f}, {"output",-1} });
            add ("Plate Send (100% wet)", Pl, { {"mode",6}, {"mix",1.0f}, {"decay",2.6f}, {"size",.55f}, {"predelay",20}, {"character",.6f}, {"lowCut",200}, {"highCut",14000}, {"output",-4} });

            // ---------------- Room (mode 7) ----------------
            const char* Rm = "Room";
            add ("Small Live Room", Rm, { {"mode",7}, {"mix",.2f}, {"decay",.6f}, {"size",.25f}, {"character",.55f}, {"erLevel",.7f} });
            add ("Kit Room Smash", Rm, { {"mode",7}, {"mix",.35f}, {"decay",.9f}, {"size",.4f}, {"character",.85f}, {"erLevel",.9f}, {"lowCut",90}, {"width",1.3f} });
            add ("Carpeted Den", Rm, { {"mode",7}, {"mix",.18f}, {"decay",.45f}, {"size",.2f}, {"character",.1f}, {"erLevel",.6f}, {"hiDamp",5000} });
            add ("Big Wooden Room", Rm, { {"mode",7}, {"mix",.25f}, {"decay",1.4f}, {"size",.7f}, {"predelay",8}, {"character",.45f}, {"erLevel",.6f} });
            add ("Garage Band", Rm, { {"mode",7}, {"mix",.3f}, {"decay",1.1f}, {"size",.5f}, {"character",.95f}, {"erLevel",.8f}, {"hiDamp",12000}, {"bassMult",1.2f} });

            // ---------------- Chamber (mode 8) ----------------
            const char* Ch = "Chamber";
            add ("Basement Echo Chamber", Ch, { {"mode",8}, {"mix",.28f}, {"decay",2.4f}, {"size",.5f}, {"predelay",20}, {"character",.4f}, {"erLevel",.5f} });
            add ("Tiled Vocal Chamber", Ch, { {"mode",8}, {"mix",.24f}, {"decay",1.9f}, {"size",.4f}, {"predelay",35}, {"character",.8f}, {"erLevel",.4f}, {"lowCut",160} });
            add ("Concrete Stairwell", Ch, { {"mode",8}, {"mix",.32f}, {"decay",3.6f}, {"size",.75f}, {"character",.6f}, {"erLevel",.7f}, {"hiDamp",11000} });
            add ("Warm Strings Chamber", Ch, { {"mode",8}, {"mix",.3f}, {"decay",2.8f}, {"size",.65f}, {"predelay",25}, {"character",.2f}, {"erLevel",.45f}, {"hiDamp",6500}, {"bassMult",1.15f} });
            add ("Motown Style Chamber", Ch, { {"mode",8}, {"mix",.26f}, {"decay",2.2f}, {"size",.55f}, {"predelay",15}, {"character",.55f}, {"erLevel",.55f}, {"lowCut",120}, {"highCut",12000} });

            // ---------------- Spring (mode 9) ----------------
            const char* Spr = "Spring";
            add ("Surf Drip", Spr, { {"mode",9}, {"mix",.4f}, {"decay",2.8f}, {"size",.5f}, {"springs",1}, {"springTension",.35f}, {"springDrip",.9f} });
            add ("Amp Spring Tank", Spr, { {"mode",9}, {"mix",.25f}, {"decay",2.0f}, {"size",.5f}, {"springs",2}, {"springTension",.5f}, {"springDrip",.5f} });
            add ("Single Spring Twang", Spr, { {"mode",9}, {"mix",.3f}, {"decay",1.6f}, {"size",.4f}, {"springs",0}, {"springTension",.7f}, {"springDrip",.6f} });
            add ("Dub Spring Splash", Spr, { {"mode",9}, {"mix",.45f}, {"decay",4.5f}, {"size",.7f}, {"springs",2}, {"springTension",.25f}, {"springDrip",1.0f}, {"modDepth",.5f}, {"lowCut",150} });
            add ("Tight Studio Spring", Spr, { {"mode",9}, {"mix",.2f}, {"decay",1.2f}, {"size",.3f}, {"springs",1}, {"springTension",.85f}, {"springDrip",.2f}, {"modDepth",.1f} });

            // ---------------- Gated (mode 10) ----------------
            const char* Gt = "Gated";
            add ("Eighties Gated Snare", Gt, { {"mode",10}, {"mix",.4f}, {"decay",2.5f}, {"size",.6f}, {"gateShape",0}, {"gateTime",320}, {"gateThresh",-28}, {"lowCut",150} });
            add ("Huge Tom Gate", Gt, { {"mode",10}, {"mix",.45f}, {"decay",3.5f}, {"size",.8f}, {"gateShape",0}, {"gateTime",450}, {"gateThresh",-32}, {"width",1.4f} });
            add ("Nonlinear Burst", Gt, { {"mode",10}, {"mix",.4f}, {"size",.6f}, {"gateShape",1}, {"gateTime",280}, {"gateThresh",-30} });
            add ("Reverse Gate Snare", Gt, { {"mode",10}, {"mix",.45f}, {"size",.6f}, {"gateShape",2}, {"gateTime",350}, {"gateThresh",-30}, {"lowCut",200} });
            add ("Short Clap Gate", Gt, { {"mode",10}, {"mix",.35f}, {"decay",1.5f}, {"size",.4f}, {"gateShape",0}, {"gateTime",160}, {"gateThresh",-24}, {"lowCut",250} });

            // ---------------- 80s Digital (mode 11) ----------------
            const char* Dg = "80s Digital";
            add ("Digital Concert Hall", Dg, { {"mode",11}, {"mix",.3f}, {"decay",3.2f}, {"size",.7f}, {"predelay",30}, {"digiType",0}, {"age",.2f} });
            add ("Rich Digital Plate", Dg, { {"mode",11}, {"mix",.25f}, {"decay",2.2f}, {"size",.5f}, {"predelay",15}, {"digiType",1}, {"age",.15f}, {"lowCut",150} });
            add ("Small Digital Room", Dg, { {"mode",11}, {"mix",.22f}, {"decay",.9f}, {"size",.4f}, {"digiType",2}, {"age",.3f} });
            add ("Chorus Space Pads", Dg, { {"mode",11}, {"mix",.4f}, {"decay",6}, {"size",.8f}, {"predelay",40}, {"digiType",3}, {"modDepth",.8f}, {"modRate",.4f}, {"age",.2f}, {"output",-2} });
            add ("Crunchy Early Digital", Dg, { {"mode",11}, {"mix",.35f}, {"decay",2.8f}, {"size",.6f}, {"digiType",0}, {"age",.9f}, {"hiDamp",7000} });

            // ---------------- Huge Space (mode 12) ----------------
            const char* Hg = "Huge Space";
            add ("Endless Horizon", Hg, { {"mode",12}, {"mix",.45f}, {"decay",25}, {"size",.95f}, {"predelay",40}, {"character",.6f}, {"modDepth",.5f}, {"output",-3} });
            add ("Event Horizon", Hg, { {"mode",12}, {"mix",.55f}, {"decay",50}, {"size",1.0f}, {"character",.9f}, {"gravity",.4f}, {"hiDamp",5000}, {"width",1.6f}, {"output",-5} });
            add ("Blooming Galaxy", Hg, { {"mode",12}, {"mix",.5f}, {"decay",30}, {"size",.9f}, {"character",.7f}, {"gravity",-.6f}, {"modDepth",.6f}, {"output",-4} });
            add ("Ambient Cloud Send", Hg, { {"mode",12}, {"mix",1.0f}, {"decay",18}, {"size",.85f}, {"predelay",60}, {"character",.5f}, {"lowCut",250}, {"highCut",11000}, {"output",-6} });
            add ("Frozen Continent", Hg, { {"mode",12}, {"mix",.6f}, {"decay",60}, {"size",1.0f}, {"character",.8f}, {"freeze",1}, {"modDepth",.7f}, {"width",1.8f}, {"output",-6} });

            // ---------------- Auto-Swell (mode 13) ----------------
            const char* As = "Auto-Swell";
            add ("Volume Pedal Swells", As, { {"mode",13}, {"mix",.35f}, {"decay",5}, {"size",.7f}, {"autoRise",500}, {"autoSens",-40}, {"autoDry",1.0f} });
            add ("Slow Violin Bow", As, { {"mode",13}, {"mix",.4f}, {"decay",7}, {"size",.8f}, {"autoRise",1200}, {"autoSens",-42}, {"autoDry",1.0f}, {"modDepth",.5f} });
            add ("Ambient Guitar Wash", As, { {"mode",13}, {"mix",.55f}, {"decay",12}, {"size",.9f}, {"predelay",30}, {"autoRise",800}, {"autoSens",-45}, {"autoDry",.8f}, {"width",1.5f}, {"output",-2} });
            add ("Swell Only The Verb", As, { {"mode",13}, {"mix",.4f}, {"decay",6}, {"size",.75f}, {"autoRise",700}, {"autoSens",-40}, {"autoDry",0.0f} });
            add ("Quick Fade-In Keys", As, { {"mode",13}, {"mix",.3f}, {"decay",4}, {"size",.6f}, {"autoRise",180}, {"autoSens",-38}, {"autoDry",1.0f}, {"lowCut",150} });

            // ---------------- Sound Design ----------------
            const char* D = "Sound Design";
            add ("Infinite Shimmer Storm", D, { {"mode",0}, {"mix",.6f}, {"decay",60}, {"size",1.0f}, {"shim1",.8f}, {"shim2",.6f}, {"pitch1",24}, {"pitch2",12}, {"modDepth",.9f}, {"modRate",.5f}, {"width",2.0f}, {"output",-6} });
            add ("Reverse Cathedral Abyss", D, { {"mode",5}, {"mix",.6f}, {"decay",20}, {"swellTime",4000}, {"swellShape",1.0f}, {"hiDamp",3000}, {"bassMult",1.8f}, {"width",1.8f}, {"output",-4} });
            add ("Metallic Drone Machine", D, { {"mode",3}, {"mix",.7f}, {"decay",50}, {"size",.3f}, {"diffusion",.2f}, {"freeze",1}, {"modDepth",1.0f}, {"modRate",.8f}, {"hiDamp",20000}, {"output",-6} });
            add ("Sub Gravity Crusher", D, { {"mode",3}, {"mix",.5f}, {"decay",35}, {"size",1.0f}, {"gravity",1.0f}, {"bassMult",2.0f}, {"hiDamp",2000}, {"highCut",6000}, {"width",1.2f}, {"output",-6} });

            return p;
        }();
        return presets;
    }
}
