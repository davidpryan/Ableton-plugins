#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

namespace mist::ui
{
/** Centre display: source waveform + grains (Cloud), waveform + splice markers (Echo), spectrum + resonator lines (Spectral). */
class Visualizer : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit Visualizer (GranularMistAudioProcessor& p) : proc (p)
    {
        setTooltip ("Display: the waveform of the source, live grains as glowing dots, and meters. Drop an audio file here to load it as a sample.");
        for (auto& v : overview) v = 0.0f;
        for (auto& v : spectrum) v = 0.0f;
        iPos = defIndex (ids::position); iSpray = defIndex (ids::spray); iEchoTime = defIndex (ids::echoTime);
        startTimerHz (30);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (isAudio (juce::File (f))) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragOver = false;
        for (auto& f : files)
            if (isAudio (juce::File (f)))
            {
                proc.loadSampleFile (juce::File (f));
                if (auto* src = proc.apvts.getParameter (ids::source)) src->setValueNotifyingHost (src->convertTo0to1 (1.0f));
                break;
            }
        repaint();
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto& eng = proc.getEngine();
        const int mode = juce::roundToInt (proc.apvts.getRawParameterValue (ids::mode)->load());
        const juce::Colour acc = col::modeColour (mode);
        auto full = getLocalBounds().toFloat();
        g.setColour (col::bg0);
        g.fillRoundedRectangle (full, 8.0f);
        juce::ColourGradient bgGrad (acc.withAlpha (0.07f), full.getCentreX(), full.getCentreY(), col::bg0, full.getX(), full.getY(), true);
        g.setGradientFill (bgGrad);
        g.fillRoundedRectangle (full, 8.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (full.reduced (0.5f), 8.0f, 1.0f);

        auto meters = getLocalBounds().removeFromRight (46).reduced (4, 8);
        auto area = getLocalBounds().withTrimmedRight (48).reduced (10, 22).toFloat();

        g.saveState();
        g.reduceClipRegion (getLocalBounds().withTrimmedRight (46));

        const float W = area.getWidth(), H = area.getHeight(), cy = area.getCentreY();
        const bool sampleMode = proc.apvts.getRawParameterValue (ids::source)->load() > 0.5f;

        if (mode == mist::Spectral)
        {
            drawSpectrum (g, area, acc);
            drawSampler (g, area);
        }
        else
        {
            // waveform overview, mirrored around the centre line
            g.setColour (col::panelEdge.withAlpha (0.6f));
            g.drawHorizontalLine ((int) cy, area.getX(), area.getRight());
            juce::Path wave;
            const int nb = mist::overviewBins;
            wave.startNewSubPath (area.getX(), cy);
            for (int i = 0; i < nb; ++i)
                wave.lineTo (area.getX() + W * (float) i / (float) (nb - 1), cy - juce::jlimit (0.0f, 1.0f, overview[(size_t) i]) * H * 0.48f);
            for (int i = nb - 1; i >= 0; --i)
                wave.lineTo (area.getX() + W * (float) i / (float) (nb - 1), cy + juce::jlimit (0.0f, 1.0f, overview[(size_t) i]) * H * 0.48f);
            wave.closeSubPath();
            g.setColour (acc.withAlpha (0.22f));
            g.fillPath (wave);
            g.setColour (acc.withAlpha (0.55f));
            g.strokePath (wave, juce::PathStrokeType (1.0f));
        }

        if (mode == mist::Cloud)
        {
            // position / spray region
            const float pos = proc.getEffectiveValue (iPos), spray = proc.getEffectiveValue (iSpray);
            float centre, halfW;
            if (sampleMode)
            {
                const double len = juce::jmax (0.25, proc.getSampleSeconds());
                centre = pos;
                halfW = juce::jmin (0.5f, (float) (spray * 2.0 / len) * 0.5f);
            }
            else
            {
                centre = 1.0f - pos;                                      // right edge = now
                halfW = spray * 2.0f / (float) mist::liveHistorySeconds * 0.5f;
            }
            auto region = juce::Rectangle<float> (area.getX() + W * (centre - halfW), area.getY(), W * halfW * 2.0f, H)
                              .getIntersection (area);
            g.setColour (col::morph.withAlpha (0.10f));
            g.fillRect (region);
            g.setColour (col::morph.withAlpha (0.6f));
            const float cx = area.getX() + W * juce::jlimit (0.0f, 1.0f, centre);
            g.drawLine (cx, area.getY(), cx, area.getBottom(), 1.2f);
            if (sampleMode)
            {
                const float sx = area.getX() + W * juce::jlimit (0.0f, 1.0f, eng.getScanPosition());
                g.setColour (juce::Colours::white.withAlpha (0.85f));
                g.drawLine (sx, area.getY(), sx, area.getBottom(), 1.5f);
            }

            // 1.1 fragment sequencer: slice boundaries over the source, the playing slice highlighted
            if (proc.apvts.getRawParameterValue (ids::fragOn)->load() > 0.5f)
            {
                const int slices = juce::jlimit (2, 16, juce::roundToInt (proc.apvts.getRawParameterValue (ids::fragSlices)->load()));
                const float range = proc.getEffectiveValue (defIndex (ids::fragRange));
                float x0, span;
                if (sampleMode) { x0 = eng.getScanPosition(); span = range; }
                else            { x0 = 1.0f - pos - range; span = range * 1.0f; }
                const int cur = eng.getFragSlice();
                for (int i = 0; i < slices; ++i)
                {
                    float a = x0 + span * (float) i / (float) slices;
                    if (sampleMode) a -= std::floor (a);
                    const float b = a + span / (float) slices;
                    auto rr = juce::Rectangle<float> (area.getX() + W * a, area.getY(), W * (b - a), H).getIntersection (area);
                    if (i == cur)
                    {
                        g.setColour (col::morph.withAlpha (eng.getFragStepOn() ? 0.30f : 0.12f));
                        g.fillRect (rr);
                    }
                    g.setColour (col::morph.withAlpha (0.45f));
                    if (rr.getWidth() > 0) g.drawVerticalLine ((int) rr.getX(), area.getY(), area.getBottom());
                }
                // step lights along the bottom
                const int steps = juce::jlimit (2, 16, juce::roundToInt (proc.apvts.getRawParameterValue (ids::fragSteps)->load()));
                const int step = eng.getFragStep();
                const float d = juce::jmin (10.0f, W / (float) steps * 0.5f);
                for (int i = 0; i < steps; ++i)
                {
                    const float sx = area.getX() + W * ((float) i + 0.5f) / (float) steps;
                    g.setColour (i == step ? (eng.getFragStepOn() ? col::morph : col::textDim) : col::panelEdge);
                    g.fillEllipse (sx - d * 0.35f, area.getBottom() + 6.0f, d * 0.7f, d * 0.7f);
                }
            }

            // grains
            const int n = nGrains;
            for (int i = 0; i < n; ++i)
            {
                const auto& gr = grains[(size_t) i];
                const float gx = area.getX() + W * juce::jlimit (0.0f, 1.0f, gr.pos);
                const float gy = cy - juce::jlimit (-1.0f, 1.0f, gr.pan) * H * 0.42f;
                const float rad = 2.0f + juce::jlimit (0.0f, 1.0f, gr.amp) * 7.0f;
                const juce::Colour tint = gr.reverse ? juce::Colour (0xffff7ab8) : juce::Colour (0xffbff4ff);
                g.setColour (tint.withAlpha (0.10f));
                g.fillEllipse (gx - rad * 2.2f, gy - rad * 2.2f, rad * 4.4f, rad * 4.4f);
                g.setColour (tint.withAlpha (0.28f));
                g.fillEllipse (gx - rad * 1.3f, gy - rad * 1.3f, rad * 2.6f, rad * 2.6f);
                g.setColour (tint.withAlpha (0.95f));
                g.fillEllipse (gx - rad * 0.55f, gy - rad * 0.55f, rad * 1.1f, rad * 1.1f);
            }
        }
        else if (mode == mist::Echo)
        {
            // splice markers going back in time from "now" on the right edge
            const float spliceMs = proc.getEffectiveValue (defIndex (ids::splice));
            const float timeMs = proc.getEffectiveValue (iEchoTime);
            const float spanMs = (float) mist::liveHistorySeconds * 1000.0f;
            g.setColour (acc.withAlpha (0.20f));
            for (float t = spliceMs; t < spanMs; t += spliceMs)
            {
                const float x = area.getRight() - W * t / spanMs;
                g.drawLine (x, area.getY() + H * 0.12f, x, area.getBottom() - H * 0.12f, 1.0f);
            }
            const float ex = area.getRight() - W * juce::jmin (1.0f, timeMs / spanMs);
            g.setColour (acc.withAlpha (0.9f));
            g.drawLine (ex, area.getY(), ex, area.getBottom(), 2.0f);
            g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
            g.drawText ("ECHO", (int) ex + 4, (int) area.getY(), 50, 14, juce::Justification::centredLeft);
        }

        g.restoreState();

        // headline text
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        juce::String left = mode == mist::Cloud ? (sampleMode ? "CLOUD - SAMPLE" : "CLOUD - LIVE INPUT")
                          : mode == mist::Echo ? "ECHO - LAST 4 SECONDS" : "SPECTRAL";
        g.drawText (left, 14, 4, 260, 16, juce::Justification::centredLeft);
        g.drawText ("Grains: " + juce::String (nGrains), getWidth() - 46 - 100, 4, 96, 16, juce::Justification::centredRight);

        if (mode == mist::Cloud && sampleMode)
        {
            const bool loaded = proc.getEngine().hasSample();
            const int err = proc.getSampleError();
            juce::String msg = proc.isSampleLoading() ? juce::String ("Loading sample...")
                             : err == GranularMistAudioProcessor::SampleMissing    ? "Sample file not found: " + proc.getSamplePath() + "  (press Load Sample to locate it)"
                             : err == GranularMistAudioProcessor::SampleUnreadable ? "Could not read " + proc.getSampleName() + " as audio"
                             : loaded ? proc.getSampleName() : juce::String ("Drop an audio file here or press Load Sample");
            g.setColour (loaded && err == GranularMistAudioProcessor::SampleOk ? col::text : col::warn);
            g.setFont (juce::Font (juce::FontOptions (13.0f)));
            g.drawFittedText (msg, area.toNearestInt().removeFromBottom (18), juce::Justification::centred, 1, 0.8f);
        }

        // meters
        drawMeter (g, meters.removeFromLeft (meters.getWidth() / 2 - 1), inMeter, "IN", acc);
        meters.removeFromLeft (2);
        drawMeter (g, meters, outMeter, "OUT", acc);

        if (dragOver)
        {
            g.setColour (acc.withAlpha (0.25f));
            g.fillRoundedRectangle (full, 8.0f);
            g.setColour (acc);
            g.drawRoundedRectangle (full.reduced (1.5f), 8.0f, 2.0f);
            g.setFont (juce::Font (juce::FontOptions (18.0f, juce::Font::bold)));
            g.drawText ("Drop to load sample", getLocalBounds(), juce::Justification::centred);
        }
    }

private:
    static bool isAudio (const juce::File& f)
    {
        const auto e = f.getFileExtension().toLowerCase();
        return e == ".wav" || e == ".aif" || e == ".aiff" || e == ".flac" || e == ".mp3";
    }

