// Standalone DSP checks (no JUCE). Build: g++ -std=c++17 -O2 -ISource Tests/harness.cpp -o rb_harness && ./rb_harness
#include "Dsp.h"
#include <cstdio>
#include <vector>
using namespace rb::dsp;

static EngineParams defaults()
{
    EngineParams p;
    p.mix=100; p.noiseLevel=-40; p.wobWow=25; p.disDrive=20; p.digBits=12; p.spcMix=15; p.magGlue=30; p.magnitude=100;
    p.noiseOn=1; p.noiseDensity=50; p.noiseWidth=70; p.noiseDuckThresh=-24; p.noiseDuckRelease=250; p.wobOn=1; p.wobFlutter=20; p.wobRate=.6f; p.wobFlutterRate=9;
    p.wobDrift=30; p.wobStereo=30; p.disOn=1; p.digOn=1; p.digRate=48000; p.spcOn=1; p.spcSize=50; p.spcDecay=40; p.spcDamp=50; p.spcPreDelay=10; p.magOn=1;
    p.magSat=20; p.magBump=30; p.magDull=20; p.fluxRate=.2f; return p;
}
static EngineParams allOff()
{
    EngineParams p = defaults(); p.noiseLevel=-60; p.wobWow=0; p.wobFlutter=0; p.wobDrift=0; p.disDrive=0; p.disOn=0; p.digOn=0; p.spcMix=0; p.magGlue=0; p.magSat=0; p.magBump=0; p.magDull=0; p.wobOn=0; p.magOn=0; p.spcOn=0; p.noiseOn=0; return p;
}
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { std::printf("FAIL: %s\n", msg); ++fails; } else std::printf("ok:   %s\n", msg); } while (0)

