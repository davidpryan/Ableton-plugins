# Session Tools

Tools that work across a whole Ableton Live project rather than inside one track.

- **Set report**: drop one or many Live Sets, or a folder of projects, and see every track, group, device, rack, plug-in and sample. It flags samples outside the project folder (not yet collected), missing samples, a Main fader above 0 dB, hot track faders, return tracks nothing sends to, default track names, empty tracks, switched-off devices, frozen and muted tracks. A library view searches across sets ("which songs use Glass Keys?") and saves a CSV.
- **Organiser**: colours tracks by role (drums, bass, keys, vocals and so on, guessed from the name, the first clip, the instruments and the samples), makes clips match their track, colours groups after what they hold, and names "1-Audio" style tracks after their clip or instrument. You tick which changes to keep. It saves a new set next to the original.
- **Loudness check**: drop the exported mixdown and stems. Integrated loudness, loudest 3 seconds, loudness range and true peak (ITU-R BS.1770-4 / EBU R128), peak-to-loudness ratio, stereo and low-end phase, clipping, DC offset, and a stem balance chart. It checks the mixdown against a target (Spotify, Apple Music, club, broadcast, podcast or a pre-master) and says how much gain gets you there.
- **Template builder**: start from any set (Live's default set is fine), pick a recipe (beat production, band recording, electronic, songwriting, mixing stems, podcast), edit the tracks, colours, return names, tempo, metre and arrangement markers, and save a new set.

Reading works for sets from Live 9 to 12. The organiser and template builder write Live 10, 11 and 12 sets, never touch the original file, and refuse to save if the result fails structural checks (unique automation ids, NextPointeeId above them, one send per return, no dangling group ids).

## Use it in a browser

Open `dist/session-tools.html` in Chrome, Safari or Edge. It is one self-contained file that works offline; nothing is uploaded. Drag sets, project folders or audio files onto it.

## Use it on the command line

```bash
cd tools/session-tools && npm ci
node cli.js report   ~/Music/Projects                       # every set under a folder
node cli.js report   "Song Project/Song.als" --csv sets.csv
node cli.js organise "Song Project/Song.als" --dry-run      # show what would change
node cli.js organise "Song Project/Song.als"                # writes "Song (organised).als"
node cli.js loudness "Song Project/Exports" --target apple
node cli.js template "Default.als" --recipe band --tempo 96 --out "Band.als"
```

## How it works

A `.als` file is gzip-compressed XML. `src/als.js` reads and edits it as a DOM, so the same code runs in the page (DOMParser) and in Node (`@xmldom/xmldom`). Saving an unchanged set gives back the same bytes, so edits change only what they mean to. Cloned tracks get fresh automation ids from `NextPointeeId`, which is what Live expects.

`src/loudness.js` reads WAV (PCM 8 to 32-bit, float, RF64) and AIFF/AIFC itself, so measurements use the exact samples at the file's own rate. Other formats go through the browser's decoder.

## Development

```bash
npm test          # unit tests, including EBU test tones
node build.js     # rebuilds dist/session-tools.html from src/
```

CI also fetches real Live 9 and 10 sets from published npm packages' test folders and checks they parse, round-trip byte for byte, and stay valid after organising and template building.

The organiser and template output has not yet been opened in a real copy of Live 12. Open a saved copy once before relying on it.
