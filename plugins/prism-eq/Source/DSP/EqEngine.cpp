#include "EqEngine.h"
#include <cstring>

namespace prism
{
// ---------------------------------------------------------------- half-band oversampler
static double bessel0 (double x)
{
    double s = 1.0, t = 1.0;
    for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; }
    return s;
}

void HalfbandOs::prepare (int maxBlock)
{
    double hd[T], sum = 0.0;
    const double beta = 8.0, i0 = bessel0 (beta);
    for (int i = 0; i < T; ++i)
    {
        const int t = i - C;
        double v;
        if (t == 0) v = 0.5;
        else if ((t & 1) == 0) v = 0.0;
        else v = std::sin (kPi * t / 2.0) / (kPi * t);
        const double r = (double) t / C;
        v *= bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0;
        hd[i] = v; sum += v;
    }
    for (int i = 0; i < T; ++i) h[i] = (float) (hd[i] / sum);
    work.assign ((size_t) (2 * maxBlock + 2 * T), 0.0);
    upBuf.assign ((size_t) (maxBlock + 64), 0.f);
    reset();
}
void HalfbandOs::reset()
{
    for (int c = 0; c < 2; ++c) { xh[c].assign (48, 0.f); vh[c].assign (2 * C, 0.0); }
}
void HalfbandOs::up (int ch, const float* in, int n, double* out)
{
    std::vector<float>& hist = xh[ch];
    std::vector<float>& buf = upBuf;
    buf.resize ((size_t) (48 + n));
    std::copy (hist.begin(), hist.end(), buf.begin());
    std::copy (in, in + n, buf.begin() + 48);
    for (int j = 0; j < n; ++j)
    {
        const int idx = 48 + j;
        double acc = 0.0;
        for (int m = 0; m < 48; ++m) acc += 2.0 * h[2 * m] * buf[(size_t) (idx - m)];
        out[2 * j] = acc;
        out[2 * j + 1] = buf[(size_t) (idx - 23)];
    }
    std::copy (buf.end() - 48, buf.end(), hist.begin());
}
void HalfbandOs::down (int ch, const double* in, int n, float* out)
{
    std::vector<double>& hist = vh[ch];
    const int H = 2 * C;
    work.resize ((size_t) (H + 2 * n));
    std::copy (hist.begin(), hist.end(), work.begin());
    std::copy (in, in + 2 * n, work.begin() + H);
    for (int j = 0; j < n; ++j)
    {
        const int pos = H + 2 * j;
        double acc = 0.5 * work[(size_t) (pos - C)];
        for (int m = 0; m < 48; ++m) acc += (double) h[2 * m] * work[(size_t) (pos - 2 * m)];
        out[j] = (float) acc;
    }
    std::copy (work.end() - H, work.end(), hist.begin());
}

// ---------------------------------------------------------------- engine
EqEngine::EqEngine()
{
    for (int i = 0; i < kSlots; ++i) { dynGainUi[i].store (0.f); detUi[i].store (-120.f); }
}

EqEngine::~EqEngine()
{
    {
        std::lock_guard<std::mutex> l (jobMutex);
        quit = true;
    }
    jobCv.notify_all();
    if (worker.joinable()) worker.join();
}

void EqEngine::prepare (double sampleRate, int maxBlockSize)
{
    if (worker.joinable())
    {
        { std::lock_guard<std::mutex> l (jobMutex); quit = true; }
        jobCv.notify_all();
        worker.join();
    }
    quit = false; jobPending = false;
    fs = sampleRate;
    maxBlock = std::max (32, maxBlockSize);
    os.prepare (maxBlock);
    osL.assign ((size_t) maxBlock * 2 + 8, 0.0);
    osR.assign ((size_t) maxBlock * 2 + 8, 0.0);
    tmpD1.assign ((size_t) kChunk * 2 + 8, 0.0);
    tmpD2.assign ((size_t) kChunk * 2 + 8, 0.0);
    inCopyL.assign ((size_t) maxBlock, 0.f);
    inCopyR.assign ((size_t) maxBlock, 0.f);
    scrL.assign ((size_t) maxBlock, 0.f); scrR.assign ((size_t) maxBlock, 0.f);
    conv.prepare (16384);
    workerFft.init (MsConvolver::F);
    stage.prepare (fs);
    w2.prepare (fs);
    delayBuf[0].assign (32768, 0.f); delayBuf[1].assign (32768, 0.f);
    delayPos = 0;
    havePrepared = true;
    worker = std::thread ([this] { workerLoop(); });
    activePhase = -1;
    reset();
    setParams (P);
}

