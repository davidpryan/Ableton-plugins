# Sample Map

Sample Map is a drum sample browser, kit builder and drum machine for Ableton Live (product 28 in the build plan). It listens to every sound in your sample folders and lays them out on a map, so kicks sit with kicks, bright hats with bright hats, and sounds that are alike sit close together. You pick sounds by ear instead of by file name, build an eight-pad kit, and play it from its step sequencer or from MIDI. It can also generate new drum hits from scratch.

It covers Learning tools 13 (sample map browser) and 14 (AI drum generator) and Popular 14 from the build plan. It builds as a VST3 instrument for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel).

![Sample Map](docs/screenshot.png)

## Features

### The sound map
- **Add folder** scans a folder and its subfolders (WAV, AIFF, FLAC, OGG, MP3; up to 20,000 files) on a background thread. You can add several folders.
- Each sound is analysed: loudness, attack, decay and length, spectral centroid, spread, flatness and roll-off, low/low-mid/mid/high energy, main pitch, the number of quick onsets (claps), and a 12-band spectrum.
- The map is drawn with t-SNE (started from PCA, so it is the same every time). Libraries over 1,500 sounds run t-SNE on a spread-out subset and place the rest by their nearest neighbours. A quick PCA map appears first while the full map is computed.
- Every sound is coloured by kind: kick, snare, clap, closed hat, open hat, cymbal, tom, perc, 808 or other. The kind comes from the file or folder name when it says (kick, bd, snare, hh, ohh, crash, 808...), otherwise from the analysis.
- Results are cached, so opening the plug-in again is instant. Only new or changed files are analysed on a rescan.
- **Hover to listen**, click to listen and select, **double-click** (or Enter) to load the sound onto the selected pad, or **drag** a dot onto any pad.
- **Shift-drag** a circle to build a kit from that part of the map: each unlocked pad gets the nearest sound of its kind.
- Scroll to zoom, right-drag (or Alt-drag) to pan, `0` resets the view.
- Search by name and show or hide each kind with the coloured filter buttons.

### Pads and kits
- Eight pads, played by MIDI notes C1 to G1 (36 to 43), by clicking, or by the sequencer.
- Per pad: level, pan, tune (plus or minus 24 semitones), decay, filter (left of centre low-pass, right high-pass), start offset, reverse, mute and choke group (pads 4 and 5 choke each other by default, like a closed and open hat). All the knobs are automatable.
- **< and >** on each pad step through the library sounds most similar to the pad's current sound, so you can swap a snare without losing the kit's character. **Show similar** rings those sounds on the map.
- **L** locks a pad: random kits, map circles and pattern generation leave it alone.
- **Random kit** fills unlocked pads with library sounds of the right kind (kick on pad 1, snare on 2, clap on 3, closed hat on 4, open hat on 5, tom on 6, perc on 7, cymbal on 8). **Generated kit** does the same with newly generated hits.
- Drop audio files from Explorer, Finder or Live's browser onto a pad.
- **Drag a pad out** onto a Live audio track or Drum Rack pad: it drops as a WAV with the pad's tune, decay, filter, start and reverse baked in.
- **Export kit** saves the eight pads as WAVs and the pattern as a MIDI file into a folder.

### Drum generator
- **New hit** makes a new kick, snare, clap, closed hat, open hat, cymbal, tom, perc or 808 on the selected pad. **Variation** (the slider) sets how far it strays from a classic sound of that kind.
- **Variation** (the button) makes a variation of the pad's current sound. For a sample, it first fits the generator's settings to the sample's analysis (pitch, decay, brightness, noise), then varies them.
- **Save to library** writes the hit to `Documents/Sample Map/Generated/<kind>/` and adds it to the map.
- The generator is a parametric drum synthesizer (pitched body with pitch envelope, filtered noise, 808-style metallic oscillators, click and drive) driven by seeded, category-shaped random settings. It is not a trained neural model; a model trained on licensed one-shots could replace it later behind the same buttons. Generated pads are stored as their seed and settings, so projects and presets don't need the audio files.

### Step sequencer
- Eight lanes, 8 to 32 steps, at 1/8, 1/16, 1/32 or 1/16 triplets, with swing.
- Click a step to add or remove it, drag along a lane to paint, drag up or down on a step to set its velocity, right-click to erase.
- **Follow Live** plays the pattern in time with Live's transport (sample-accurate, follows loops). **Play** runs it on its own clock when Live is stopped.
- **Generate** writes a pattern in a style (Trap, House, 2-step, Boom bap, Breaks, Sparse, Random). It knows which pad holds the kick, snare, hat and so on, and leaves locked pads alone.
- The pattern is also sent as MIDI out (channel 10, notes 36 to 43). On another MIDI track, set **MIDI From** to Sample Map to record it or drive another instrument.
- **Drag MIDI** drops the pattern onto a MIDI track as a four-repeat clip.

### Factory kits (12)
Init 808 Kit, Trap Night, Burial 2-Step, Purity Ring Pulse, Boom Bap Dust, House Basics, Breakbeat Tin, Grimes Glitch, Minimal Clicks, Lo-fi Bedroom, Halftime Haze and Bedroom Pop Kit. Each is eight generated sounds plus a pattern, so they work with no sample library at all.

## Using it in Ableton Live
1. Put Sample Map on a MIDI track (it is an instrument).
2. Click **Add folder** and pick your drum samples folder (for example Live's own `Core Library/Samples` or a sample pack). The map fills in as it's analysed.
3. Pick a factory kit or press **Random kit**, then swap pads from the map until you like the kit. Lock the keepers and roll again.
4. Press Play in Live: the pattern plays along. Or turn **Follow Live** off and play the pads from a MIDI clip or keyboard (C1 to G1).
5. Drag pads out as WAVs, or **Drag MIDI** to get the pattern as a clip.

Your library folders are remembered for all projects. Pads that use samples store the file path; if a file is moved, the pad shows "Missing" until you load another sound.

## Building
Requirements: CMake 3.22+, a C++17 compiler, and on Linux the usual JUCE packages (ALSA, X11, Freetype, fontconfig, GL). JUCE 8.0.4 is fetched automatically, or pass `-DJUCE_DIR=/path/to/JUCE`.

```
cmake -S plugins/sample-map -B build -DCMAKE_BUILD_TYPE=Release -DSAMPLEMAP_BUILD_TESTS=ON
cmake --build build --config Release --target SampleMap_VST3 samplemap_engine_test
build/samplemap_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `SampleMap_AU` too.

The engine tests check the analysis (tonal vs noisy, sample-rate independence), the classifier on 360 generated hits (about 95 % correct), file-name hints, the map (same-kind sounds cluster, deterministic, large-library path, cancel), similarity search, the pads (timing, choke, tune, decay, reverse, filter, sample swaps, preview), the sequencer (timing, swing, loops, odd lengths, internal clock, lane mute), MIDI export and every factory kit.

CI (`.github/workflows/sample-map.yml`) builds Windows, Linux and macOS, runs the engine tests and pluginval at strictness 8 (VST3 everywhere, AU on macOS plus `auval`), and uploads a Windows installer, a macOS `.pkg` and the plug-in bundles. The macOS build is ad-hoc signed only, so on first install macOS will warn; right-click the installer and choose Open.
