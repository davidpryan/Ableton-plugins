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
    std::printf("%s\n", fails ? "FAILED" : "ALL OK"); return fails;
}