void EqEngine::reset()
{
    for (auto& s : slots) { s = SlotRt(); }
    for (auto& e : effGain) e = 0.f;
    for (auto& e : lastSubmitGain) e = 1e9f;
    os.reset();
    conv.reset();
    stage.reset();
    w2.reset();
    std::fill (delayBuf[0].begin(), delayBuf[0].end(), 0.f);
    std::fill (delayBuf[1].begin(), delayBuf[1].end(), 0.f);
    submittedOnce = false;
    sinceSubmit = 1 << 20;
    fadeIn = 256;
}

void EqEngine::rebuildLatency()
{
    int lat = 0;
    if (P.phase == PhaseNatural) lat = (fs < 90000.0) ? HalfbandOs::latency : 0;
    else if (isLinear (P.phase)) lat = MsConvolver::latency (linearTaps (P.phase));
    if (stageActive) lat += SpectralStage::latency;
    latencyNow = lat;
}

void EqEngine::setParams (const EngineParams& p)
{
    const bool phaseChanged = (p.phase != activePhase);
    P = p;
    if (! havePrepared) return;
    w2.setParams (P.w2);
    bool anySpectral = false;
    for (auto& b : P.bands) if (b.on && b.dyn == DynKind::Spectral) anySpectral = true;
    const bool newStage = anySpectral || P.spacer.on;
    if (newStage && ! stageActive) stage.reset();
    stageActive = newStage;
    if (phaseChanged)
    {
        activePhase = P.phase;
        useOs = (P.phase == PhaseNatural) && fs < 90000.0;
        for (auto& s : slots) s = SlotRt();
        os.reset(); conv.reset();
        submittedOnce = false; sinceSubmit = 1 << 20;
        for (auto& e : lastSubmitGain) e = 1e9f;
        fadeIn = 256;
    }
    rebuildLatency();
    computeAutoGain();
}

void EqEngine::computeAutoGain()
{
    if (! P.autoGain) { autoGainDb = 0.f; return; }
    double acc = 0.0, wsum = 0.0;
    for (int i = 0; i < 48; ++i)
    {
        const double f = 40.0 * std::pow (16000.0 / 40.0, i / 47.0);
        const double w = 1.0 / (1.0 + std::pow (f / 5000.0, 2.0)) / (1.0 + std::pow (80.0 / f, 2.0));
        double db = 0.0;
        for (int b = 0; b < kBands; ++b)
        {
            const auto& bp = P.bands[b];
            if (! bp.on) continue;
            const double g = bp.gainDb * P.scale;
            if (typeHasGain (bp.type) && std::fabs (g) < 0.01) continue;
            db += listMagDb (designBand (bp, g), f, fs, true);
        }
        for (int i2 = 0; i2 < kSmartBands; ++i2) if (std::fabs (P.smartGain[i2]) > 0.01f) { BandParams c = curveSlot (i2); db += listMagDb (designBand (c, P.smartGain[i2]), f, fs, true); }
        for (int i2 = 0; i2 < kMatchBands; ++i2) if (std::fabs (P.matchGain[i2]) > 0.01f) { BandParams c = curveSlot (kSmartBands + i2); db += listMagDb (designBand (c, P.matchGain[i2]), f, fs, true); }
        acc += w * db; wsum += w;
    }
    autoGainDb = (float) std::clamp (-acc / std::max (1e-9, wsum), -24.0, 24.0);
}

BandParams EqEngine::slotParams (int slot) const
{
    return slot < kBands ? P.bands[slot] : curveSlot (slot - kBands);
}

double EqEngine::slotStaticGain (int slot) const
{
    if (slot < kBands) return P.bands[slot].gainDb * P.scale;
    if (slot < kBands + kSmartBands) return P.smartGain[slot - kBands];
    return P.matchGain[slot - kBands - kSmartBands];
}

