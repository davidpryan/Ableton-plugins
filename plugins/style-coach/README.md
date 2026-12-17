# Style Coach

A mix and mastering coach for Ableton Live (VST3 on Windows and macOS, AU on macOS), built with JUCE. It covers the
plan's product 25: reference A/B (REFERENCE 2 style), tonal balance targets (Tonal Balance Control style), and mix
advice in plain English, from built-in rules and optionally from Claude (Spike AI / MixingGPT style). One analysis
core feeds all of it, so the numbers, the tips and the AI answers always agree.

Put it **last on the Master track** and play your song. Everything is measured on what comes in (your mix), whatever
you're listening to.

## Pages

**Tone.** Your mix's long-term spectrum in 31 third-octave bands over the target range (shaded), with the loaded
reference as a dashed line. Three views:

- *Fine*: the full curve. Bands outside the range get an orange or red dot. Hover any band for exact numbers.
- *Broad*: four bands (Low, Low-mid, High-mid, High) with how far each is from the target and a one-word verdict
  (heavy, thin, muddy, hollow, harsh, dull, bright, dark).
- *Difference*: your mix minus the target per band, green inside the range.

Curves are normalised to their own average level, so loudness never shows up as a tone problem: a 6 dB bass excess
reads as about +6 dB in the low bands.

**Levels & Width.** Integrated, short-term and momentary loudness (ITU-R BS.1770-4 / EBU R128, gated), true peak
(4x oversampled), PLR (peak to loudness ratio, how punchy it is), loudness range, and a 30 second loudness graph with
your loudness goal. Stereo width per band (share of energy in the side signal) against the target's range, plus overall
and low-end correlation, clip count and DC offset.

**Energy Map (1.1).** How the whole arrangement moves. The plug-in cuts what it hears into one-second slices and
folds level, brightness, low-end weight and stereo width into a single 0 to 100 energy value per slice, relative to
the loudest part of the song. The curve is drawn over time with the detected sections (Low / Medium / High) shaded
behind it, and the energy peak marked. Choose a **Genre Template** (Pop, Hip-Hop / Trap, EDM / Dance, Rock, Lo-fi /
Chill, Ambient / Cinematic, Singer-Songwriter, R&B / Neo-Soul, House / Techno) to see the typical shape of that style
as a dashed curve with its section names (intro, verse, chorus, drop and so on); the title shows how closely you match
(0 to 100). *Follow target* picks the template that goes with the Target. Below the map, the arrangement notes say
what to change, for example a flat arrangement, a long stretch with no change, a sudden jump with no lead-in, an early
peak, silent gaps, an ending at full energy, or the biggest place you stray from the template. Very long songs are
folded into coarser slices (up to 1200 are kept). Press Play at the start of the song, or Reset, so the map starts
at zero.

**Alerts (1.1).** A checklist of 13 common mix mistakes, checked every second: clipping, inter-sample peaks over
0 dBTP, out of phase, mono sum loses level, DC offset, left/right imbalance, bass too wide, sub rumble under 30 Hz,
mud (160-400 Hz), boxiness (400 Hz-1 kHz), harshness (2-5 kHz), sibilance (5-10 kHz) and squashed dynamics. Each row is
green when clear, red while active, and amber when it happened earlier (with how many times and when it last
happened). Hover a row for why it matters and what to do in Live. The tab shows how many are active. The tonal alerts
compare the last 10 seconds to the selected Target, so they follow the genre you pick.

**References.** Four slots (A to D) for reference tracks (WAV, AIFF, FLAC, MP3, OGG; also M4A/AAC on macOS), up to
15 minutes each. Tracks are decoded and resampled on a background thread and analysed once.

- Drag on the waveform to set a **loop region** (say, the chorus); click to jump; double-click for the whole track.
  The region is analysed separately, so comparisons use the matching section.
- **Level match** plays the reference at your mix's loudness, so you judge tone and punch, not volume.
  **Reference trim** adds an offset.
- **Follow transport**: the reference plays only while Live plays. Off, it keeps running so you can flip any time.
- Switch between **Your Mix** and **Reference** with the buttons at the bottom right (or automate the *Monitor*
  parameter). The switch crossfades in 30 ms.
- **Build custom target from loaded references** averages every loaded reference (their loop regions if set) into a
  custom target with tolerances from their spread, plus loudness, PLR and width ranges. Save and load targets as
  `.sctarget` files (Documents/Style Coach/Targets). The custom target is also saved with your Live set.