    void drawMeter (juce::Graphics& g, juce::Rectangle<int> r, float level, const char* label, juce::Colour acc)
    {
        auto bar = r.withTrimmedBottom (14).toFloat();
        g.setColour (col::track);
        g.fillRoundedRectangle (bar, 2.0f);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float h = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * bar.getHeight();
        g.setColour (db > -3.0f ? col::hot : acc);
        g.fillRoundedRectangle (bar.withTop (bar.getBottom() - h), 2.0f);
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.drawText (label, r.removeFromBottom (13), juce::Justification::centred);
    }

    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour acc)
    {
        const int nb = mist::spectrumBins;
        juce::Path p;
        p.startNewSubPath (area.getX(), area.getBottom());
        for (int i = 0; i < nb; ++i)
            p.lineTo (area.getX() + area.getWidth() * (float) i / (float) (nb - 1),
                      area.getBottom() - juce::jlimit (0.0f, 1.0f, spectrum[(size_t) i]) * area.getHeight() * 0.95f);
        p.lineTo (area.getRight(), area.getBottom());
        p.closeSubPath();
        juce::ColourGradient gr (acc.withAlpha (0.55f), 0.0f, area.getY(), acc.withAlpha (0.05f), 0.0f, area.getBottom(), false);
        g.setGradientFill (gr);
        g.fillPath (p);
        g.setColour (acc.withAlpha (0.9f));
        g.strokePath (p, juce::PathStrokeType (1.2f));

        // resonator note lines: fundamentals and harmonics of the chord, on a log frequency axis (20 Hz - 20 kHz)
        const float res = proc.getEffectiveValue (defIndex (ids::resonance));
        const int root = juce::roundToInt (proc.apvts.getRawParameterValue (ids::resRoot)->load());
        const int chord = juce::roundToInt (proc.apvts.getRawParameterValue (ids::resChord)->load());
        const float alpha = 0.15f + 0.7f * juce::jlimit (0.0f, 1.0f, res);
        for (int semis : chordIntervals (chord))
        {
            const float f0 = (float) juce::MidiMessage::getMidiNoteInHertz (root + semis);
            for (int h = 1; h <= 12; ++h)
            {
                const float f = f0 * (float) h;
                if (f < 20.0f || f > 20000.0f) continue;
                const float x = area.getX() + area.getWidth() * std::log (f / 20.0f) / std::log (1000.0f);
                g.setColour (col::morph.withAlpha (alpha / (float) h * (h == 1 ? 1.0f : 1.6f)));
                g.drawLine (x, area.getY(), x, area.getBottom(), h == 1 ? 1.6f : 1.0f);
            }
        }
    }