// ---------------------------------------------------------------- dynamics (shared by all phase modes)
void EqEngine::runDynamics (int start, int len, const float* inL, const float* inR, const float* scL, const float* scR)
{
    for (int s = 0; s < kBands; ++s)
    {
        const BandParams& bp = P.bands[s];
        SlotRt& rt = slots[s];
        if (! bp.on) { effGain[s] = 0.f; continue; }
        const double stat = bp.gainDb * P.scale;
        if (bp.dyn != DynKind::Dynamic) { effGain[s] = (float) stat; continue; }

        const double q = std::clamp ((double) bp.q, 0.5, 6.0);
        if (rt.detF != bp.freq || rt.detQ != q)
        {
            Section sec; sec.f = bp.freq;
            sec.n[0] = 0; sec.n[1] = 1.0 / q; sec.n[2] = 0; sec.d[0] = 1; sec.d[1] = 1.0 / q; sec.d[2] = 1;
            rt.det = toDigital (sec, fs); rt.detF = bp.freq; rt.detQ = q;
        }
        const float* aL = (bp.extSc && scL) ? scL : inL;
        const float* aR = (bp.extSc && scR) ? scR : inR;
        const double ca = std::exp (-1.0 / (std::max (0.05, (double) bp.atk) * 0.001 * fs));
        const double cr = std::exp (-1.0 / (std::max (1.0, (double) bp.rel) * 0.001 * fs));
        double env = rt.env;
        const Biquad& b = rt.det;
        for (int i = start; i < start + len; ++i)
        {
            double x0, x1;
            switch (bp.place)
            {
                case Place::Left: x0 = aL[i]; x1 = 0.0; break;
                case Place::Right: x0 = aR[i]; x1 = 0.0; break;
                case Place::Mid: x0 = 0.5 * (aL[i] + aR[i]); x1 = 0.0; break;
                case Place::Side: x0 = 0.5 * (aL[i] - aR[i]); x1 = 0.0; break;
                default: x0 = aL[i]; x1 = aR[i]; break;
            }
            double y0 = b.b0 * x0 + rt.dz[0][0];
            rt.dz[0][0] = b.b1 * x0 - b.a1 * y0 + rt.dz[0][1];
            rt.dz[0][1] = b.b2 * x0 - b.a2 * y0;
            double a = std::fabs (y0);
            if (bp.place == Place::Stereo)
            {
                double y1 = b.b0 * x1 + rt.dz[1][0];
                rt.dz[1][0] = b.b1 * x1 - b.a1 * y1 + rt.dz[1][1];
                rt.dz[1][1] = b.b2 * x1 - b.a2 * y1;
                a = std::max (a, std::fabs (y1));
            }
            env = a > env ? a + (env - a) * ca : a + (env - a) * cr;
        }
        rt.env = (float) env;
        const float lvl = 20.f * std::log10 (std::max (1e-6f, rt.env));
        if (lvl > -90.f)
        {
            const float k = 1.f - std::exp (-(float) len / (float) (fs * 2.0));
            rt.avgDb += (lvl - rt.avgDb) * k;
        }
        const float thr = bp.autoThr ? rt.avgDb + (bp.thr + 40.f) : bp.thr;
        const float knee = 10.f;
        float amt = std::clamp ((lvl - thr + knee * 0.5f) / knee, 0.f, 1.f);
        amt = amt * amt * (3.f - 2.f * amt);
        if (bp.below) amt = 1.f - amt;
        effGain[s] = (float) (stat + bp.range * P.scale * amt);
        detUi[s].store (lvl, std::memory_order_relaxed);
    }
    for (int s = kBands; s < kSlots; ++s) effGain[s] = (float) slotStaticGain (s);
}

// ---------------------------------------------------------------- IIR path (zero latency / natural)
void EqEngine::designSlot (SlotRt& s, const BandParams& bp, double gainDb, double fsCore)
{
    BandParams t = bp; t.freq = (float) s.sf; t.q = (float) s.sq;
    s.list = designBand (t, gainDb);
    s.ns = s.list.count;
    for (int i = 0; i < s.ns; ++i) s.bq[i] = toDigital (s.list.s[i], fsCore);
}

