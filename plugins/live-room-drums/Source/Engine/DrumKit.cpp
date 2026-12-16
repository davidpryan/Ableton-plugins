#include "DrumKit.h"

namespace lrd
{
DrumKit::DrumKit()
{
    values = defaultValues();
    poolSize = { 4, 6, 4, 4, 4, 6, 3, 4 };
    for (auto& h : hit) h.store(0.0f);
    for (auto& s : stemPeak) s.store(0.0f);
    for (auto& s : samples) s.store(nullptr);
}

void DrumKit::prepare(double sampleRate, int block)
{
    sr = sampleRate;
    maxBlock = std::max(1, block);
    for (auto& pool : voices)
        for (auto& v : pool) v.prepare((float) sr);
    for (auto& s : src) s.assign((size_t) std::max(maxBlock, 64), 0.0f);
    for (auto& c : ch) c.ohLine.init((int) (0.01 * sr));
    bleedLine.init((int) (0.01 * sr));
    bleedLP.set(4200.0f, (float) sr);
    bleedHP.set(120.0f, (float) sr);
    ohHpL.set(110.0f, 0.6f, (float) sr);
    ohHpR.set(110.0f, 0.6f, (float) sr);
    room.prepare((float) sr);
    smooth = 1.0f - std::exp(-1.0f / (0.015f * (float) sr));
    reset();
    setParams(values.data());
    // jump smoothed values to their targets
    for (auto& c : ch)
    {
        c.closeGain = c.closeTarget; c.panL = c.panLT; c.panR = c.panRT;
        c.ohSend = c.ohTarget; c.roomSend = c.roomTarget; c.bleed = c.bleedTarget; c.mute = c.muteTarget;
    }
    closeMaster = closeMasterT; ohMaster = ohMasterT; roomMaster = roomMasterT; out = outT;
}

void DrumKit::reset()
{
    for (auto& pool : voices)
        for (auto& v : pool) v.prepare((float) sr);
    for (auto& c : ch) { c.ohLine.reset(); c.comp.reset(); }
    bleedLine.reset(); bleedLP.reset(); bleedHP.reset();
    ohHpL.reset(); ohHpR.reset();
    room.reset();
    glue.reset();
    numPending = 0;
    now = 0;
    freePpq = 0;
    peaks.fill(0); peakL = peakR = 0;
}

int DrumKit::activeVoices() const
{
    int n = 0;
    for (const auto& pool : voices)
        for (const auto& v : pool) n += v.isActive() ? 1 : 0;
    return n;
}

void DrumKit::setParams(const float* v)
{
    values.assign(v, v + kNumParams);
    const float fsr = (float) sr;
    bool anySolo = false;
    for (int d = 0; d < kNumDrums; ++d) anySolo |= values[(size_t) drumParam(d, P_SOLO)] > 0.5f;
    const bool audience = values[G_PERSPECTIVE] > 0.5f;
    const float width = values[G_OH_WIDTH] * 0.01f;

    for (int d = 0; d < kNumDrums; ++d)
    {
        auto P = [&](int p) { return values[(size_t) drumParam(d, p)]; };
        auto& c = ch[(size_t) d];
        auto& s = shapes[(size_t) d];
        s.tuneRatio = std::pow(2.0f, P(P_TUNE) / 12.0f);
        s.decay = P(P_DECAY) * 0.01f;
        s.tone = P(P_TONE) * 0.01f;
        s.chr = P(P_CHAR) * 0.01f;

        float pan = P(P_PAN) * 0.01f;
        if (audience) pan = -pan;
        const float a = (pan + 1.0f) * 0.25f * kPiF;
        c.panLT = std::cos(a); c.panRT = std::sin(a);
        c.closeTarget = dbToGain(P(P_LEVEL));
        c.ohTarget = P(P_OH) * 0.01f;
        c.roomTarget = P(P_ROOM) * 0.01f;
        c.bleedTarget = P(P_BLEED) * 0.01f;
        const bool muted = P(P_MUTE) > 0.5f || (anySolo && P(P_SOLO) < 0.5f);
        c.muteTarget = muted ? 0.0f : 1.0f;

        // overhead pair: level and arrival-time difference from the drum's position
        const float x = clampf(pan * width, -1.5f, 1.5f);
        const float ox = clampf(x, -1.0f, 1.0f);
        const float oa = (ox + 1.0f) * 0.25f * kPiF;
        c.ohGainL = std::cos(oa) * 1.2f; c.ohGainR = std::sin(oa) * 1.2f;
        const float base = 0.0026f * fsr;           // ~90 cm further than the close mic
        const float itd = 0.00045f * fsr * std::abs(x);
        c.ohDelL = base + (x > 0 ? itd : 0.0f);
        c.ohDelR = base + (x < 0 ? itd : 0.0f);
        c.roomL = std::cos((pan * 0.5f + 1.0f) * 0.25f * kPiF);
        c.roomR = std::sin((pan * 0.5f + 1.0f) * 0.25f * kPiF);

        // one-knob close-mic compressor: fast for drums, slower for cymbals
        const bool metal = d >= D_HAT;
        c.comp.setAmount(P(P_COMP) * 0.01f, fsr, metal ? 5.0f : 2.0f, metal ? 200.0f : 90.0f, 8.0f, -30.0f);
    }
    closeMasterT = dbToGain(values[G_CLOSE]);
    ohMasterT = dbToGain(values[G_OH]);
    roomMasterT = dbToGain(values[G_ROOM]);
    outT = dbToGain(values[G_OUTPUT]) * 0.6f; // headroom: a full-velocity snare through every mic peaks near -3 dBFS
    bleedMaster = values[G_BLEED] * 0.01f;
    room.set(values[G_ROOM_SIZE] * 0.01f, values[G_ROOM_COMP] * 0.01f, values[G_ROOM_TONE] * 0.01f);
    glue.setAmount(values[G_GLUE] * 0.01f, fsr, 10.0f, 160.0f, 4.0f, -24.0f);
}

float DrumKit::curveVelocity(float v) const
{
    // -100 = soft (more sensitive), +100 = hard (needs more force)
    const float c = values[G_VEL_CURVE] * 0.01f;
    const float e = c >= 0 ? 1.0f + 1.5f * c : 1.0f / (1.0f - 1.5f * c);
    return std::pow(clampf(v, 0.0f, 1.0f), e);
}

void DrumKit::addEvent(int offset, const KitEvent& e)
{
    if (numPending >= kMaxPending) return;
    int64_t t = now + std::max(0, offset);
    if (e.type == KitEvent::NoteOn)
    {
        const float hum = values[G_HUM_TIME];
        if (hum > 0.0f) t += (int64_t) (rng.uni() * hum * 0.001f * (float) sr);
    }
    pending[(size_t) numPending++] = { t, e };
}

void DrumKit::handle(const KitEvent& e)
{
    switch (e.type)
    {
        case KitEvent::NoteOn:
        {
            const int art = artForNote(e.a);
            if (art >= 0 && e.b > 0.0f) trigger(art, e.b);
            break;
        }
        case KitEvent::PolyPressure:
        {
            // aftertouch on a cymbal note grabs (chokes) the cymbal
            const int art = artForNote(e.a);
            if (art >= 0 && e.b > 0.5f)
            {
                const int d = drumOf(art);
                if (d == D_CRASH || d == D_RIDE || d == D_HAT)
                    for (auto& v : voices[(size_t) d]) v.choke(0.07f);
            }
            break;
        }
        case KitEvent::Controller:
            if (e.a == 4 && values[G_HAT_CC] > 0.5f)
            {
                const float open = 1.0f - clampf(e.b, 0.0f, 1.0f); // pedal down (127) = closed
                if (hatCcSeen && hatOpen > 0.3f && open < 0.1f)
                    for (auto& v : voices[D_HAT]) v.choke(0.05f); // foot closes the hats
                hatOpen = open;
                hatCcSeen = true;
            }
            break;
        case KitEvent::AllOff:
            for (auto& pool : voices)
                for (auto& v : pool) v.choke(0.02f);
            break;
    }
}

void DrumKit::trigger(int art, float velIn)
{
    const int d = drumOf(art);
    float vel = velIn;
    const float hv = values[G_HUM_VEL] * 0.01f;
    if (hv > 0.0f) vel = clampf(vel * (1.0f + rng.bi() * 0.18f * hv), 0.01f, 1.0f);
    vel = curveVelocity(vel);

    auto& pool = voices[(size_t) d];
    const int size = poolSize[(size_t) d];

    // a closing hi-hat chokes the ringing one
    if (d == D_HAT && (art == A_HAT_CLOSED || art == A_HAT_PEDAL))
        for (int i = 0; i < size; ++i)
            if (pool[(size_t) i].isActive()) pool[(size_t) i].choke(art == A_HAT_PEDAL ? 0.05f : 0.03f);

    int slot = -1;
    for (int i = 0; i < size; ++i)
        if (!pool[(size_t) i].isActive()) { slot = i; break; }
    if (slot < 0)
    {
        float quietest = 1.0e9f;
        for (int i = 0; i < size; ++i)
        {
            const float l = pool[(size_t) i].loudness();
            if (l < quietest) { quietest = l; slot = i; }
        }
    }
    if (slot < 0) return;

    DrumShape shape = shapes[(size_t) d];
    shape.hatOpen = (d == D_HAT && hatCcSeen && values[G_HAT_CC] > 0.5f) ? hatOpen : -1.0f;
    hitCounter = hitCounter * 1664525u + 1013904223u;
    pool[(size_t) slot].start(art, vel, shape, hitCounter ^ (uint32_t) (art * 7919), samples[(size_t) d].load());
    hit[(size_t) d].store(std::max(0.05f, vel));
}

void DrumKit::scheduleGroove(int n)
{
    const int gi = (int) values[G_GROOVE];
    const auto& list = grooves();
    if (values[G_GROOVE_PLAY] < 0.5f || gi <= 0 || gi >= (int) list.size())
    {
        grooveStep.store(-1);
        return;
    }
    const auto& g = list[(size_t) gi];
    const int steps = g.numSteps();
    if (steps == 0) return;

    double ppq, bpm;
    if (transport.valid)
    {
        if (!transport.playing) { grooveStep.store(-1); return; }
        ppq = transport.ppq; bpm = transport.bpm;
    }
    else
    {
        ppq = freePpq; bpm = 120.0;
        freePpq += (double) n * bpm / 60.0 / sr;
    }
    if (bpm <= 0.0) return;
    const double beatsPerSample = bpm / 60.0 / sr;
    const double end = ppq + (double) n * beatsPerSample;
    const double stepLen = 1.0 / g.stepsPerBeat;
    const double swing = values[G_GROOVE_SWING] * 0.01;
    const float velScale = values[G_GROOVE_VEL] * 0.01f;

    const int64_t k0 = (int64_t) std::floor(ppq / stepLen) - 1, k1 = (int64_t) std::floor(end / stepLen) + 1;
    for (int64_t k = k0; k <= k1; ++k)
    {
        const int s = (int) (((k % steps) + steps) % steps);
        double pos = (double) k * stepLen;
        if (g.stepsPerBeat == 4 && (s & 1)) pos += swing * stepLen / 3.0;
        if (pos < ppq || pos >= end) continue;
        const int offset = (int) ((pos - ppq) / beatsPerSample);
        grooveStep.store(s);
        for (const auto& line : g.lines)
        {
            const float v = grooveVelocity(line.pattern[(size_t) s]);
            if (v > 0.0f) addEvent(offset, { KitEvent::NoteOn, noteForArt(line.art), std::min(1.0f, v * velScale) });
        }
    }
}

void DrumKit::process(float* const* outs, int n, unsigned routedMask)
{
    scheduleGroove(n);

    int pos = 0;
    while (pos < n)
    {
        // apply every event due now, then render up to the next one
        int64_t next = now + (n - pos);
        for (int i = 0; i < numPending;)
        {
            if (pending[(size_t) i].time <= now)
            {
                const KitEvent e = pending[(size_t) i].e;
                pending[(size_t) i] = pending[(size_t) --numPending];
                handle(e);
            }
            else
            {
                next = std::min(next, pending[(size_t) i].time);
                ++i;
            }
        }
        const int len = (int) std::min<int64_t>(std::min<int64_t>(next - now, (int64_t) (n - pos)), 64);
        renderChunk(outs, pos, len, routedMask);
        pos += len;
        now += len;
    }

    for (int k = 0; k < kNumStems; ++k) stemPeak[(size_t) k].store(peaks[(size_t) k]);
    mainPeakL.store(peakL); mainPeakR.store(peakR);
    peaks.fill(0); peakL = peakR = 0;
    roomGr.store(room.gainReductionDb());
    glueGr.store(glue.lastGr);
}

void DrumKit::renderChunk(float* const* outs, int offset, int n, unsigned routedMask)
{
    if (n <= 0) return;
    for (int d = 0; d < kNumDrums; ++d)
    {
        float* s = src[d].data();
        std::fill(s, s + n, 0.0f);
        for (auto& v : voices[(size_t) d]) v.render(s, n);
    }
    static const float bleedWeight[kNumDrums] = { 0.55f, 1.0f, 0.7f, 0.7f, 0.7f, 0.9f, 1.0f, 0.8f };
    const float a = smooth;

    float* mainL = outs[0] + offset;
    float* mainR = outs[1] + offset;
    for (int i = 0; i < n; ++i)
    {
        float stemL[kNumStems] {}, stemR[kNumStems] {};
        float ohL = 0, ohR = 0, rmL = 0, rmR = 0, bleedIn = 0;
        const float bleedOut = bleedLine.read(0.0012f * (float) sr);

        closeMaster += a * (closeMasterT - closeMaster);
        ohMaster += a * (ohMasterT - ohMaster);
        roomMaster += a * (roomMasterT - roomMaster);
        out += a * (outT - out);

        for (int d = 0; d < kNumDrums; ++d)
        {
            auto& c = ch[(size_t) d];
            c.closeGain += a * (c.closeTarget - c.closeGain);
            c.panL += a * (c.panLT - c.panL);
            c.panR += a * (c.panRT - c.panR);
            c.ohSend += a * (c.ohTarget - c.ohSend);
            c.roomSend += a * (c.roomTarget - c.roomSend);
            c.bleed += a * (c.bleedTarget - c.bleed);
            c.mute += a * (c.muteTarget - c.mute);

            const float x = src[d][(size_t) i] * c.mute;
            bleedIn += x * bleedWeight[d];

            // close mic: the drum, compressed, plus what the other drums leak into it
            float close = x;
            if (c.comp.active) close *= c.comp.gainFor(x);
            close += bleedOut * c.bleed * bleedMaster * 0.16f;
            close *= c.closeGain * closeMaster;
            const int st = stemOf(d);
            stemL[st] += close * c.panL;
            stemR[st] += close * c.panR;

            // overheads hear the drum a little later, and later still on the far side
            c.ohLine.push(x * c.ohSend);
            ohL += c.ohLine.read(c.ohDelL) * c.ohGainL;
            ohR += c.ohLine.read(c.ohDelR) * c.ohGainR;

            const float r = x * c.roomSend;
            rmL += r * c.roomL;
            rmR += r * c.roomR;
        }
        const float bl = bleedLP.tick(bleedIn);
        bleedLine.push(bl - bleedHP.tick(bl)); // band-limited: mics far from a drum hear its mids

        ohHpL.tick(ohL); ohHpR.tick(ohR);
        stemL[ST_OVERHEADS] = ohHpL.hp * ohMaster;
        stemR[ST_OVERHEADS] = ohHpR.hp * ohMaster;

        float roomOutL, roomOutR;
        room.process(rmL, rmR, roomOutL, roomOutR);
        stemL[ST_ROOM] = roomOutL * roomMaster * 1.4f;
        stemR[ST_ROOM] = roomOutR * roomMaster * 1.4f;

        float mL = 0, mR = 0;
        for (int k = 0; k < kNumStems; ++k)
        {
            float* pl = outs[2 + 2 * k];
            float* pr = outs[3 + 2 * k];
            const bool routed = (routedMask >> k) & 1u && pl != nullptr && pr != nullptr;
            if (routed)
            {
                pl[offset + i] = stemL[k] * out;
                pr[offset + i] = stemR[k] * out;
            }
            else
            {
                mL += stemL[k];
                mR += stemR[k];
                if (pl != nullptr) pl[offset + i] = 0.0f;
                if (pr != nullptr) pr[offset + i] = 0.0f;
            }
            peaks[(size_t) k] = std::max(peaks[(size_t) k], std::max(std::abs(stemL[k]), std::abs(stemR[k])) * out);
        }
        if (glue.active)
        {
            const float g = glue.gainFor(std::max(std::abs(mL), std::abs(mR)));
            mL *= g; mR *= g;
        }
        mL *= out; mR *= out;
        if (!std::isfinite(mL)) mL = 0;
        if (!std::isfinite(mR)) mR = 0;
        mainL[i] = mL;
        mainR[i] = mR;
        peakL = std::max(peakL, std::abs(mL));
        peakR = std::max(peakR, std::abs(mR));
    }
}
} // namespace lrd
