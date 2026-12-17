# Gate and De-ess

Gate/expander, de-esser, de-breath and classic spectral denoise in one vocal and dialogue clean-up plug-in (wave 2, product 55). JUCE 8, VST3 and AU (macOS), Windows installer, no samples.

Signal flow: **Denoise > Gate / Expander > De-breath > De-ess**. Each section has its own on switch and gain-reduction meter, so you can use only the part you need.

| Section | What it does |
|---|---|
| Denoise | Classic spectral subtraction (1024-point STFT, 75% overlap). Noise source is **Adaptive** (a per-bin minimum tracker follows the noise floor) or **Learned** (press Learn while only the noise plays, release, and that noise print is used; it is saved with the project). Amount sets the maximum reduction, Sensitivity how far above the noise a sound must be to survive, Smoothing how much the gain is smoothed over time and frequency to avoid musical noise. A live spectrum shows the noise estimate. |
| Gate / Expander | Hard gate with threshold, range, attack, hold, release and hysteresis (so decaying tails do not chatter), or a downward expander with a ratio. Detector has high-pass and low-pass key filters and a Listen switch. Stereo-linked. |
| De-breath | Turns down breaths between phrases. It looks for sound that is quiet (below Level) and noisy, with more high-band than low-band energy, which voiced speech is not. It is a heuristic: set Level just above the breaths. |
| De-ess | Band-pass detector at Frequency/Width. Split-band mode turns down only the sibilance band; Wideband turns the whole signal down. Range limits the reduction, Listen plays the detector band so you can find the ess frequency. |

**Latency.** The plug-in reports a fixed 1023 samples (the denoiser's STFT frame) so the host compensates automatically. There is no gate look-ahead: use a short Attack on transient material.

**Parameters.** 8 key parameters come first for Live's Configure mode and Push: Gate Threshold, Gate Range, De-ess Frequency, De-ess Threshold, Denoise Amount, Breath Reduction, De-ess Range, Output. 30 factory presets (De-ess, Breath, Gate, Denoise, Chain) plus saveable user presets in `Documents/Gate and De-ess/Presets`. Mono and stereo are supported.

## Build

```
cmake -S plugins/gate-de-ess -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target GateDeEss_VST3
```

Engine tests need no JUCE: `cmake -S plugins/gate-de-ess -B build-tests -DGATE_BUILD_TESTS=ON -DGATE_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`. They check bit-accurate delayed bypass, adaptive and learned denoise, gate hold, hysteresis and expander curve, split/wideband de-essing, de-breath on voiced versus breath signals, mono and extreme-setting safety, and preset ranges.

The Windows installer script is `installer/GateDeEss.iss`. CI (`.github/workflows/gate-de-ess.yml`) runs the engine tests, builds Windows and Linux with pluginval at strictness 5, builds the Windows installer, and builds an unsigned, ad-hoc-signed universal macOS VST3 + AU with auval and a `.pkg`.

## Audio-thread rules

Parameter pointers are cached in the constructor, the engine is preallocated (fixed arrays), and `processBlock` allocates nothing. A restored noise profile is handed to the audio thread through a try-lock, so the audio thread never waits.