static inline void runSections (const Biquad* bq, int ns, double (*z)[2], double* x, int m)
{
    for (int j = 0; j < ns; ++j)
    {
        const Biquad& b = bq[j];
        double z1 = z[j][0], z2 = z[j][1];
        for (int i = 0; i < m; ++i)
        {
            const double in = x[i];
            const double out = b.b0 * in + z1;
            z1 = b.b1 * in - b.a1 * out + z2;
            z2 = b.b2 * in - b.a2 * out;
            x[i] = out;
        }
        z[j][0] = z1; z[j][1] = z2;
    }
}

void EqEngine::processIir (float* L, float* R, int n, const float* scL, const float* scR)
{
    const int ov = useOs ? 2 : 1;
    const double fsCore = fs * ov;
    std::vector<double>& dl = osL;
    std::vector<double>& dr = osR;
    if (useOs) { os.up (0, L, n, dl.data()); os.up (1, R, n, dr.data()); }
    else for (int i = 0; i < n; ++i) { dl[(size_t) i] = L[i]; dr[(size_t) i] = R[i]; }

    const double a = 1.0 - std::exp (-(double) kChunk / (fs * 0.012));
    for (int pos = 0; pos < n; pos += kChunk)
    {
        const int len = std::min (kChunk, n - pos);
        runDynamics (pos, len, inCopyL.data(), inCopyR.data(), scL, scR);
        double* cl = dl.data() + pos * ov;
        double* cr = dr.data() + pos * ov;
        const int m = len * ov;

        if (P.solo >= 0 && P.solo < kBands && P.bands[P.solo].on)
        {
            SlotRt& rt = slots[P.solo];
            const BandParams& bp = P.bands[P.solo];
            const double q = std::clamp ((double) bp.q, 0.3, 12.0);
            if (rt.detF != bp.freq || rt.detQ != -q)
            {
                Section sec; sec.f = bp.freq;
                sec.n[0] = 0; sec.n[1] = 1.0 / q; sec.n[2] = 0; sec.d[0] = 1; sec.d[1] = 1.0 / q; sec.d[2] = 1;
                rt.det = toDigital (sec, fsCore); rt.detF = bp.freq; rt.detQ = -q;
            }
            Biquad bqs[1] = { rt.det };
            double (*z0)[2] = reinterpret_cast<double (*)[2]> (rt.z[0]);
            double (*z1)[2] = reinterpret_cast<double (*)[2]> (rt.z[1]);
            runSections (bqs, 1, z0, cl, m);
            runSections (bqs, 1, z1, cr, m);
            continue;
        }

        for (int s = 0; s < kSlots; ++s)
        {
            const BandParams bp = slotParams (s);
            SlotRt& rt = slots[s];
            const bool gainType = typeHasGain (bp.type);
            const double target = gainType ? (double) effGain[s] : 0.0;
            if (! bp.on) { rt.wasActive = false; continue; }
            if (! rt.init)
            {
                rt.sf = bp.freq; rt.sq = bp.q; rt.sg = target; rt.init = true; rt.lastDesignGain = 1e9f; rt.lastF = -1;
            }
            else
            {
                const double lf = std::log2 (rt.sf), tf = std::log2 ((double) bp.freq);
                const double lq = std::log2 (rt.sq), tq = std::log2 (std::max (0.02, (double) bp.q));
                rt.sf = std::exp2 (lf + (tf - lf) * a);
                rt.sq = std::exp2 (lq + (tq - lq) * a);
                rt.sg += (target - rt.sg) * (std::fabs (target - rt.sg) > 0.5 ? 0.35 : a);
                if (std::fabs (lf - tf) < 1e-4) rt.sf = bp.freq;
                if (std::fabs (lq - tq) < 1e-4) rt.sq = bp.q;
                if (std::fabs (target - rt.sg) < 0.002) rt.sg = target;
            }
            const bool idle = gainType && std::fabs (rt.sg) < 0.003 && std::fabs (target) < 0.003;
            if (idle) { rt.wasActive = false; continue; }
            if (! rt.wasActive) { std::memset (rt.z, 0, sizeof (rt.z)); rt.wasActive = true; rt.lastDesignGain = 1e9f; }
            const int key = (int) bp.type * 32 + bp.slope;
            const bool dirty = rt.lastDesignGain == 1e9f || std::fabs (rt.sg - rt.lastDesignGain) > 1e-4
                               || rt.sf != rt.lastF || rt.sq != rt.lastQ || key != rt.lastKey;
            if (dirty)
            {
                if (rt.lastKey != -1 && key != rt.lastKey) std::memset (rt.z, 0, sizeof (rt.z));
                designSlot (rt, bp, rt.sg, fsCore);
                rt.lastDesignGain = (float) rt.sg; rt.lastF = rt.sf; rt.lastQ = rt.sq; rt.lastKey = key;
            }

            double (*z0)[2] = reinterpret_cast<double (*)[2]> (rt.z[0]);
            double (*z1)[2] = reinterpret_cast<double (*)[2]> (rt.z[1]);
            switch (bp.place)
            {
                case Place::Stereo: runSections (rt.bq, rt.ns, z0, cl, m); runSections (rt.bq, rt.ns, z1, cr, m); break;
                case Place::Left:   runSections (rt.bq, rt.ns, z0, cl, m); break;
                case Place::Right:  runSections (rt.bq, rt.ns, z1, cr, m); break;
                case Place::Mid:
                case Place::Side:
                {
                    double* t = tmpD1.data(); double* o = tmpD2.data();
                    const bool mid = bp.place == Place::Mid;
                    for (int i = 0; i < m; ++i) { t[i] = mid ? 0.5 * (cl[i] + cr[i]) : 0.5 * (cl[i] - cr[i]); o[i] = t[i]; }
                    runSections (rt.bq, rt.ns, z0, t, m);
                    for (int i = 0; i < m; ++i)
                    {
                        const double d = t[i] - o[i];
                        cl[i] += d; cr[i] += mid ? d : -d;
                    }
                    break;
                }
            }
        }
    }
    if (useOs) { os.down (0, dl.data(), n, L); os.down (1, dr.data(), n, R); }
    else for (int i = 0; i < n; ++i) { L[i] = (float) dl[(size_t) i]; R[i] = (float) dr[(size_t) i]; }
}

