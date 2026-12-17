#include "PresetManager.h"

namespace cmp
{
namespace
{
using KV = std::pair<const char*, float>;
Preset mk (const char* name, const char* cat, std::initializer_list<KV> kv)
{
    Preset p; p.name = name; p.category = cat;
    for (auto& [id, v] : kv)
    {
        const int idx = indexOfId (id);
        jassert (idx >= 0);
        if (idx >= 0) p.values.push_back ({ idx, v });
    }
    return p;
}
// Choice indexes
enum { Clean, Classic, Opto, Vocal, Mastering, Bus, Punch, Pumping };
}

std::vector<Preset> makeFactoryPresets()
{
    std::vector<Preset> v;
    // ---- Drums
    v.push_back (mk ("Punchy Snare", "Drums", { {"cpStyle",Punch}, {"cpThresh",-22}, {"cpRatio",5}, {"cpAttack",25}, {"cpRelease",90}, {"cpKnee",3}, {"cpMakeup",3}, {"cpAutoGain",0} }));
    v.push_back (mk ("Kick Tightener", "Drums", { {"cpStyle",Clean}, {"cpThresh",-18}, {"cpRatio",4}, {"cpAttack",12}, {"cpRelease",70}, {"cpScHp",90}, {"cpMakeup",2}, {"cpKnee",2} }));
    v.push_back (mk ("Room Crush", "Drums", { {"cpStyle",Pumping}, {"cpThresh",-34}, {"cpRatio",12}, {"cpAttack",2}, {"cpRelease",160}, {"cpMakeup",8}, {"cpMix",45}, {"cpKnee",4} }));
    v.push_back (mk ("Parallel Smash", "Drums", { {"cpStyle",Classic}, {"cpThresh",-40}, {"cpRatio",20}, {"cpAttack",1.5f}, {"cpRelease",120}, {"cpMakeup",10}, {"cpMix",35}, {"cpChar",70} }));
    v.push_back (mk ("Drum Bus Glue", "Drums", { {"cpStyle",Bus}, {"cpThresh",-18}, {"busRatio",1}, {"busAttack",3}, {"busRelease",4}, {"cpMakeup",2}, {"cpScHp",80} }));
    v.push_back (mk ("Crack And Body", "Drums", { {"trEnable",1}, {"trAttack",55}, {"trSustain",25}, {"trSpeed",65}, {"cpEnable",1}, {"cpStyle",Clean}, {"cpThresh",-14}, {"cpRatio",3}, {"cpAttack",20}, {"cpRelease",80} }));
    v.push_back (mk ("Dry Tight Kit", "Drums", { {"trEnable",1}, {"trAttack",15}, {"trSustain",-60}, {"trSpeed",70}, {"cpEnable",0} }));
    v.push_back (mk ("Hat Softener", "Drums", { {"cpStyle",Clean}, {"cpThresh",-26}, {"cpRatio",3}, {"cpAttack",0.5f}, {"cpRelease",60}, {"cpScHp",300}, {"cpMakeup",1} }));
    v.push_back (mk ("Trap 808 Control", "Drums", { {"cpStyle",Clean}, {"cpThresh",-14}, {"cpRatio",8}, {"cpAttack",8}, {"cpRelease",200}, {"cpKnee",2}, {"ckEnable",1}, {"ckDrive",3}, {"ckCeiling",-1}, {"ckShape",1}, {"ckKnee",60} }));
    // ---- Vocals
    v.push_back (mk ("Smooth Vocal", "Vocals", { {"cpStyle",Vocal}, {"cpThresh",-24}, {"cpRatio",3.5f}, {"cpAttack",12}, {"cpRelease",160}, {"cpAutoRel",1}, {"cpMakeup",3}, {"cpKnee",10} }));
    v.push_back (mk ("Intimate Vocal", "Vocals", { {"cpStyle",Opto}, {"opPeak",48}, {"opLimit",0}, {"cpMakeup",4} }));
    v.push_back (mk ("Vocal Leveler", "Vocals", { {"cpStyle",Opto}, {"opPeak",62}, {"opLimit",0}, {"cpMakeup",5}, {"opNoise",0} }));
    v.push_back (mk ("Radio Vocal", "Vocals", { {"cpStyle",Classic}, {"cpThresh",-30}, {"cpRatio",8}, {"cpAttack",3}, {"cpRelease",90}, {"cpMakeup",8}, {"cpChar",80}, {"cpScHp",150} }));
    v.push_back (mk ("Lead Vocal Pro", "Vocals", { {"cpStyle",Vocal}, {"cpThresh",-20}, {"cpRatio",4}, {"cpAttack",8}, {"cpRelease",120}, {"cpAutoRel",1}, {"cpAutoGain",1}, {"cpLookahead",2}, {"cpScHp",120}, {"cpKnee",8} }));
    v.push_back (mk ("Whisper Lift", "Vocals", { {"cpStyle",Opto}, {"opPeak",85}, {"opLimit",0}, {"cpMakeup",9}, {"opNoise",1} }));
    v.push_back (mk ("Backing Vocal Bed", "Vocals", { {"cpStyle",Vocal}, {"cpThresh",-28}, {"cpRatio",5}, {"cpAttack",5}, {"cpRelease",140}, {"cpMakeup",4}, {"cpMix",80} }));
    // ---- Bass
    v.push_back (mk ("Even Bass", "Bass", { {"cpStyle",Opto}, {"opPeak",55}, {"opLimit",0}, {"cpMakeup",3} }));
    v.push_back (mk ("Fingered Bass Tamer", "Bass", { {"cpStyle",Clean}, {"cpThresh",-22}, {"cpRatio",4}, {"cpAttack",18}, {"cpRelease",110}, {"cpKnee",8}, {"cpMakeup",3} }));
    v.push_back (mk ("Sub Controller", "Bass", { {"cpStyle",Mastering}, {"cpThresh",-18}, {"cpRatio",3}, {"cpAttack",30}, {"cpRelease",250}, {"cpMakeup",2} }));
    v.push_back (mk ("Dirty Bass", "Bass", { {"cpStyle",Classic}, {"cpThresh",-26}, {"cpRatio",8}, {"cpAttack",6}, {"cpRelease",100}, {"cpChar",100}, {"cpMakeup",5}, {"ckEnable",1}, {"ckDrive",5}, {"ckShape",3}, {"ckCeiling",-1.5f} }));
    // ---- Bus & Mix
    v.push_back (mk ("Mix Bus Glue 2:1", "Bus", { {"cpStyle",Bus}, {"cpThresh",-14}, {"busRatio",0}, {"busAttack",4}, {"busRelease",4}, {"cpMakeup",1}, {"cpScHp",90} }));
    v.push_back (mk ("Mix Bus Cement 4:1", "Bus", { {"cpStyle",Bus}, {"cpThresh",-18}, {"busRatio",1}, {"busAttack",2}, {"busRelease",2}, {"cpMakeup",2}, {"cpScHp",100} }));
    v.push_back (mk ("Loud Bus 10:1", "Bus", { {"cpStyle",Bus}, {"cpThresh",-22}, {"busRatio",2}, {"busAttack",1}, {"busRelease",1}, {"cpMakeup",5}, {"cpScHp",120} }));
    v.push_back (mk ("Gentle Group", "Bus", { {"cpStyle",Clean}, {"cpThresh",-16}, {"cpRatio",2}, {"cpAttack",30}, {"cpRelease",200}, {"cpKnee",12}, {"cpAutoRel",1}, {"cpAutoGain",1} }));
    v.push_back (mk ("Pump Sidechain Feel", "Bus", { {"cpStyle",Pumping}, {"cpThresh",-30}, {"cpRatio",10}, {"cpAttack",1}, {"cpRelease",140}, {"cpMakeup",5}, {"cpScHp",70} }));
    v.push_back (mk ("Stereo Width Control", "Bus", { {"msMode",1}, {"cpStyle",Clean}, {"cpThresh",-20}, {"cpRatio",3}, {"cpAttack",20}, {"cpRelease",140}, {"cpLink",0} }));
    v.push_back (mk ("Lookahead Safety", "Bus", { {"cpStyle",Clean}, {"cpThresh",-8}, {"cpRatio",10}, {"cpAttack",0.5f}, {"cpRelease",60}, {"cpLookahead",3}, {"cpKnee",2}, {"ckEnable",1}, {"ckDrive",0}, {"ckCeiling",-0.5f}, {"ckShape",1} }));
    // ---- Master
    v.push_back (mk ("Master Glue", "Master", { {"cpStyle",Mastering}, {"cpThresh",-12}, {"cpRatio",2}, {"cpAttack",40}, {"cpRelease",300}, {"cpAutoRel",1}, {"cpKnee",14}, {"cpMakeup",1} }));
    v.push_back (mk ("Master Density", "Master", { {"cpStyle",Mastering}, {"cpThresh",-16}, {"cpRatio",3}, {"cpAttack",20}, {"cpRelease",180}, {"cpKnee",12}, {"cpMakeup",2}, {"cpLookahead",2} }));
    v.push_back (mk ("Loud And Clear", "Master", { {"cpStyle",Mastering}, {"cpThresh",-14}, {"cpRatio",2.5f}, {"cpAttack",30}, {"cpRelease",200}, {"cpMakeup",2}, {"ckEnable",1}, {"ckDrive",3}, {"ckCeiling",-0.3f}, {"ckShape",1}, {"ckOS",3}, {"ckKnee",70} }));
    v.push_back (mk ("Soft Clip Finish", "Master", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",4}, {"ckCeiling",-0.5f}, {"ckShape",2}, {"ckOS",3}, {"ckKnee",100} }));
    // ---- Multiband
    v.push_back (mk ("Multiband Master 4", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",4}, {"mbX1",100}, {"mbX2",800}, {"mbX3",5000}, {"mb1Thr",-20}, {"mb1Ratio",2.5f}, {"mb2Thr",-18}, {"mb2Ratio",2}, {"mb3Thr",-20}, {"mb3Ratio",2}, {"mb4Thr",-22}, {"mb4Ratio",2.5f} }));
    v.push_back (mk ("De-Mud", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",3}, {"mbX1",150}, {"mbX2",600}, {"mb2Thr",-26}, {"mb2Ratio",3}, {"mb2Att",20}, {"mb2Rel",160}, {"mb1Ratio",1}, {"mb3Ratio",1} }));
    v.push_back (mk ("De-Harsh", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",3}, {"mbX1",1200}, {"mbX2",4000}, {"mb2Thr",-28}, {"mb2Ratio",3.5f}, {"mb2Att",3}, {"mb2Rel",80}, {"mb1Ratio",1}, {"mb3Ratio",1} }));
    v.push_back (mk ("Low End Lock", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",2}, {"mbX1",160}, {"mb1Thr",-20}, {"mb1Ratio",4}, {"mb1Att",25}, {"mb1Rel",200}, {"mb2Ratio",1} }));
    v.push_back (mk ("Vocal De-Esser", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",3}, {"mbX1",1500}, {"mbX2",5500}, {"mb2Ratio",1}, {"mb1Ratio",1}, {"mb3Thr",-30}, {"mb3Ratio",6}, {"mb3Att",0.5f}, {"mb3Rel",50} }));
    v.push_back (mk ("Air Lift (Upward)", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",2}, {"mbX1",7000}, {"mb1Ratio",1}, {"mb2Mode",2}, {"mb2Thr",-40}, {"mb2Ratio",2.5f}, {"mb2Range",8}, {"mb2Att",10}, {"mb2Rel",200} }));
    v.push_back (mk ("Gate Low Noise", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",2}, {"mbX1",250}, {"mb1Mode",1}, {"mb1Thr",-48}, {"mb1Ratio",3}, {"mb1Att",3}, {"mb1Rel",90}, {"mb2Ratio",1} }));
    v.push_back (mk ("Six Band Tonal Balance", "Multiband", { {"cpEnable",0}, {"mbEnable",1}, {"mbBands",6}, {"mbX1",80}, {"mbX2",250}, {"mbX3",900}, {"mbX4",3000}, {"mbX5",9000}, {"mb1Thr",-22}, {"mb2Thr",-22}, {"mb3Thr",-22}, {"mb4Thr",-24}, {"mb5Thr",-26}, {"mb6Thr",-28}, {"mb1Ratio",2}, {"mb2Ratio",2}, {"mb3Ratio",2}, {"mb4Ratio",2}, {"mb5Ratio",2}, {"mb6Ratio",2} }));
    // ---- Transient
    v.push_back (mk ("More Attack", "Transient", { {"cpEnable",0}, {"trEnable",1}, {"trAttack",60}, {"trSustain",0}, {"trSpeed",55} }));
    v.push_back (mk ("Less Attack", "Transient", { {"cpEnable",0}, {"trEnable",1}, {"trAttack",-60}, {"trSustain",10}, {"trSpeed",55} }));
    v.push_back (mk ("Long Tails", "Transient", { {"cpEnable",0}, {"trEnable",1}, {"trAttack",0}, {"trSustain",70}, {"trSpeed",40} }));
    v.push_back (mk ("Dry Room", "Transient", { {"cpEnable",0}, {"trEnable",1}, {"trAttack",20}, {"trSustain",-75}, {"trSpeed",60} }));
    v.push_back (mk ("Pluck Designer", "Transient", { {"cpEnable",0}, {"trEnable",1}, {"trAttack",45}, {"trSustain",-35}, {"trSpeed",75} }));
    // ---- Clipper
    v.push_back (mk ("Soft Clip 3 dB", "Clipper", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",3}, {"ckCeiling",-0.5f}, {"ckShape",1}, {"ckKnee",65}, {"ckOS",2} }));
    v.push_back (mk ("Hard Clip Drums", "Clipper", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",6}, {"ckCeiling",-1}, {"ckShape",0}, {"ckOS",3} }));
    v.push_back (mk ("Tube Warmth", "Clipper", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",6}, {"ckCeiling",-1}, {"ckShape",3}, {"ckKnee",80}, {"ckOS",2} }));
    v.push_back (mk ("Diode Edge", "Clipper", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",9}, {"ckCeiling",-2}, {"ckShape",4}, {"ckKnee",70}, {"ckOS",2} }));
    v.push_back (mk ("Wave Folder", "Clipper", { {"cpEnable",0}, {"ckEnable",1}, {"ckDrive",10}, {"ckCeiling",-3}, {"ckShape",5}, {"ckKnee",100}, {"ckOS",3}, {"ckMix",60} }));
    // ---- Creative
    v.push_back (mk ("Squash Everything", "Creative", { {"cpStyle",Pumping}, {"cpThresh",-44}, {"cpRatio",30}, {"cpAttack",0.5f}, {"cpRelease",90}, {"cpMakeup",14}, {"cpMix",60}, {"ckEnable",1}, {"ckDrive",4}, {"ckShape",1}, {"ckCeiling",-1} }));
    v.push_back (mk ("Lo-Fi Squeeze", "Creative", { {"cpStyle",Classic}, {"cpThresh",-34}, {"cpRatio",14}, {"cpAttack",4}, {"cpRelease",80}, {"cpMakeup",10}, {"cpChar",100}, {"cpScHp",200}, {"cpScLp",6000} }));
    v.push_back (mk ("Tube Opto Warm", "Creative", { {"cpStyle",Opto}, {"opPeak",75}, {"opLimit",1}, {"cpMakeup",6}, {"opNoise",1} }));
    v.push_back (mk ("Transient Pump", "Creative", { {"trEnable",1}, {"trAttack",70}, {"trSustain",-40}, {"cpEnable",1}, {"cpStyle",Pumping}, {"cpThresh",-26}, {"cpRatio",8}, {"cpAttack",1}, {"cpRelease",120}, {"cpMakeup",5} }));
    v.push_back (mk ("Duck With Sidechain", "Creative", { {"cpStyle",Clean}, {"cpThresh",-30}, {"cpRatio",10}, {"cpAttack",1}, {"cpRelease",180}, {"cpScExt",1}, {"cpKnee",0}, {"cpScHp",50}, {"cpScLp",1000} }));
    // ---- Wave 2 models
    v.push_back (mk ("FET Vocal Grab", "FET", { {"cpModel",M_Fet}, {"fetInput",18}, {"fetOutput",2}, {"fetAttack",3}, {"fetRelease",7}, {"fetRatio",0}, {"cpScHp",100} }));
    v.push_back (mk ("FET Bass Lock", "FET", { {"cpModel",M_Fet}, {"fetInput",20}, {"fetOutput",1}, {"fetAttack",2}, {"fetRelease",5}, {"fetRatio",1}, {"cpChar",60} }));
    v.push_back (mk ("FET Peak Catcher", "FET", { {"cpModel",M_Fet}, {"fetInput",10}, {"fetAttack",7}, {"fetRelease",6}, {"fetRatio",3} }));
    v.push_back (mk ("All Buttons Drums", "FET", { {"cpModel",M_Fet}, {"fetInput",24}, {"fetOutput",3}, {"fetAttack",4}, {"fetRelease",7}, {"fetRatio",4}, {"cpMix",50}, {"cpChar",80} }));
    v.push_back (mk ("All Buttons Room Smash", "FET", { {"cpModel",M_Fet}, {"fetInput",30}, {"fetOutput",4}, {"fetAttack",7}, {"fetRelease",7}, {"fetRatio",4}, {"cpMix",35}, {"cpChar",100} }));
    v.push_back (mk ("Vari-Mu Mix Glue", "Vari-Mu", { {"cpModel",M_VariMu}, {"vmThresh",-20}, {"vmTime",1}, {"vmDrive",25}, {"vmOutput",2} }));
    v.push_back (mk ("Vari-Mu Master Warmth", "Vari-Mu", { {"cpModel",M_VariMu}, {"vmThresh",-16}, {"vmTime",4}, {"vmDrive",40}, {"vmOutput",1.5f} }));
    v.push_back (mk ("Vari-Mu Vocal Velvet", "Vari-Mu", { {"cpModel",M_VariMu}, {"vmThresh",-26}, {"vmTime",0}, {"vmDrive",45}, {"vmOutput",4}, {"cpScHp",90} }));
    v.push_back (mk ("Vari-Mu Round Bass", "Vari-Mu", { {"cpModel",M_VariMu}, {"vmThresh",-22}, {"vmTime",2}, {"vmDrive",60}, {"vmOutput",3} }));
    v.push_back (mk ("OTT Classic", "OTT", { {"cpModel",M_Ott}, {"ottDepth",100} }));
    v.push_back (mk ("OTT Gentle 30", "OTT", { {"cpModel",M_Ott}, {"ottDepth",30} }));
    v.push_back (mk ("OTT Vocal Air", "OTT", { {"cpModel",M_Ott}, {"ottDepth",40}, {"ottDown",60}, {"ottLow",0}, {"ottMid",3}, {"ottHigh",8}, {"ottX1",150} }));
    v.push_back (mk ("OTT Bass Growl", "OTT", { {"cpModel",M_Ott}, {"ottDepth",80}, {"ottTime",40}, {"ottLow",4}, {"ottHigh",8} }));
    v.push_back (mk ("OTT Upward Only", "OTT", { {"cpModel",M_Ott}, {"ottDepth",60}, {"ottDown",0}, {"ottLow",0}, {"ottMid",0}, {"ottHigh",0} }));
    v.push_back (mk ("Kick Punch", "Drum Punch", { {"cpModel",M_DrumPunch}, {"cpThresh",-20}, {"cpRatio",4}, {"cpAttack",15}, {"cpRelease",80}, {"cpKnee",3}, {"dpPunch",70}, {"cpMakeup",2} }));
    v.push_back (mk ("Snare Smack", "Drum Punch", { {"cpModel",M_DrumPunch}, {"cpThresh",-24}, {"cpRatio",5}, {"cpAttack",8}, {"cpRelease",100}, {"cpKnee",3}, {"dpPunch",80}, {"dpBody",40}, {"cpMakeup",3} }));
    v.push_back (mk ("Drum Bus Punch NY", "Drum Punch", { {"cpModel",M_DrumPunch}, {"cpThresh",-18}, {"cpRatio",3}, {"cpAttack",20}, {"cpRelease",120}, {"dpPunch",50}, {"dpCrush",45}, {"cpScHp",60} }));
    v.push_back (mk ("Tight Toms", "Drum Punch", { {"cpModel",M_DrumPunch}, {"cpThresh",-22}, {"cpRatio",4}, {"cpAttack",12}, {"cpRelease",70}, {"dpPunch",40}, {"dpBody",-50}, {"cpMakeup",2} }));
    v.push_back (mk ("Room Crusher", "Drum Punch", { {"cpModel",M_DrumPunch}, {"cpThresh",-30}, {"cpRatio",2}, {"cpAttack",25}, {"cpRelease",150}, {"dpPunch",20}, {"dpCrush",90} }));
    return v;
}
}
