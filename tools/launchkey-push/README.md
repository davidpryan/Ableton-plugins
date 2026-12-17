# LK Mini Push

Push and Move style control of Ableton Live 12 from a **Novation Launchkey Mini MK4** (25 or 37).

It is an Ableton Live control surface script (Python, no extra software). It replaces Live's own
Launchkey Mini MK4 script while it is selected, and you can switch back at any time.

## Ways to integrate, and what this one does

| Option | What it gives you | Trade-off |
|---|---|---|
| Live's built-in Launchkey Mini MK4 script | Clip launch, a basic step sequencer, device and mixer knobs | No in-key note pads, no step editing, no action buttons, no loop selector |
| **This control surface script** (built here) | Push/Move workflows: in-key pads, drum pads, 16-step sequencer with per-step editing, loop selector, mix pads, Push device banks, action layer, note repeat, fixed length | Replaces the built-in script while selected |
| A Max for Live device | Could add on-screen helpers | Cannot own the pads, LEDs or display the way a control surface can |
| A standalone MIDI app | Would work with any DAW | Cannot see Live's clips, devices or scale, so most Push features are impossible |

The script is the only route that can do almost everything Push does, so it is what this folder builds.

## Install

1. Download `LK_Mini_Push.zip` from the latest **Launchkey Push** CI run (or copy the `LK_Mini_Push` folder from here).
2. Put the `LK_Mini_Push` folder in your User Library's `Remote Scripts` folder:
   - macOS: `~/Music/Ableton/User Library/Remote Scripts/`
   - Windows: `\Users\<you>\Documents\Ableton\User Library\Remote Scripts\`
3. Restart Live. In **Settings > Link, Tempo & MIDI**, set a Control Surface slot to **LK_Mini_Push**, with Input and Output both set to the Launchkey Mini MK4 **DAW** port (`Launchkey Mini MK4 DAW In/Out`, or `MIDI In 2/Out 2` on Windows). If Live's own Launchkey Mini MK4 script is in another slot, set that slot to None.
4. In the MIDI Ports list, turn on **Track** and **Remote** for the DAW input port (Track lets the note pads play your instruments), and **Remote** for the DAW output port. Keep **Track** on for the normal Launchkey MIDI port so the keys play as usual.
5. For drum racks, turn on the rack's **Auto Select** so the pad you play becomes the selected pad, like on Push.

## Controls

The keyboard's own Shift menus pick the modes, as they do with Live's built-in script.

### Pad modes

| Action on the keyboard | Pads become |
|---|---|
| Shift + pad 9 (DAW) | **Session** clip launcher (2 scenes x 8 tracks). Press again for **Steps** (sequencer), again for **Mix**, then back to Session |
| Shift + pad 10 (Drum) | **Notes**: in-key melodic pads, or Push-style drum pads when the track has a Drum Rack |
| Chord Map, Custom, Arp | Pads go back to the keyboard's own feature |

**Session** (Push session view)
- Pad: launch the clip, record into an empty slot on an armed track (with Fixed Length if set), or stop the track on an empty slot.
- Clip colours are exact. Playing clips pulse, queued clips flash, recording clips pulse red.
- Scene button (`>`): launch the top scene of the ring. Shift + `>`: stop all clips.
- Up / Down: move the ring by one scene. Track < >: select tracks (the ring follows). Shift + Track < >: move the ring by 8 tracks.
- Function tap: change the bottom row to Clips, Stop, Mute, Solo, Arm or Select.

**Notes** (Push note mode)
- Melodic tracks: Push's isomorphic layout. The bottom row starts on the root, the top row is a 4th up. Root is lit in the track colour, other scale notes white.
- Follows Live 12's scale (root and scale name). Function + encoders 1 and 2 change it in Live too.
- Function + encoder 3: layout (4ths, 3rds, sequential). Function + encoder 4: in key or chromatic.
- Up / Down: octave.
- Drum Rack tracks: 16 drum pads (bottom row first) in the chain colours, selected pad white. Up / Down scroll by 4 pads.
- Function tap: note repeat on or off. Rate is on Function + encoder 5.
- The selected MIDI track is armed automatically while you play the pads, as on Push.

**Steps** (Push / Move step sequencer)
- 16 steps of the selected clip. If there is no clip, pressing a step makes one (1 bar, or the Fixed Length).
- Drum tracks sequence the selected drum pad. Up / Down changes the pad. Melodic tracks: Up / Down move the step note through the scale.
- Press an empty step to add a note, tap a lit step to remove it.
- **Hold a step and turn encoders** to edit it, as on Move: 1 velocity, 2 length, 3 nudge, 4 chance (probability), 5 velocity range, 6 pitch, 7 mute.
- The playhead is white and the page follows playback.
- Function tap: step size (1/16, 1/8, 1/32, 1/4, 1/16T, 1/8T).
- Scene button: **loop selector**. Pads show pages; tap a page to view it (tapping past the end lengthens the loop), hold one page and press another to set the loop to that range.

**Mix** (Push mix pads)
- Top row selects tracks. Bottom row is Mute, Solo, Arm or Stop (Function tap to change).

### Function layer (hold Function, press a pad)

| Top row | Undo | Redo | Duplicate | Delete | Double loop | Quantize | New clip | Fixed length |
|---|---|---|---|---|---|---|---|---|
| **Bottom row** | **Metronome** | **Tap tempo** | **Session record** | **Automation arm** | **Capture MIDI** | **Note repeat** | **Accent** | **Stop all clips** |

- Duplicate copies the selected clip into the next slot (or duplicates the scene when no clip is selected).
- Delete removes the selected clip; in Steps it clears the current drum pad or note from the clip.
- Accent makes new steps full velocity.

### Encoders

The keyboard's Shift + top-row pads pick the encoder mode.

| Mode | Encoders |
|---|---|
| Plugin | The selected device, using the same parameter banks Push shows. Shift + Up/Down: bank. Shift + Track < > (in Notes or Steps): previous/next device |
| Mixer | Volume of the 8 ring tracks. Shift + Up/Down: Pan |
| Sends | One send of the 8 ring tracks. Shift + Up/Down: which send |
| Transport | **Global**: tempo, swing, master, cue, track volume, track pan, groove amount, launch quantize. Shift + Up/Down: **Clip**: loop position, loop length, start, transpose, detune, gain, note repeat rate, record quantize |
| Function held | **Setup**: root, scale, layout, in key, note repeat, fixed length, step size, follow |

The screen shows the parameter name and value when you turn or touch an encoder. Hold Shift while turning for finer tempo, loop and parameter steps.

### Transport
- Play: start or stop. Shift + Play: continue from where it stopped.
- Record: session record in Session view, arrangement record in Arrangement view. With Fixed Length on, it records a new clip of that length on the selected armed track. Shift + Record: Capture MIDI.

## What a Launchkey Mini cannot do that Push can

- 64-pad layouts, Push's 64-step and multi-row note sequencers, and per-pad pressure or MPE.
- Browsing and loading sounds, sampling, and Simpler slicing from the hardware, because the Mini has one small screen and no browse controls.
- Velocity levels on pads: notes from the pads go straight to the track, so the script cannot rescale them.

## Notes for developers

- `LK_Mini_Push/protocol.py`: MIDI and SysEx from Novation's Launchkey MK4 Programmer's Reference.
- `LK_Mini_Push/surface.py`: all modes. It polls the Live set 10 times a second and only sends changes.
- `tests/`: runs the script against a fake Live set. `python -m pytest tests`.