// ---------------------------------------------------------------- linear-phase path
void EqEngine::submitKernelJob()
{
    const int taps = linearTaps (P.phase);
    bool changed = ! submittedOnce;
    for (int s = 0; s < kSlots && ! changed; ++s)
    {
        const BandParams b = slotParams (s);
        const auto& o = lastSubmitSlot[s];
        if (b.on != o.on || b.type != o.type || b.freq != o.freq || b.q != o.q || b.slope != o.slope || b.place != o.place) changed = true;
        else if (b.on && typeHasGain (b.type) && std::fabs (effGain[s] - lastSubmitGain[s]) > 0.04f) changed = true;
    }
    if (! changed) return;
    KernelJob* job = nullptr;
    std::unique_lock<std::mutex> lk (jobMutex, std::defer_lock);
    if (syncKernels) job = &syncJob;
    else { if (! lk.try_lock()) return; job = &pendingJob; }
    for (int s = 0; s < kSlots; ++s)
    {
        job->slots[s] = slotParams (s);
        job->gainDb[s] = effGain[s];
        lastSubmitSlot[s] = job->slots[s];
        lastSubmitGain[s] = effGain[s];
    }
    job->fs = fs; job->taps = taps;
    submittedOnce = true;
    if (syncKernels)
    {
        designer.design (*job, kernelSet);
        const int idx = conv.acquireFree();
        if (idx >= 0) { conv.fillFromSet (idx, kernelSet, workerFft, workerTmp); conv.publish (idx); }
    }
    else { jobPending = true; lk.unlock(); jobCv.notify_one(); }
}

void EqEngine::workerLoop()
{
    KernelDesigner des;
    KernelSet ks;
    FftT<float> wf (MsConvolver::F);
    std::vector<std::complex<float>> wt;
    auto job = std::make_unique<KernelJob>();
    for (;;)
    {
        {
            std::unique_lock<std::mutex> lk (jobMutex);
            jobCv.wait (lk, [this] { return jobPending || quit; });
            if (quit) return;
            *job = pendingJob;
            jobPending = false;
        }
        des.design (*job, ks);
        const int idx = conv.acquireFree();
        if (idx >= 0) { conv.fillFromSet (idx, ks, wf, wt); conv.publish (idx); }
    }
}

