# Lyric Pad

A songwriting pad that lives on a MIDI track in Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE 8. It is product 78 of wave 2.
Write lyrics next to your melody and Lyric Pad shows how many syllables each line has, whether the stressed syllables land on strong notes, and which words rhyme, ranked by how well they sing on the phrase.

It is an instrument-type device (it receives MIDI and makes no sound). No audio input is used.

## How to use it

1. **Get the melody in.** Press **Capture melody**, then either play the tune on a keyboard or let a MIDI clip play. When the host is playing and the clip loops, one pass is captured and the button switches itself off. Chords are reduced to their top note, overlaps are trimmed, and notes are quantised (1/16 by default). Capture runs even with the editor closed.
2. **Write the lyrics** in the box on the left, one line per melody phrase. Lines are matched to phrases in order. Blank lines and lines in `[brackets]` or starting with `#` are ignored, so you can keep section headers and notes.
3. **Read the fit.** Each line shows a chip per syllable:
   - green: the stress sits well on the note
   - amber: a little off
   - red: a clash (a stressed syllable on a weak note, or a weak one on a downbeat)
   - grey: the syllable has no note (too many syllables)
   Stressed syllables have a heavier outline. Extra notes with no syllable are treated as held notes (melisma) and cost only a little. The score per line and the overall score are on the right and under the lyrics.
4. **Find rhymes.** Click a line (or put the cursor in it) and the rhyme panel lists rhymes for its last word. Each word shows its syllable count and a dot for how well the line would fit the melody if you used it. Click a word to swap it in as the line's last word. Type any word into **Find rhymes for** to search for something else.

## Controls

| Control | What it does |
| --- | --- |
| **Capture melody** | Listens to incoming MIDI and records the tune (see above). Starting a capture replaces the old melody. |
| **Clear melody** | Removes the melody. |
| **Beats/bar** | Bar length in quarter notes (2 to 12). Decides which beats count as strong: beat 1 is strongest, then the middle of an even bar, then the other beats. |
| **Phrase gap** | A rest of at least this many beats starts a new phrase (and so a new lyric line). |
| **Quantise** | Grid used when capturing: Off, 1/16, 1/8, 1/4. |
| **Rhymes** | Perfect (same sound from the stressed vowel on), Perfect and near (same vowel and a similar ending, like time and nine), or Everything (adds same-vowel or same-ending words). |
| **Rank by fit** | Orders rhymes of the same kind by how well they fit the selected line's phrase. |

Clicking a phrase in the melody view selects its line. Under the notes of the selected line the syllables are drawn in their status colour.

## How the fit is scored

Each note gets a strength from its position in the bar (about 55%), its length (30%) and whether it is a melodic peak (15%). Each syllable is stressed, unstressed or flexible (pronouns and the like). A stressed syllable on a weak note, or an unstressed one on a strong note, costs points; stressed ones count more. When there are more notes than syllables the plug-in picks the best notes for the syllables and treats the rest as held. Too many syllables costs the most.

## Syllables, stress and rhymes: what it knows

Everything is rule based and offline: a table of stress patterns for a few hundred common words plus spelling heuristics, and a built-in list of about 1,000 song words for rhymes. It is a writing aid, not a pronouncing dictionary, so it guesses wrong sometimes (especially on names, borrowed words and some irregular spellings). Two ways to correct it:

- **Hyphens mark syllables**: `beau-ti-ful` is three syllables. `sun-flower` is two (not three).
- **Capitals mark the stress** in a hyphenated word: `won-DER-ing`, `to-NIGHT`.

Words sung with fewer syllables than they are spoken ("ev'ry", "fire") are handled: apostrophes are ignored and a few common cases are in the table.

## Presets

Presets load settings, lyrics and a melody together, so you can see how it reads: Twinkle (a clean fit), Fix the Stress (stress on the wrong beats, to rewrite), pop verse and chorus, a 3/4 waltz, a folk tune with a pickup, a hip-hop bounce and an R&B off-beat hook. They are original lines, written for the demo. Pick **Init: Empty Pad** to start from nothing.

## Host notes

- Lyrics, melody and settings are saved in the Live set.
- Capture uses the host transport when it is playing; if the transport is stopped it records live against an internal clock at the host tempo (or 120 BPM).
- The device passes no MIDI on and outputs silence, so place it on its own MIDI track, or on a track whose clip you are writing to (MIDI sent to it is only read).

## Build

```
cmake -S plugins/lyric-pad -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target LyricPad_VST3
```

JUCE 8.0.4 is fetched at configure time (or pass `-DJUCE_DIR=...`). The engine (`Source/Lyric.h`, `Lexicon.h`, `Presets.h`) has no JUCE dependency; its tests build and run on their own:

```
cmake -S plugins/lyric-pad -B build-tests -DLP_BUILD_TESTS=ON -DLP_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

The Windows installer script is `installer/LyricPad.iss`. macOS builds come from the shared `macos.yml` workflow.
