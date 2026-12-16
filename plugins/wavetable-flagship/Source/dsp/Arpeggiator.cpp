#include "Arpeggiator.h"

namespace tessera
{

void Arpeggiator::prepare (double sampleRate) { sr = sampleRate; reset(); }

void Arpeggiator::reset()
{
    numHeld = 0; numPlaying = 0; stepIndex = 0; samplesToNextStep = 0.0; samplesToNoteOff = -1.0; stepCounter = 0;
    physicallyDown.fill (false);
    currentStep = -1;
}

void Arpeggiator::noteOnHeld (int note, int vel)
{
    for (int i = 0; i < numHeld; ++i)
        if (held[(size_t) i].note == note) { held[(size_t) i].vel = vel; return; }
    if (numHeld < (int) held.size())
        held[(size_t) numHeld++] = { note, vel, orderCounter++ };
}

void Arpeggiator::noteOffHeld (int note)
{
    for (int i = 0; i < numHeld; ++i)
        if (held[(size_t) i].note == note)
        {
            for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
            --numHeld;
            return;
        }
}

int Arpeggiator::buildSequence (const Settings& s, std::array<int, 128>& seq, std::array<int, 128>& vel)
{
    if (numHeld == 0) return 0;
    std::array<Held, 64> sorted = held;
    const bool asPlayed = s.mode == ArpMode::AsPlayed;
    std::sort (sorted.begin(), sorted.begin() + numHeld, [asPlayed] (const Held& a, const Held& b)
               { return asPlayed ? a.order < b.order : a.note < b.note; });

    // expand over octaves
    std::array<Held, 128> base {};
    int n = 0;
    for (int o = 0; o < s.octaves; ++o)
        for (int i = 0; i < numHeld && n < 128; ++i)
        {
            const int note = sorted[(size_t) i].note + 12 * o;
            if (note <= 127) base[(size_t) n++] = { note, sorted[(size_t) i].vel, 0 };
        }

    int len = 0;
    auto push = [&] (const Held& h) { if (len < 128) { seq[(size_t) len] = h.note; vel[(size_t) len] = h.vel; ++len; } };
    switch (s.mode)
    {
        case ArpMode::Up: case ArpMode::AsPlayed: case ArpMode::Random: case ArpMode::Chord:
            for (int i = 0; i < n; ++i) push (base[(size_t) i]);
            break;
        case ArpMode::Down:
            for (int i = n - 1; i >= 0; --i) push (base[(size_t) i]);
            break;
        case ArpMode::UpDown:
            for (int i = 0; i < n; ++i) push (base[(size_t) i]);
            for (int i = n - 2; i > 0; --i) push (base[(size_t) i]);
            break;
        case ArpMode::DownUp:
            for (int i = n - 1; i >= 0; --i) push (base[(size_t) i]);
            for (int i = 1; i < n - 1; ++i) push (base[(size_t) i]);
            break;
        case ArpMode::Converge:
            for (int lo = 0, hi = n - 1; lo <= hi; ++lo, --hi)
            {
                push (base[(size_t) lo]);
                if (hi != lo) push (base[(size_t) hi]);
            }
            break;
    }
    return len;
}

void Arpeggiator::releaseCurrent (juce::MidiBuffer& out, int samplePos)
{
    for (int i = 0; i < numPlaying; ++i)
        out.addEvent (juce::MidiMessage::noteOff (1, playing[(size_t) i]), samplePos);
    numPlaying = 0;
}

void Arpeggiator::emitStep (juce::MidiBuffer& out, int samplePos, const Settings& s)
{
    std::array<int, 128> seq {}, vel {};
    const int len = buildSequence (s, seq, vel);
    releaseCurrent (out, samplePos);
    if (len == 0) { currentStep = -1; return; }

    const int patternStep = (int) (stepCounter % juce::jmax (1, s.patternLength));
    auto velocityFor = [&] (int v)
    {
        if (s.velocityMode == 1) return 127;
        if (s.velocityMode == 2) return (patternStep % 4 == 0) ? 127 : 80;
        return v;
    };

    if (s.mode == ArpMode::Chord)
    {
        for (int i = 0; i < len && numPlaying < (int) playing.size(); ++i)
        {
            out.addEvent (juce::MidiMessage::noteOn (1, seq[(size_t) i], (juce::uint8) juce::jlimit (1, 127, velocityFor (vel[(size_t) i]))), samplePos);
            playing[(size_t) numPlaying++] = seq[(size_t) i];
        }
    }
    else
    {
        int i;
        if (s.mode == ArpMode::Random) i = random.nextInt (len);
        else { i = stepIndex % len; stepIndex = (stepIndex + 1) % len; }
        out.addEvent (juce::MidiMessage::noteOn (1, seq[(size_t) i], (juce::uint8) juce::jlimit (1, 127, velocityFor (vel[(size_t) i]))), samplePos);
        playing[(size_t) numPlaying++] = seq[(size_t) i];
    }
    currentStep = patternStep;
    ++stepCounter;
}

void Arpeggiator::process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings& s,
                           double bpm, bool hostPlaying, double ppqAtBlockStart)
{
    out.clear();
    if (! s.enabled)
    {
        if (wasEnabled) { releaseCurrent (out, 0); reset(); }
        wasEnabled = false;
        for (const auto m : in) out.addEvent (m.getMessage(), m.samplePosition);
        return;
    }

    const double stepBeats = syncDivisionInBeats (s.division);
    const double samplesPerStep = juce::jmax (1.0, stepBeats * 60.0 / juce::jmax (20.0, bpm) * sr);

    if (! wasEnabled)
    {
        wasEnabled = true;
        stepIndex = 0;
        samplesToNextStep = 0.0;
        // when the host is playing, align the first step to the grid
        if (hostPlaying)
        {
            const double stepsDone = ppqAtBlockStart / stepBeats;
            samplesToNextStep = (std::ceil (stepsDone) - stepsDone) * samplesPerStep;
            stepCounter = (long long) std::ceil (stepsDone);
        }
    }

    auto it = in.begin();
    for (int pos = 0; pos < numSamples; ++pos)
    {
        // incoming events at this sample
        while (it != in.end() && (*it).samplePosition <= pos)
        {
            const auto msg = (*it).getMessage();
            if (msg.isNoteOn())
            {
                const bool wasEmpty = numHeld == 0;
                if (s.latch && wasEmpty == false)
                {
                    // keep latched notes
                }
                if (s.latch)
                {
                    bool anyDown = false;
                    for (bool b : physicallyDown) anyDown |= b;
                    if (! anyDown) numHeld = 0;    // new chord replaces the latched one
                }
                physicallyDown[(size_t) msg.getNoteNumber()] = true;
                noteOnHeld (msg.getNoteNumber(), msg.getVelocity());
                if (numHeld == 1 && ! hostPlaying) { samplesToNextStep = 0.0; stepIndex = 0; }
            }
            else if (msg.isNoteOff())
            {
                physicallyDown[(size_t) msg.getNoteNumber()] = false;
                if (! s.latch) noteOffHeld (msg.getNoteNumber());
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                numHeld = 0; physicallyDown.fill (false);
                releaseCurrent (out, pos);
                out.addEvent (msg, pos);
            }
            else
                out.addEvent (msg, pos);
            ++it;
        }

        if (samplesToNoteOff >= 0.0)
        {
            samplesToNoteOff -= 1.0;
            if (samplesToNoteOff < 0.0) releaseCurrent (out, pos);
        }

        if (numHeld == 0)
        {
            if (numPlaying > 0) releaseCurrent (out, pos);
            currentStep = -1;
            continue;
        }

        samplesToNextStep -= 1.0;
        if (samplesToNextStep <= 0.0)
        {
            emitStep (out, pos, s);
            // swing delays every second step
            const bool odd = (stepCounter % 2) == 1;
            const double swingOffset = s.swing * samplesPerStep * 0.5;
            const double thisLen = odd ? samplesPerStep + swingOffset : samplesPerStep - swingOffset;
            samplesToNextStep += thisLen;
            samplesToNoteOff = juce::jmax (1.0, s.gate * thisLen * 0.98);
        }
    }
}

} // namespace tessera