void EqEngine::processLinear (float* L, float* R, int n, const float* scL, const float* scR)
{
    for (int pos = 0; pos < n; pos += kChunk)
        runDynamics (pos, std::min (kChunk, n - pos), inCopyL.data(), inCopyR.data(), scL, scR);
    sinceSubmit += n;
    if (sinceSubmit >= 256 || ! submittedOnce) { submitKernelJob(); sinceSubmit = 0; }
    if (P.solo >= 0 && P.solo < kBands && P.bands[P.solo].on)
    {
        // audition through the IIR path (band-pass) with the linear delay preserved
        // feed the band-pass with the input delayed by the convolver latency so the solo stays time-aligned
        // with the reported latency (and toggling solo does not jump in time)
        float* dl = scrL.data(); float* dr = scrR.data();
        const int latC = MsConvolver::latency (linearTaps (P.phase));
        for (int i = 0; i < n; ++i)
        {
            const int rd = (delayPos - (n - i) - latC + 65536) & 32767;
            dl[i] = delayBuf[0][(size_t) rd]; dr[i] = delayBuf[1][(size_t) rd];
        }
        const bool o = useOs; useOs = false;
        const int sp = P.phase; P.phase = PhaseZero;
        processIir (dl, dr, n, scL, scR);
        P.phase = sp; useOs = o;
        std::copy (dl, dl + n, L); std::copy (dr, dr + n, R);
        // keep the convolver running so the latency stays constant
        std::copy (L, L + n, dl); std::copy (R, R + n, dr);
        conv.process (dl, dr, n);
        return;
    }
    conv.process (L, R, n);
}

// ---------------------------------------------------------------- main process
void EqEngine::process (float* L, float* R, int n, const float* scL, const float* scR)
{
    if (! havePrepared) return;
    int done = 0;
    while (done < n)
    {
        const int cnt = std::min (maxBlock, n - done);
        float* l = L + done; float* r = R + done;
        const float* sl = scL ? scL + done : nullptr;
        const float* sr = scR ? scR + done : nullptr;

        for (int i = 0; i < cnt; ++i)
        {
            inCopyL[(size_t) i] = l[i]; inCopyR[(size_t) i] = r[i];
            delayBuf[0][(size_t) delayPos] = l[i]; delayBuf[1][(size_t) delayPos] = r[i];
            delayPos = (delayPos + 1) & 32767;
        }

        if (isLinear (P.phase)) processLinear (l, r, cnt, sl, sr);
        else processIir (l, r, cnt, sl, sr);

        if (stageActive)
        {
            stage.process (l, r, sl, sr, cnt, P.bands, P.spacer, true, P.spacer.on);
        }
        w2.process (l, r, cnt);

        // output gain (+ auto gain), bypass crossfade, fade-in after a mode change
        autoGainSmoothed += (autoGainDb - autoGainSmoothed) * (1.f - std::exp (-(float) cnt / (float) (fs * 0.05)));
        autoGainUi.store (autoGainSmoothed, std::memory_order_relaxed);
        const float target = std::pow (10.f, (P.outDb + autoGainSmoothed) / 20.f);
        const float k = 1.f - std::exp (-1.f / (float) (fs * 0.02));
        const int lat = latencyNow;
        for (int i = 0; i < cnt; ++i)
        {
            outGainLin += (target - outGainLin) * k;
            float wl = l[i] * outGainLin, wr = r[i] * outGainLin;
            if (fadeIn > 0) { const float f = 1.f - fadeIn / 256.f; wl *= f; wr *= f; --fadeIn; }
            // bypass: smooth mix toward the delayed dry signal
            bypassMix += ((P.bypass ? 1.f : 0.f) - bypassMix) * 0.01f;
            if (bypassMix > 0.0005f)
            {
                const int rd = (delayPos - (cnt - i) - lat + 65536) & 32767;
                wl += (delayBuf[0][(size_t) rd] - wl) * bypassMix;
                wr += (delayBuf[1][(size_t) rd] - wr) * bypassMix;
            }
            l[i] = wl; r[i] = wr;
        }
        for (int s = 0; s < kSlots; ++s) dynGainUi[s].store (effGain[s], std::memory_order_relaxed);
        done += cnt;
    }
}
} // namespace prism
