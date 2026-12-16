# Live Room Drums

A multi-mic acoustic drum kit instrument (VST3 and Standalone on Windows and Linux, VST3 and AU on macOS).
Product 27 in the build plan; covers Style 20 (Live Room Drums) and Popular 13 (Addictive Drums / Battery style kits).

Every drum is modelled rather than sampled, so the plug-in ships with no sample library and nothing to download.
If you have your own recorded one-shots, load one per drum and it replaces the model (tune, decay, tone, mic
sends and everything downstream still apply).

## What's in it

- **Eight-piece kit**: kick, snare, three toms, hi-hat, crash and ride. Drums are modal models (circular-membrane modes
  with tension pitch drop, beater/stick exciter, snare wires that rattle with the head; cymbals as banks of inharmonic
  partials with stick ping and wash).
- **Articulations**: snare centre, rimshot and side stick; hi-hat closed, pedal, open, plus continuous openness from a
  hi-hat pedal on CC4; ride bow and bell; cymbal grab with polyphonic aftertouch.
- **Round robins and velocity**: every hit varies slightly in pitch, decay, strike position and level, and velocity
  changes brightness as well as level. Velocity curve and velocity/timing humanize controls.
- **Per drum**: level, pan, tune (±12 st), decay, tone, a character knob (kick beater, snare wires, tom attack,
  hat sizzle, cymbal wash), one-knob compressor, bleed, overhead send, room send, mute, solo.
- **Mics**: close mics with bleed between them, a stereo overhead pair with real arrival-time differences, and stereo
  room mics (early reflections plus an 8-line FDN) with Room Size, Room Tone and **Room Crush** compression.
  OH width, drummer/audience perspective, kit glue (bus compressor) and output.
- **Separate outs**: turn on extra outputs in Live and Separate Outs, and Kick, Snare, Toms, Cymbals, Overheads and
  Room each arrive on their own stereo output.
- **Grooves**: 27 built-in grooves and fills (rock, indie, ballad, half-time, funk, shuffle, jazz, 6/8, two-step,
  breakbeat, dream pop and more) that play in sync with Live's transport, with velocity and swing, and a
  **Drag MIDI** button that drops four bars as a clip.
- **Kits**: 18 factory kits (Studio Live Room, Dry Seventies, Big Rock Room, Bedroom Indie, Jazz Club,
  Burial Crushed Room, Purity Ring Big Snare, Samia Live Take, Dream Pop Wash and others) plus user kits saved as
  `.lrdkit` files.

## MIDI map (General MIDI)

| Note | Sound | Note | Sound |
|---|---|---|---|
| 35, 36 | Kick | 42 | Hi-hat closed (opens with CC4) |
| 37, 39 | Side stick | 44 | Hi-hat pedal |
| 38 | Snare | 46 | Hi-hat open |
| 40 | Rimshot | 49, 52, 55, 57 | Crash |
| 48, 50 | Tom 1 | 51, 59 | Ride |
| 45, 47 | Tom 2 | 53 | Ride bell |
| 41, 43 | Floor tom | | |

Live's Drum Rack note names line up with this map, so the MIDI from Live's own drum clips plays correctly.

## Using it in Ableton Live

1. Drop Live Room Drums on a MIDI track and play it from a keyboard, pads or a clip.
2. For grooves: pick one, press PLAY and start the transport, or drag DRAG MIDI onto a MIDI track to edit the pattern.
3. For separate outs: click the track's I/O, then on new audio tracks set *Audio From* to the Live Room Drums track
   and pick Kick, Snare, Toms, Cymbals, Overheads or Room. Turn on SEPARATE OUTS in the plug-in.
4. On a Mac, use the VST3 if you want MIDI routing; both formats play the same.

## Building

```
cmake -S plugins/live-room-drums -B build -DCMAKE_BUILD_TYPE=Release -DLRD_BUILD_TESTS=ON
cmake --build build --config Release --target LiveRoomDrums_VST3 lrd_engine_test
./build/lrd_engine_test            # optional: pass a folder to also write WAV renders
```

JUCE 8.0.4 is fetched at configure time (or pass `-DJUCE_DIR=/path/to/JUCE`). On macOS add
`-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `LiveRoomDrums_AU` too.
`installer/LiveRoomDrums.iss` builds the Windows installer with Inno Setup; CI also produces a macOS `.pkg`.

## Limits

- The drums are synthesized models. They sound like a real kit in a mix, but a top-end sampled library recorded in a
  great room is still more detailed; load your own samples per drum if you want that.
- A loaded sample is one layer: velocity changes level and brightness, not the recorded hit.
- Humanize timing only delays notes (0 to 30 ms), since an instrument can't play early.