**Ask AI.** Chat with Claude about your mix. Each question is sent with the current measurements as JSON (loudness,
peaks, spectrum differences vs the target, width, reference differences and the plug-in's own tips), never audio.
The system prompt is a mixing knowledge base written for Live 12 Standard's built-in devices, so answers come back as
concrete steps ("EQ Eight on the bass: bell at 250 Hz, Q 2, -3 dB"). Follow-up questions keep the conversation;
*New chat* starts over. Quick buttons ask the common questions.

## Coach panel (always visible)

- **Match** scores (0 to 100) for Tone, Loudness, Dynamics and Width against the current target and stage.
- **What's wrong with my mix?** shows the three changes that will help most. **All tips** lists everything,
  most important first, refreshed every 2 seconds.
- Every tip says what's wrong (with the number), **why it matters** in plain English, and **what to do in Live**.
  Rules cover clipping, true peak, headroom, loudness vs goal, over-compression, too much dynamics, loudness jumps,
  each broad band, the two worst narrow problem spots (named: boom, mud, boxiness, harshness, sibilance, air), phase
  problems, bass not centred, too narrow or too wide, DC offset, and differences from the loaded reference.

## Header controls

| Control | What it does |
| --- | --- |
| Target | 9 genres (Pop, Hip-Hop / Trap, EDM, Rock, Indie / Bedroom, Lo-fi, Ambient, Acoustic, R&B), 5 artist styles (Purity Ring, Burial, Grimes, Samia and Oxis styles) and Custom. |
| Compare to | *Target*, or *Reference* to use the loaded reference (its loop region) as the target. |
| Stage | *Mixing* checks balance and headroom. *Mastering* also checks the loudness goal, true peak (-1 dBTP) and punch. |
| Loudness goal | Style default, Streaming -14, Apple Music -16, Loud -9, Club -7, Broadcast -23 LUFS. |
| Window | *Long-term* (everything since Reset) or *Last 10 s* (follows the section you're playing). |
| Listen | Ear training: Stereo, Mono, Side, Lows < 150 Hz, Mids, Highs > 4 kHz. Changes what you hear, not what's measured. |
| Reset | Starts the long-term analysis again. *Reset On Play* (a parameter) does it each time Live starts playing. |

The built-in targets are hand-tuned starting points, not measurements of any particular record. For a real match,
load a few tracks you love and build a custom target from them.

## Presets

36 factory presets in five groups: **Mix checks** (one per genre), **Master checks** (streaming, loud, club, Apple
Music, ambient, broadcast, lo-fi), **Artist styles**, **References** (A/B shootout, in sync with transport, match my
reference album, loudness reality check) and **Ear training** (mono, sides, lows, mids, highs, section by section).
Save your own from the header; they go to Documents/Style Coach/Presets.

## The AI coach: setup and privacy

1. Get an Anthropic API key from the Claude Console (console.anthropic.com). Usage is billed to that account; a
   question costs a fraction of a cent to a few cents depending on the model.
2. In Style Coach, open **Ask AI > API key & model**, paste the key and pick a model:
   Claude Opus 5.5 (default, best advice), Claude Sonnet 5.5 (faster) or Claude Haiku 5.5 (fastest, cheapest).
   If you leave the key empty, the `ANTHROPIC_API_KEY` environment variable is used.
3. The key is stored in your user settings folder (Windows: `%APPDATA%\OlAudio\Style Coach`, macOS:
   `~/Library/Application Support/OlAudio/Style Coach`), never in Live sets or presets, so sharing a project never
   shares your key.

Only the measurement numbers and your typed question are sent to the Claude API over HTTPS. Requests use adaptive
thinking at medium effort, cache the knowledge base prompt, and opt into the API's server-side fallback if a request
is declined. The Linux test build has no HTTPS support, so the AI page says so there.

## Building

```
cmake -S plugins/style-coach -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target StyleCoach_VST3
```

On macOS, also build `StyleCoach_AU`; for a universal binary add
`-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0` (see `docs/macos.md` once the shared
macOS workflow is on main).

Core tests (no JUCE needed):

```
cmake -S plugins/style-coach -B build-tests -DSC_BUILD_TESTS=ON -DSC_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

They check BS.1770 loudness against the reference cases (-20 dBFS stereo 997 Hz reads -20 LUFS, one channel at
0 dBFS reads -3.01), gating, loudness range, true-peak recovery of inter-sample peaks, flat pink-noise spectrum,
band placement, width and correlation for mono, uncorrelated and out-of-phase signals, clip detection, the
target library, custom targets, target files, and the advisor rules.

**Windows installer**: build the VST3 into `build/` at the repo root, then compile
`plugins/style-coach/installer/StyleCoach.iss` with Inno Setup 6. It installs to `C:\Program Files\Common Files\VST3`.
CI builds the installer and uploads it as an artifact.

**macOS**: copy `Style Coach.vst3` to `/Library/Audio/Plug-Ins/VST3` and `Style Coach.component` to
`/Library/Audio/Plug-Ins/Components`. Builds are ad-hoc signed, so macOS asks for confirmation the first time.

## Code layout

```
Source/Core/        JUCE-free: Analyzer (loudness, peaks, spectrum, width), Targets, Advisor, DSP helpers
Source/ReferenceTrack.*   reference slots: decoding, resampling, analysis, loop regions (worker thread)
Source/AiCoach.*          Claude API client (HTTPS via JUCE, background thread)
Source/KnowledgeBase.h    the AI coach's system prompt
Source/PluginProcessor.*  analysis thread, reference playback and level matching, listen modes, state
Source/UI/                editor and views
Tests/core_test.cpp       core tests
```

The audio thread only copies samples into a lock-free ring, renders the reference and applies the listen filter.
All analysis runs on a low-priority worker thread, so the plug-in adds no latency and very little CPU to the audio
thread.