    /** 1.1 spectral sampler strip: fill, loop region and playhead along the top of the display. */
    void drawSampler (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto& eng = proc.getEngine();
        const int state = eng.getSpState();
        const bool play = proc.apvts.getRawParameterValue (ids::spPlay)->load() > 0.5f;
        if (state == mist::SpEmpty && ! play) return;
        auto strip = juce::Rectangle<float> (area.getX() + area.getWidth() * 0.22f, area.getY() - 15.0f, area.getWidth() * 0.40f, 8.0f);
        g.setColour (col::track);
        g.fillRoundedRectangle (strip, 3.0f);
        const float fill = juce::jlimit (0.0f, 1.0f, eng.getSpFill());
        auto filled = strip.withWidth (strip.getWidth() * fill);
        g.setColour ((state == mist::SpCapturing ? col::hot : col::ice).withAlpha (0.35f));
        g.fillRoundedRectangle (filled, 3.0f);
        const float st = proc.getEffectiveValue (defIndex (ids::spStart)), ln = proc.getEffectiveValue (defIndex (ids::spLength));
        const float a = st, b = st + ln * (1.0f - st);
        g.setColour (col::ice.withAlpha (0.8f));
        g.drawRect (juce::Rectangle<float> (filled.getX() + filled.getWidth() * a, strip.getY(), filled.getWidth() * (b - a), strip.getHeight()), 1.0f);
        const float ph = eng.getSpPlayhead();
        if (ph >= 0.0f)
        {
            const float x = filled.getX() + filled.getWidth() * ph;
            g.setColour (juce::Colours::white);
            g.drawLine (x, strip.getY() - 2.0f, x, strip.getBottom() + 2.0f, 1.5f);
        }
        const juce::String label = state == mist::SpCapturing ? "CAPTURING" : state == mist::SpAnalysing ? "ANALYSING FILE"
                                 : state == mist::SpReady ? juce::String (fill * (float) mist::maxSpFrames * (float) (mist::fftSize / 4) / (float) juce::jmax (1.0, proc.getSampleRate()), 1) + " s SAMPLE"
                                 : "NO SPECTRAL SAMPLE";
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.drawText (label, strip.withX (strip.getRight() + 6.0f).withWidth (110.0f).expanded (0, 3).toNearestInt(), juce::Justification::centredLeft);
    }

    void timerCallback() override
    {
        const auto& eng = proc.getEngine();
        eng.copyOverview (overview.data());
        eng.copySpectrum (spectrum.data());
        nGrains = eng.copyGrains (grains.data(), mist::maxGrains);
        inMeter = juce::jmax (eng.getInputPeak(), inMeter * 0.86f);
        outMeter = juce::jmax (eng.getOutputPeak(), outMeter * 0.86f);
        repaint();
    }

    GranularMistAudioProcessor& proc;
    std::array<float, mist::overviewBins> overview;
    std::array<float, mist::spectrumBins> spectrum;
    std::array<mist::GrainViz, mist::maxGrains> grains;
    int nGrains = 0;
    float inMeter = 0.0f, outMeter = 0.0f;
    bool dragOver = false;
    int iPos = 0, iSpray = 0, iEchoTime = 0;
};
}
