#include "Presets.h"
#include "Engine/Params.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace va
{
namespace
{
std::string lower(std::string s) { for (auto& c : s) c = (char) std::tolower((unsigned char) c); return s; }

// reusable fragments
const char* kHall = " rv_on=1 rv_size=0.65 rv_damp=0.45 rv_mix=0.28";
const char* kRoom = " rv_on=1 rv_size=0.3 rv_damp=0.5 rv_mix=0.15";
const char* kEcho = " dl_on=1 dl_syncl=1/8 dl_syncr=1/8. dl_fb=0.38 dl_mix=0.25 dl_ping=1";
const char* kWide = " ch_on=1 ch_mode=Ensemble ch_mix=0.45";
const char* kSat = " dist_on=1 dist_type=Tube dist_drive=0.25 dist_mix=0.35";

std::vector<Preset> build()
{
    std::vector<Preset> v;
    auto add = [&](const char* name, const char* cat, const std::string& spec) { v.push_back({ name, cat, spec }); };
    const std::string hall = kHall, room = kRoom, echo = kEcho, wide = kWide, sat = kSat;

    // ------------------------------------------------------------ Lead
    add("Init", "Lead", "");
    add("Classic Saw Lead", "Lead", "mode=Legato porta=45 a1_uni=3 a1_det=0.2 a2_lvl=0.6 a2_uni=3 a2_fine=7 a2_det=0.25 f1_cut=5500 f1_res=0.2 f1_env=0.2 m1_d=400 m1_s=0.3 amp_s=0.85 amp_r=180" + echo + hall);
    add("Hyper Lead", "Lead", "a1_uni=7 a1_det=0.55 a2_lvl=0.7 a2_uni=7 a2_det=0.5 a2_oct=1 a2_semi=0 f1_cut=9000 f1_res=0.15 amp_s=0.9 amp_r=220 mode=Legato porta=30" + wide + echo + hall);
    add("Spire Supersaw", "Lead", "a1_uni=8 a1_det=0.65 a1_spread=1 a2_lvl=0.8 a2_uni=8 a2_det=0.6 a2_fine=5 f1_type=LP24 f1_cut=7500 f1_env=0.25 m1_a=3 m1_d=900 m1_s=0.6 amp_a=3 amp_s=0.9 amp_r=350 eq_on=1 eq_high=2.5" + hall + wide);
    add("Purity Glass Lead", "Lead", "a1_wave=Triangle a1_uni=2 a1_det=0.1 a2_wave=Sine a2_lvl=0.55 a2_oct=1 pa_xmode=FM pa_xamt=0.18 f1_cut=11000 amp_s=0.8 amp_r=500 l1_rate=5.3 l1_fade=600 mm1_src=LFO_1 mm1_dst=Pitch mm1_amt=0.045" + echo + hall);
    add("Square Mono", "Lead", "mode=Mono a1_wave=Pulse a1_pw=0.4 a1_uni=2 a1_det=0.1 a2_wave=Pulse a2_lvl=0.5 a2_oct=-1 a2_pw=0.55 f1_cut=2600 f1_res=0.35 f1_env=0.5 m1_d=220 m1_s=0.2 amp_s=0.9 amp_r=90 porta=60" + echo);
    add("Sync Scream", "Lead", "mode=Mono a1_wave=Saw a1_uni=2 a1_det=0.15 a2_wave=Saw a2_lvl=0 pa_xmode=Sync pa_xamt=0.2 f1_cut=8000 f1_res=0.2 amp_s=0.9 amp_r=100 l1_rate=0.4 mm1_src=Mod_Env_1 mm1_dst=XMod_A mm1_amt=0.7 m1_a=40 m1_d=1200 m1_s=0.3 dist_on=1 dist_type=Soft dist_drive=0.35 dist_mix=0.4" + echo);
    add("Vowel Lead", "Lead", "a1_uni=3 a1_det=0.2 f1_type=Vowel f1_cut=240 f1_res=0.6 amp_s=0.9 amp_r=200 l1_rate=0.35 l1_shape=Triangle mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.38" + wide + hall);
    add("Soft Sine Lead", "Lead", "a1_wave=Sine a2_wave=Triangle a2_lvl=0.35 a2_oct=1 f1_cut=6000 amp_a=12 amp_s=0.9 amp_r=300 l1_rate=5 l1_fade=900 mm1_src=LFO_1 mm1_dst=Pitch mm1_amt=0.05 mm2_src=Mod_Wheel mm2_dst=Pitch mm2_amt=0.07" + hall);
    add("Detuned Acid", "Lead", "mode=Mono a1_uni=2 a1_det=0.25 f1_type=Ladder f1_cut=700 f1_res=0.7 f1_env=0.65 f1_drive=0.35 m1_d=180 m1_s=0 amp_s=0.8 amp_r=60 porta=70 portamode=Legato dist_on=1 dist_drive=0.3 dist_mix=0.3" + echo);
    add("Bright Pluck Lead", "Lead", "a1_uni=5 a1_det=0.3 f1_cut=1500 f1_env=0.55 f1_res=0.2 m1_d=360 m1_s=0.15 amp_d=900 amp_s=0.35 amp_r=300 mm1_src=Velocity mm1_dst=Cutoff_1 mm1_amt=0.3" + echo + hall);
    add("Trance Gate Lead", "Lead", "a1_uni=7 a1_det=0.5 a2_lvl=0.6 a2_uni=7 a2_det=0.5 a2_wave=Pulse f1_cut=6500 amp_s=1 l1_shape=Square l1_sync=1/16 mm1_src=LFO_1 mm1_dst=Amp mm1_amt=-0.5" + hall + echo);
    add("Grimes Glitter", "Lead", "a1_uni=6 a1_det=0.45 a2_wave=Pulse a2_lvl=0.5 a2_pw=0.3 a2_oct=1 f1_cut=10000 f1_res=0.25 amp_s=0.9 amp_r=260 ph_on=1 ph_mix=0.4 ph_rate=0.25" + wide + echo + hall);

    // ------------------------------------------------------------ Pluck
    add("Sylenth Pluck", "Pluck", "a1_uni=3 a1_det=0.15 a2_lvl=0.6 a2_oct=1 a2_uni=2 f1_cut=900 f1_env=0.6 f1_res=0.25 m1_a=0 m1_d=240 m1_s=0 amp_d=380 amp_s=0 amp_r=260" + echo + hall);
    add("Pizzicato Saw", "Pluck", "a1_uni=2 a1_det=0.1 f1_cut=500 f1_env=0.75 m1_d=150 m1_s=0 amp_d=260 amp_s=0 amp_r=120" + room);
    add("Marimba Tick", "Pluck", "a1_wave=Sine a2_wave=Sine a2_lvl=0.35 a2_oct=2 pa_xmode=FM pa_xamt=0.25 f1_cut=9000 amp_d=520 amp_s=0 amp_r=300 mm1_src=Mod_Env_1 mm1_dst=XMod_A mm1_amt=0.6 m1_a=0 m1_d=120 m1_s=0" + hall);
    add("Kalimba Dream", "Pluck", "a1_wave=Triangle a2_wave=Sine a2_lvl=0.3 a2_oct=2 pa_xmode=Ring pa_xamt=0.15 f1_cut=7500 amp_d=700 amp_s=0 amp_r=500" + echo + hall);
    add("Harp Gliss", "Pluck", "a1_wave=Triangle a1_uni=2 a1_det=0.08 a2_wave=Saw a2_lvl=0.3 a2_oct=1 f1_cut=3800 f1_env=0.4 m1_d=600 m1_s=0 amp_d=1400 amp_s=0 amp_r=700" + hall);
    add("Neon Pluck", "Pluck", "a1_uni=5 a1_det=0.4 a2_wave=Pulse a2_lvl=0.5 a2_oct=1 f1_type=LP24 f1_cut=1400 f1_env=0.7 f1_res=0.3 m1_d=300 m1_s=0 amp_d=420 amp_s=0.1 amp_r=300" + wide + echo);
    add("Koto Snap", "Pluck", "a1_wave=Pulse a1_pw=0.2 a1_uni=2 a1_det=0.08 f1_type=BP12 f1_cut=1800 f1_res=0.5 f1_env=0.5 m1_d=180 m1_s=0 amp_d=500 amp_s=0 amp_r=260" + room);
    add("Chime Pluck", "Pluck", "a1_wave=Sine a2_wave=Sine a2_lvl=0.45 a2_oct=1 a2_semi=7 f1_cut=12000 amp_d=1500 amp_s=0 amp_r=1200 amp_vel=0.8" + echo + hall);

    // ------------------------------------------------------------ Pad
    add("Warm Analog Pad", "Pad", "a1_uni=4 a1_det=0.3 a2_lvl=0.7 a2_uni=4 a2_det=0.3 a2_wave=Pulse a2_pw=0.45 f1_cut=2200 f1_res=0.12 amp_a=700 amp_s=1 amp_r=1400 l1_rate=0.25 mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.12" + wide + hall);
    add("Glass Choir", "Pad", "a1_uni=5 a1_det=0.3 f1_type=Vowel f1_cut=180 f1_res=0.5 amp_a=900 amp_s=1 amp_r=1800 l1_rate=0.18 mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.3" + wide + hall + " rv_size=0.85");
    add("Slow Strings", "Pad", "a1_uni=6 a1_det=0.28 a1_spread=1 a2_lvl=0.6 a2_uni=6 a2_det=0.3 a2_oct=0 f1_cut=3500 f1_res=0.05 amp_a=500 amp_d=800 amp_s=0.9 amp_r=900" + wide + hall);
    add("Evolving Pad", "Pad", "a1_uni=4 a1_det=0.4 a2_wave=Triangle a2_lvl=0.7 a2_oct=1 f1_cut=1800 f1_res=0.3 amp_a=1500 amp_s=1 amp_r=2500 l1_rate=0.12 l2_rate=0.07 l2_shape=Smooth_Random mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.25 mm2_src=LFO_2 mm2_dst=Pulse_Width mm2_amt=0.6 a1_wave=Pulse" + wide + hall + " rv_size=0.9");
    add("Dream Haze", "Pad", "a1_uni=8 a1_det=0.7 a1_spread=1 a2_wave=Sine a2_lvl=0.5 a2_oct=-1 f1_type=LP12 f1_cut=1500 amp_a=1800 amp_s=1 amp_r=3000 ph_on=1 ph_mix=0.5 ph_rate=0.12" + hall + " rv_size=0.95 rv_mix=0.4");
    add("Oxis Air", "Pad", "a1_wave=Triangle a1_uni=3 a1_det=0.3 a2_wave=Noise a2_lvl=0.08 f1_type=HP12 f1_cut=200 f1_res=0.1 amp_a=1000 amp_s=1 amp_r=2200 eq_on=1 eq_high=4" + wide + hall + " rv_size=0.9 rv_mix=0.4");
    add("Pulse Width Pad", "Pad", "a1_wave=Pulse a1_uni=3 a1_det=0.2 a2_wave=Pulse a2_lvl=0.8 a2_uni=3 a2_det=0.2 f1_cut=3000 amp_a=350 amp_s=1 amp_r=900 l1_rate=0.4 mm1_src=LFO_1 mm1_dst=Pulse_Width mm1_amt=0.5" + wide + hall);
    add("Frozen Lake", "Pad", "a1_wave=Sine a1_uni=3 a1_det=0.1 a2_wave=Sine a2_oct=1 a2_semi=7 a2_lvl=0.5 a2_uni=3 f1_cut=9000 amp_a=1400 amp_s=1 amp_r=3500 ch_on=1 ch_mode=Chorus_II ch_mix=0.4" + hall + " rv_size=1 rv_mix=0.45");
    add("Brass Swell", "Pad", "a1_uni=4 a1_det=0.15 a2_lvl=0.8 a2_uni=4 a2_det=0.18 f1_type=LP24 f1_cut=500 f1_env=0.45 f1_res=0.2 m1_a=600 m1_d=700 m1_s=0.7 amp_a=250 amp_s=0.9 amp_r=500" + hall);
    add("Choir Of One", "Pad", "a1_wave=Triangle a1_uni=3 a2_lvl=0.5 a2_uni=3 f1_type=Vowel f1_cut=420 f1_res=0.55 amp_a=300 amp_s=1 amp_r=900 l1_rate=5 l1_fade=1500 mm1_src=LFO_1 mm1_dst=Pitch mm1_amt=0.04" + wide + hall);

    // ------------------------------------------------------------ Bass
    add("Sub Sine", "Bass", "mode=Mono a1_wave=Sine a1_oct=-1 f1_cut=4000 amp_a=4 amp_s=1 amp_r=120 porta=30");
    add("Moog Style Bass", "Bass", "mode=Mono a1_wave=Saw a1_oct=-1 a2_wave=Pulse a2_lvl=0.6 a2_oct=-1 a2_fine=4 f1_type=Ladder f1_cut=260 f1_res=0.35 f1_env=0.6 f1_drive=0.2 m1_d=250 m1_s=0.1 amp_s=0.9 amp_r=100 porta=35 portamode=Legato" + sat);
    add("Reese", "Bass", "mode=Mono a1_wave=Saw a1_oct=-1 a1_uni=2 a1_det=0.3 a2_wave=Saw a2_lvl=0.8 a2_oct=-1 a2_uni=2 a2_det=0.3 a2_fine=9 f1_type=LP24 f1_cut=700 f1_res=0.15 amp_s=1 amp_r=150 l1_rate=0.3 mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.2 ph_on=1 ph_mix=0.3 dist_on=1 dist_type=Soft dist_drive=0.4 dist_mix=0.5");
    add("Pluck Bass", "Bass", "mode=Mono a1_wave=Pulse a1_pw=0.35 a1_oct=-1 f1_cut=300 f1_env=0.7 f1_res=0.3 m1_d=140 m1_s=0 amp_d=300 amp_s=0.3 amp_r=80");
    add("Wobble", "Bass", "mode=Mono a1_wave=Saw a1_oct=-1 a1_uni=2 a1_det=0.2 a2_wave=Pulse a2_lvl=0.6 a2_oct=-1 f1_type=LP24 f1_cut=500 f1_res=0.5 l1_shape=Triangle l1_sync=1/8 mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.75 amp_s=1 amp_r=100 dist_on=1 dist_type=Hard dist_drive=0.4 dist_mix=0.4");
    add("808 Glide", "Bass", "mode=Mono a1_wave=Sine a1_oct=-1 amp_d=1500 amp_s=0.6 amp_r=250 porta=90 portamode=Legato dist_on=1 dist_type=Tube dist_drive=0.35 dist_mix=0.5 m1_a=0 m1_d=60 m1_s=0 mm1_src=Mod_Env_1 mm1_dst=Pitch mm1_amt=0.2");
    add("Fat Square Bass", "Bass", "mode=Mono a1_wave=Pulse a1_oct=-1 a1_pw=0.5 a2_wave=Saw a2_lvl=0.5 a2_oct=-2 f1_cut=900 f1_res=0.2 f1_env=0.3 m1_d=300 m1_s=0.4 amp_s=1 amp_r=100");
    add("Dream Sub", "Bass", "a1_wave=Triangle a1_oct=-1 a2_wave=Sine a2_oct=-2 a2_lvl=0.7 f1_cut=1200 amp_a=6 amp_s=1 amp_r=250" + room);

    // ------------------------------------------------------------ Keys
    add("Electric Piano", "Keys", "a1_wave=Sine a2_wave=Sine a2_oct=2 a2_lvl=0.3 pa_xmode=FM pa_xamt=0.12 f1_cut=7000 amp_d=2200 amp_s=0.1 amp_r=350 amp_vel=0.9 mm1_src=Velocity mm1_dst=XMod_A mm1_amt=0.35 ch_on=1 ch_mode=Chorus_I ch_mix=0.4" + room);
    add("Organ", "Keys", "a1_wave=Sine a2_wave=Sine a2_oct=1 a2_lvl=0.8 b1_lvl=0.6 b1_wave=Sine b1_semi=7 b1_oct=1 pb_vol=1 b2_lvl=0.4 b2_wave=Sine b2_oct=2 f1_cut=12000 amp_a=4 amp_s=1 amp_r=60 ch_on=1 ch_mode=Chorus_II ch_mix=0.5" + room);
    add("Clav", "Keys", "a1_wave=Pulse a1_pw=0.25 a2_wave=Pulse a2_lvl=0.5 a2_pw=0.4 f1_type=BP12 f1_cut=2200 f1_res=0.4 f1_env=0.6 m1_d=120 m1_s=0 amp_d=450 amp_s=0 amp_r=100 amp_vel=0.9 ph_on=1 ph_mix=0.2");
    add("Juno Keys", "Keys", "a1_wave=Pulse a1_pw=0.5 a1_uni=1 a2_wave=Saw a2_lvl=0.5 a2_semi=0 a2_fine=3 f1_cut=3200 f1_res=0.1 f1_env=0.15 m1_d=500 m1_s=0.4 amp_a=5 amp_s=0.85 amp_r=350 ch_on=1 ch_mode=Chorus_I ch_mix=0.5" + room);
    add("Vibes", "Keys", "a1_wave=Sine a2_wave=Sine a2_lvl=0.2 a2_oct=3 amp_d=3000 amp_s=0 amp_r=800 l1_rate=5.5 mm1_src=LFO_1 mm1_dst=Amp mm1_amt=0.25" + hall);
    add("Bell Keys", "Keys", "a1_wave=Sine a2_wave=Sine a2_lvl=0.6 a2_oct=1 a2_semi=7 a2_fine=14 pa_xmode=FM pa_xamt=0.3 amp_d=3500 amp_s=0 amp_r=1800 f1_cut=14000" + echo + hall);

    // ------------------------------------------------------------ Arp / Sequence
    add("Trance Arp", "Arp", "arp_on=1 arp_mode=Up arp_oct=2 arp_rate=1/16 arp_gate=0.55 a1_uni=3 a1_det=0.2 f1_cut=3500 f1_res=0.25 f1_env=0.35 m1_d=180 m1_s=0 amp_d=250 amp_s=0.4 amp_r=120" + echo + hall);
    add("Purity Arp", "Arp", "arp_on=1 arp_mode=Up/Down arp_oct=2 arp_rate=1/8T arp_gate=0.7 a1_wave=Triangle a2_wave=Sine a2_lvl=0.5 a2_oct=1 f1_cut=9000 amp_d=420 amp_s=0.2 amp_r=400" + echo + hall);
    add("Pulse Sequence", "Arp", "arp_on=1 arp_mode=As_Played arp_oct=1 arp_rate=1/16 arp_gate=0.45 a1_wave=Pulse a1_pw=0.3 f1_cut=1600 f1_env=0.5 f1_res=0.4 m1_d=130 m1_s=0 amp_d=200 amp_s=0 amp_r=100 st4_tr=12 st8_tr=7 st12_tr=12 st16_tr=-5 st3_on=0 st11_on=0" + echo);
    add("Chord Stabs", "Arp", "arp_on=1 arp_mode=Chord arp_oct=1 arp_rate=1/8. arp_gate=0.3 a1_uni=4 a1_det=0.3 a2_lvl=0.6 a2_wave=Pulse f1_cut=2500 f1_env=0.4 m1_d=200 m1_s=0 amp_d=300 amp_s=0 amp_r=150" + wide + hall);
    add("Cascade", "Arp", "arp_on=1 arp_mode=Down arp_oct=3 arp_rate=1/16 arp_gate=0.8 a1_wave=Sine a2_wave=Triangle a2_lvl=0.5 a2_oct=1 amp_d=500 amp_s=0.2 amp_r=700 st1_vel=1 st5_vel=0.85 st9_vel=0.7 st13_vel=0.55" + echo + hall + " rv_size=0.8");
    add("Converge", "Arp", "arp_on=1 arp_mode=Converge arp_oct=2 arp_rate=1/16 arp_gate=0.5 a1_uni=2 a1_det=0.2 f1_cut=4000 amp_d=250 amp_s=0.1 amp_r=150" + echo);
    add("Swing Pluck Arp", "Arp", "arp_on=1 arp_mode=Up arp_oct=2 arp_rate=1/8 arp_swing=0.45 arp_gate=0.5 a1_wave=Pulse a1_pw=0.4 f1_cut=1200 f1_env=0.55 m1_d=180 m1_s=0 amp_d=300 amp_s=0 amp_r=150 arp_hum=0.25" + echo + room);
    add("Random Sparkle", "Arp", "arp_on=1 arp_mode=Random arp_oct=3 arp_rate=1/16 arp_gate=0.4 a1_wave=Sine a2_wave=Sine a2_lvl=0.4 a2_oct=1 pa_xmode=FM pa_xamt=0.15 amp_d=600 amp_s=0 amp_r=800 arp_hum=0.4" + echo + hall);

    // ------------------------------------------------------------ FX / Texture
    add("Noise Sweep", "FX", "a1_wave=Noise a1_lvl=0.8 f1_type=BP24 f1_cut=300 f1_res=0.5 f1_env=0.9 m1_a=3000 m1_d=1000 m1_s=0.6 amp_a=2500 amp_s=1 amp_r=1500" + hall);
    add("Laser Zap", "FX", "mode=Mono a1_wave=Saw a1_semi=12 a1_oct=1 f1_cut=8000 amp_d=250 amp_s=0 amp_r=100 m1_a=0 m1_d=180 m1_s=0 mm1_src=Mod_Env_1 mm1_dst=Pitch mm1_amt=0.7" + echo);
    add("Ring Mod Metal", "FX", "a1_wave=Saw a2_wave=Sine a2_lvl=0.4 a2_oct=0 a2_semi=5 a2_fine=33 pa_xmode=Ring pa_xamt=0.9 f1_cut=8000 amp_d=900 amp_s=0.3 amp_r=700" + echo + hall);
    add("Wind Drift", "FX", "a1_wave=Noise a1_lvl=0.7 f1_type=BP12 f1_cut=900 f1_res=0.6 amp_a=1800 amp_s=1 amp_r=2200 l1_rate=0.1 l1_shape=Smooth_Random mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.45" + wide + hall + " rv_size=0.9");
    add("Alien Chirp", "FX", "a1_wave=Sine a2_wave=Sine a2_lvl=0.7 a2_oct=2 pa_xmode=FM pa_xamt=0.7 amp_d=300 amp_s=0.2 amp_r=300 l1_shape=Sample&Hold l1_rate=11 mm1_src=LFO_1 mm1_dst=XMod_A mm1_amt=0.5" + echo + hall);
    add("Distant Radio", "FX", "a1_uni=3 a1_det=0.5 f1_type=BP12 f1_cut=1600 f1_res=0.4 amp_a=200 amp_s=1 amp_r=800 dist_on=1 dist_type=Crush dist_drive=0.5 dist_mix=0.6 l1_rate=0.3 mm1_src=LFO_1 mm1_dst=Cutoff_1 mm1_amt=0.3" + room);

    // extra signature sounds
    add("Oxis Bell Pad", "Pad", "a1_wave=Sine a2_wave=Sine a2_lvl=0.5 a2_oct=1 a2_semi=7 a2_fine=6 pa_xmode=FM pa_xamt=0.1 f1_cut=9000 amp_a=250 amp_d=2500 amp_s=0.4 amp_r=2800 amp_vel=0.6" + wide + hall + " rv_size=0.85");
    add("Samia Warm Lead", "Lead", "a1_wave=Pulse a1_pw=0.42 a1_uni=2 a1_det=0.1 a2_wave=Triangle a2_lvl=0.5 f1_cut=3200 f1_res=0.1 amp_a=8 amp_s=0.85 amp_r=350 l1_rate=5 l1_fade=800 mm1_src=LFO_1 mm1_dst=Pitch mm1_amt=0.04 ch_on=1 ch_mode=Chorus_I ch_mix=0.3" + room + hall);
    add("Burial Choir Stab", "Pad", "a1_uni=5 a1_det=0.3 f1_type=Vowel f1_cut=300 f1_res=0.5 a2_wave=Pulse a2_lvl=0.4 a2_oct=-1 amp_a=40 amp_d=900 amp_s=0.5 amp_r=1600 dist_on=1 dist_type=Crush dist_drive=0.2 dist_mix=0.25" + hall + " rv_size=0.9 rv_mix=0.4");
    return v;
}

void applyToken(const std::string& tok, std::vector<float>& vals)
{
    const auto eq = tok.find('=');
    if (eq == std::string::npos) return;
    const std::string id = tok.substr(0, eq), val = tok.substr(eq + 1);
    const int idx = paramIndex(id);
    if (idx < 0) { std::fprintf(stderr, "preset: unknown parameter '%s'\n", id.c_str()); return; }
    const auto& d = paramDefs()[(size_t) idx];
    char* endp = nullptr;
    const float num = std::strtof(val.c_str(), &endp);
    float out;
    if (endp && *endp == '\0' && !val.empty()) out = num;
    else
    {
        std::string key = lower(val);
        std::replace(key.begin(), key.end(), '_', ' ');
        int found = -1;
        for (size_t i = 0; i < d.choices.size(); ++i) if (lower(d.choices[i]) == key) found = (int) i;
        if (found < 0) { std::fprintf(stderr, "preset: bad value '%s' for '%s'\n", val.c_str(), id.c_str()); return; }
        out = (float) found;
    }
    vals[(size_t) idx] = std::min(d.hi, std::max(d.lo, out));
}
} // namespace

std::vector<float> parseSpec(const std::string& spec, std::vector<float> base)
{
    std::istringstream ss(spec);
    std::string tok;
    while (ss >> tok) applyToken(tok, base);
    return base;
}

const std::vector<Preset>& presets() { static const std::vector<Preset> p = build(); return p; }

std::vector<float> presetValues(const Preset& p) { return parseSpec(p.spec, defaultValues()); }

std::vector<std::string> presetCategories()
{
    std::vector<std::string> c;
    for (auto& p : presets()) if (std::find(c.begin(), c.end(), p.category) == c.end()) c.push_back(p.category);
    return c;
}
} // namespace va