int main()
{
    const double SR = 48000; const int N = (int) (SR*6);
    // 1. noise bed RMS per type (noise only, mix 100, everything else off)
    const char* names[] = { "Vinyl","Rain","Tape","Street","Static","Hum" };
    for (int t = 0; t < 6; ++t)
    {
        Engine e; e.prepare(SR); auto p = allOff(); p.noiseOn=1; p.noiseLevel=0; p.noiseType=(float)t; p.noiseDensity=50; p.noiseWidth=70;
        std::vector<float> L(N,0.f), R(N,0.f); e.process(L.data(), R.data(), nullptr, nullptr, N, p);
        double s=0,pk=0; for (int i=(int)SR;i<N;++i){ s+=L[i]*L[i]; pk=std::max(pk,(double)std::fabs(L[i])); } const double rms=std::sqrt(s/(N-SR));
        std::printf("   noise %-7s rms=%.4f (%.1f dBFS) peak=%.3f -> gain to reach 0.25: %.3f\n", names[t], rms, 20*std::log10(rms+1e-9), pk, 0.25/ (rms/0.25*0.25 + 1e-9) / 1.0);
    }
    // 2. latency: impulse with all modules off must emerge exactly at getLatency() in both wet and dry paths (null test)
    { Engine e; e.prepare(SR); auto p = allOff(); p.mix=100; const int M2=9600; std::vector<float> L(M2), R(M2), ref(M2);
      for (int i=0;i<M2;++i) ref[i]=L[i]=R[i]=0.5f*std::sin(6.2831853f*1000.f*i/(float)SR); e.process(L.data(), R.data(), nullptr, nullptr, M2, p);
      const int lat=e.getLatency(); double err=0; for (int i=4000;i<9000;++i) err=std::max(err,(double)std::fabs(L[i+0]-ref[i-lat]));
      std::printf("   latency %d samples, max null error %.4f\n", lat, err); CHECK(err<0.02, "wet path (all modules off) is a delayed copy of input by reported latency"); }
    { Engine e; e.prepare(SR); auto p = allOff(); p.mix=0; std::vector<float> L(4096,0.f), R(4096,0.f); L[100]=1.f; e.process(L.data(), R.data(), nullptr, nullptr, 4096, p);
      int pk=0; for (int i=0;i<4096;++i) if (std::fabs(L[i])>std::fabs(L[pk])) pk=i; CHECK(pk==100+e.getLatency(), "dry path delayed by reported latency"); }
    // 3. full default chain: finite, bounded, sine in
    { Engine e; e.prepare(SR); auto p = defaults(); std::vector<float> L(N), R(N); for (int i=0;i<N;++i) L[i]=R[i]=0.5f*std::sin(6.2831853f*220.f*i/(float)SR);
      for (int blk=0; blk<N; blk+=479) { int n=std::min(479,N-blk); e.process(L.data()+blk,R.data()+blk,nullptr,nullptr,n,p); }
      bool ok=true; float pk=0; for (int i=0;i<N;++i){ if(!std::isfinite(L[i])||!std::isfinite(R[i])) ok=false; pk=std::max(pk,std::fabs(L[i])); }
      std::printf("   default chain peak %.3f\n", pk); CHECK(ok && pk < 2.f, "default chain finite and bounded (odd block sizes)"); }
    // 4. every extreme: all params max / min don't blow up
    for (int ext = 0; ext < 2; ++ext)
    { Engine e; e.prepare(SR); auto p = defaults(); p.disDrive=100; p.digBits = ext?4:16; p.digRate = ext?1000:48000; p.spcDecay=100; p.spcSize=100; p.spcType=ext?3:1; p.wobWow=100; p.wobFlutter=100; p.wobDrift=100; p.magGlue=100; p.magDropout=100; p.fluxAmount=100; p.noiseLevel=ext?0:-60; p.noiseDuck=100; p.digJitter=100; p.digDither=100;
      p.vhsLullaby=100; p.vhsSleep=100; p.vhsStatic=100; p.vhsCrush=100; p.vhsGlow=100; p.disType = ext?3:2;
      std::vector<float> L(N), R(N); for (int i=0;i<N;++i) L[i]=R[i]=0.9f*std::sin(6.2831853f*110.f*i/(float)SR); e.process(L.data(),R.data(),nullptr,nullptr,N,p);
      bool ok=true; float pk=0; for (int i=0;i<N;++i){ if(!std::isfinite(L[i])||!std::isfinite(R[i])) ok=false; pk=std::max(pk,std::fabs(L[i])); }
      std::printf("   extreme %d peak %.3f\n", ext, pk); CHECK(ok && pk < 8.f, "extreme settings stay finite"); }
    // 5. Types of space: tail decays
    for (int t = 0; t < 4; ++t) { Engine e; e.prepare(SR); auto p = allOff(); p.spcOn=1; p.spcMix=100; p.spcType=(float)t; p.spcDecay=50; std::vector<float> L(N,0.f), R(N,0.f); L[10]=R[10]=1.f;
      e.process(L.data(),R.data(),nullptr,nullptr,N,p); double early=0,late=0; for(int i=0;i<(int)SR;++i) early+=L[i]*L[i]; for(int i=N-(int)SR;i<N;++i) late+=L[i]*L[i];
      std::printf("   space type %d early=%.4f late=%.6f\n", t, early, late); CHECK(early>0.01 && late<early, "space tail present and decaying"); }
    // 6. ducking
    { Engine e; e.prepare(SR); auto p = allOff(); p.noiseOn=1; p.noiseLevel=-10; p.noiseType=4; p.noiseDuck=100; p.noiseDuckThresh=-30; p.noiseDuckRelease=300;
      std::vector<float> L(N,0.f), R(N,0.f); for (int i=0;i<2400;++i) L[(int)SR*2+i]=R[(int)SR*2+i]=0.8f*std::sin(0.05f*i); e.process(L.data(),R.data(),nullptr,nullptr,N,p);
      double before=0,during=0; // dry is delayed by latency, so measure noise energy in 1.9s-2.0s vs 2.01-2.04s
      for(int i=(int)(SR*1.9);i<(int)(SR*1.99);++i) before+=L[i]*L[i];
      for(int i=(int)(SR*2.06);i<(int)(SR*2.09);++i) during+=L[i]*L[i];
      std::printf("   duck before=%.5f during=%.5f\n", before/(0.09*SR), during/(0.03*SR)); CHECK(during/(0.03*SR) < 0.5*before/(0.09*SR) + 0.02, "ducker reduces noise on key hit (loose check)"); }
    // 7. distortion tone must not leak between channels (L sine, R silent -> R stays silent)
    { Engine e; e.prepare(SR); auto p = allOff(); p.disOn=1; p.disDrive=40; p.disTone=60; const int M2=48000; std::vector<float> L(M2), R(M2,0.f);
      for (int i=0;i<M2;++i) L[i]=0.5f*std::sin(6.2831853f*440.f*i/(float)SR); e.process(L.data(), R.data(), nullptr, nullptr, M2, p);
      float pk=0; for (int i=0;i<M2;++i) pk=std::max(pk,std::fabs(R[i])); std::printf("   distort tone L->R leak peak %.6f\n", pk);
      CHECK(pk < 1e-4f, "distortion tone filters are per channel (no L/R crosstalk)"); }

    // ---- 1.1 deck models ----
    auto sine = [&](std::vector<float>& v, float hz, float a) { for (size_t i = 0; i < v.size(); ++i) v[i] = a*std::sin(6.2831853f*hz*(float) i/(float) SR); };
    auto run = [&](const EngineParams& p, std::vector<float>& L, std::vector<float>& R) { Engine e; e.prepare(SR); for (size_t b = 0; b < L.size(); b += 479) { const int n = (int) std::min<size_t>(479, L.size()-b); e.process(L.data()+b, R.data()+b, nullptr, nullptr, n, p); } };
    auto rmsOf = [&](const std::vector<float>& v, size_t a, size_t b) { double s2 = 0; for (size_t i = a; i < b; ++i) s2 += (double) v[i]*v[i]; return std::sqrt(s2/(double)(b-a)); };
    auto tone = [&](const std::vector<float>& v, float hz, size_t a, size_t b) { double re = 0, im = 0; for (size_t i = a; i < b; ++i) { re += v[i]*std::cos(6.2831853*hz*(double) i/SR); im += v[i]*std::sin(6.2831853*hz*(double) i/SR); } return 2.0*std::sqrt(re*re+im*im)/(double)(b-a); };
    const size_t T0 = (size_t) SR, T1 = (size_t) SR*3;
    auto cas = [&]() { auto p = allOff(); p.casOn=1; p.casFormula=0; p.casSpeed=0; p.casDrive=35; p.casBias=50; p.casAzimuth=0; p.casHiss=0; p.casWear=0; p.casPrint=0; return p; };
    auto vin = [&]() { auto p = allOff(); p.vinOn=1; p.vinSpeed=0; p.vinCut=0; p.vinGroove=0; p.vinMonoBass=0; p.vinRumble=0; p.vinWarp=0; p.vinWear=0; return p; };
    const size_t M3 = (size_t) SR*4;
    // cassette: formulation sets treble loss; half speed is darker; azimuth darkens further
    { double hf[3]; for (int f = 0; f < 3; ++f) { auto p = cas(); p.casFormula = (float) f; std::vector<float> L(M3), R(M3); sine(L, 10000.f, 0.2f); R = L; run(p, L, R); hf[f] = tone(L, 10000.f, T0, T1); }
      std::printf("   cassette 10 kHz gain ferric %.3f chrome %.3f metal %.3f\n", hf[0], hf[1], hf[2]);
      CHECK(hf[0] < hf[1] && hf[1] < hf[2], "cassette: ferric darker than chrome darker than metal");
      auto p = cas(); p.casSpeed = 1; std::vector<float> L(M3), R(M3); sine(L, 10000.f, 0.2f); R = L; run(p, L, R); const double half = tone(L, 10000.f, T0, T1);
      p = cas(); p.casAzimuth = 100; std::vector<float> L2(M3), R2(M3); sine(L2, 10000.f, 0.2f); R2 = L2; run(p, L2, R2); const double az = tone(L2, 10000.f, T0, T1);
      std::printf("   half speed %.3f azimuth %.3f\n", half, az); CHECK(half < hf[0]*0.7 && az < hf[0]*0.7, "cassette: half speed and azimuth error both lose treble"); }
    // cassette: azimuth skews R behind L, drive adds harmonics, bias moves the tone
    { auto p = cas(); p.casAzimuth = 100; std::vector<float> L(M3), R(M3); sine(L, 500.f, 0.3f); R = L; run(p, L, R);
      double best = -2; int lag = 0; for (int d = 0; d < 60; ++d) { double c = 0; for (size_t i = T0; i < T1; ++i) c += L[i]*R[i+(size_t)d]; if (c > best) { best = c; lag = d; } }
      std::printf("   azimuth skew %d samples\n", lag); CHECK(lag >= 18 && lag <= 30, "cassette: azimuth delays the right channel by about 0.5 ms"); }
    { double h2[2]; for (int dr = 0; dr < 2; ++dr) { auto p = cas(); p.casDrive = dr ? 90.f : 5.f; std::vector<float> L(M3), R(M3); sine(L, 220.f, 0.6f); R = L; run(p, L, R); h2[dr] = tone(L, 660.f, T0, T1)/tone(L, 220.f, T0, T1); }
      std::printf("   3rd harmonic ratio low drive %.4f high drive %.4f\n", h2[0], h2[1]); CHECK(h2[1] > h2[0]*3.0, "cassette: record level drives tape saturation"); }
    // cassette: hiss level follows knob, silent when 0; print-through echo ~0.36 s later
    { double r[2]; for (int h = 0; h < 2; ++h) { auto p = cas(); p.casHiss = h ? 100.f : 0.f; std::vector<float> L(M3, 0.f), R(M3, 0.f); run(p, L, R); r[h] = rmsOf(L, T0, T1); }
      std::printf("   hiss rms off %.6f full %.6f (%.1f dBFS)\n", r[0], r[1], 20*std::log10(r[1]+1e-12)); CHECK(r[0] < 1e-6 && r[1] > 0.003 && r[1] < 0.05, "cassette: hiss is silent at 0 and sits in a usable range at 100"); }
    { auto p = cas(); p.casPrint = 100; std::vector<float> L(M3, 0.f), R(M3, 0.f); for (int i = 0; i < 2400; ++i) L[(size_t) SR + (size_t) i] = R[(size_t) SR + (size_t) i] = 0.5f*std::sin(0.2f*(float) i); run(p, L, R);
      const size_t echo = (size_t) SR + (size_t)(0.36*SR); const double e1 = rmsOf(L, echo, echo+2400), e0 = rmsOf(L, echo+6000, echo+8400);
      std::printf("   print-through echo rms %.5f vs after %.5f\n", e1, e0); CHECK(e1 > 0.01 && e1 > 8.0*e0, "cassette: print-through echo appears one reel layer later"); }
    // vinyl: mono bass folds the low end of one channel into both, highs stay put
    { auto p = vin(); p.vinMonoBass = 150; std::vector<float> L(M3), R(M3, 0.f), L2(M3), R2(M3, 0.f); sine(L, 50.f, 0.4f); sine(L2, 3000.f, 0.4f); run(p, L, R); run(p, L2, R2);
      const double lo = tone(R, 50.f, T0, T1) / tone(L, 50.f, T0, T1), hi = tone(R2, 3000.f, T0, T1) / tone(L2, 3000.f, T0, T1);
      std::printf("   mono bass: R/L at 50 Hz %.3f, at 3 kHz %.4f\n", lo, hi); CHECK(lo > 0.7 && hi < 0.05, "vinyl: mono bass sums lows, leaves highs stereo"); }
    // vinyl: cutter overload distorts treble (tracing), more with cut/wear; groove position darkens; 0 cut is near transparent
    { double t[3]; const float cut[3] = { 0.f, 35.f, 100.f }; for (int k = 0; k < 3; ++k) { auto p = vin(); p.vinCut = cut[k]; std::vector<float> L(M3), R(M3); sine(L, 6000.f, 0.5f); R = L; run(p, L, R);
        const double f1 = tone(L, 6000.f, T0, T1); t[k] = std::sqrt(std::max(0.0, rmsOf(L, T0, T1)*rmsOf(L, T0, T1)*2.0 - f1*f1)) / f1; }
      std::printf("   6 kHz distortion at cut 0/35/100: %.4f %.4f %.4f\n", t[0], t[1], t[2]); CHECK(t[0] < 0.02 && t[1] > t[0]*3.0 && t[2] > t[1], "vinyl: cut depth raises treble distortion, near-clean at 0"); }
    { double g[3]; const float gr[3] = { 0.f, 50.f, 100.f }; for (int k = 0; k < 3; ++k) { auto p = vin(); p.vinGroove = gr[k]; std::vector<float> L(M3), R(M3); sine(L, 9000.f, 0.2f); R = L; run(p, L, R); g[k] = tone(L, 9000.f, T0, T1); }
      std::printf("   9 kHz gain by groove position %.3f %.3f %.3f\n", g[0], g[1], g[2]); CHECK(g[0] > g[1] && g[1] > g[2] && g[2] < 0.5*g[0], "vinyl: inner groove loses treble"); }
    // vinyl: rumble is low-frequency energy only; 78 is rougher than 33
    { auto p = vin(); p.vinRumble = 100; std::vector<float> L(M3, 0.f), R(M3, 0.f); run(p, L, R); const double r33 = rmsOf(L, T0, T1); p.vinSpeed = 2; std::vector<float> L2(M3, 0.f), R2(M3, 0.f); run(p, L2, R2); const double r78 = rmsOf(L2, T0, T1);
      double lo = 0, all = 0; for (size_t i = T0 + 1; i < T1; ++i) { const double dlt = L[i]-L[i-1]; lo += (double) L[i]*L[i]; all += dlt*dlt; }
      std::printf("   rumble rms 33 %.5f (%.1f dBFS) 78 %.5f, step/level ratio %.3f\n", r33, 20*std::log10(r33+1e-12), r78, std::sqrt(all/lo)); CHECK(r33 > 0.003 && r33 < 0.05 && r78 > r33 && std::sqrt(all/lo) < 0.05, "vinyl: rumble is audible, sub-bass only, rougher at 78"); }
    // vinyl: warp modulates pitch once per revolution (33 1/3 rpm = 0.5556 Hz): measure phase wander of a 1 kHz tone
    { double dev[2]; for (int w = 0; w < 2; ++w) { auto p = vin(); p.vinWarp = w ? 100.f : 0.f; std::vector<float> L(M3), R(M3); sine(L, 1000.f, 0.5f); R = L; run(p, L, R);
        double lo = 1e9, hi = -1e9, prev = 0, off = 0; bool have = false; for (size_t i = T0; i + 480 < M3; i += 480) { double re = 0, im = 0; for (size_t j = 0; j < 480; ++j) { re += L[i+j]*std::cos(6.2831853*1000.0*(double)(i+j)/SR); im += L[i+j]*std::sin(6.2831853*1000.0*(double)(i+j)/SR); } double ph = std::atan2(re, im); if (have) { while (ph + off - prev > 3.14159) off -= 6.28318; while (ph + off - prev < -3.14159) off += 6.28318; } ph += off; prev = ph; have = true; lo = std::min(lo, ph); hi = std::max(hi, ph); }
        dev[w] = hi - lo; }
      std::printf("   warp phase wander off %.3f rad, on %.3f rad\n", dev[0], dev[1]); CHECK(dev[0] < 0.05 && dev[1] > 0.5, "vinyl: warp adds once-per-revolution pitch sway"); }
    // both decks at their extremes stay finite and bounded; switching on mid-stream is click-free (no jump above the signal)
    for (int ext = 0; ext < 2; ++ext)
    { Engine e; e.prepare(SR); auto p = defaults(); p.casOn=1; p.vinOn=1; p.casFormula=(float)(ext?0:2); p.casSpeed=(float)ext; p.casDrive=100; p.casBias=ext?0.f:100.f; p.casAzimuth=100; p.casHiss=100; p.casWear=100; p.casPrint=100;
      p.vinSpeed=(float)(ext?2:0); p.vinCut=100; p.vinGroove=100; p.vinMonoBass=ext?300.f:20.f; p.vinRumble=100; p.vinWarp=100; p.vinWear=100;
      std::vector<float> L(N), R(N); for (int i=0;i<N;++i) L[i]=R[i]=0.9f*std::sin(6.2831853f*110.f*i/(float)SR);
      for (int blk=0; blk<N; blk+=333) { int n=std::min(333,N-blk); e.process(L.data()+blk,R.data()+blk,nullptr,nullptr,n,p); }
      bool ok=true; float pk=0; for (int i=0;i<N;++i){ if(!std::isfinite(L[i])||!std::isfinite(R[i])) ok=false; pk=std::max(pk,std::fabs(L[i])); }
      std::printf("   deck extreme %d peak %.3f\n", ext, pk); CHECK(ok && pk < 8.f, "deck models at extreme settings stay finite"); }
    { Engine e; e.prepare(SR); auto p = allOff(); std::vector<float> L(N), R(N); sine(L, 440.f, 0.5f); R = L; const int half = N/2;
      e.process(L.data(), R.data(), nullptr, nullptr, half, p); p.casOn = 1; p.vinOn = 1; p.vinCut = 50; p.casHiss = 50; e.process(L.data()+half, R.data()+half, nullptr, nullptr, N-half, p);
      float jump = 0; for (int i = half-8; i < half+800; ++i) jump = std::max(jump, std::fabs(L[i+1]-L[i])); std::printf("   engage max step %.4f\n", jump); CHECK(jump < 0.12f, "engaging both decks mid-stream does not click"); }
    // decks off must not change a thing: the 1.0 engine and this one render identically (checked offline against v1.0, see docs/TESTING.md)
    std::printf("%s\n", fails ? "FAILED" : "ALL OK"); return fails;
}
