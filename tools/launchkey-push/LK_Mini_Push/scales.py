"""Scales and Push-style isomorphic pad layouts for a 2 x 8 pad grid."""

NOTE_NAMES = ("C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B")

SCALES = (
    ("Major", (0, 2, 4, 5, 7, 9, 11)),
    ("Minor", (0, 2, 3, 5, 7, 8, 10)),
    ("Dorian", (0, 2, 3, 5, 7, 9, 10)),
    ("Mixolydian", (0, 2, 4, 5, 7, 9, 10)),
    ("Lydian", (0, 2, 4, 6, 7, 9, 11)),
    ("Phrygian", (0, 1, 3, 5, 7, 8, 10)),
    ("Locrian", (0, 1, 3, 5, 6, 8, 10)),
    ("Harmonic Minor", (0, 2, 3, 5, 7, 8, 11)),
    ("Melodic Minor", (0, 2, 3, 5, 7, 9, 11)),
    ("Major Pentatonic", (0, 2, 4, 7, 9)),
    ("Minor Pentatonic", (0, 3, 5, 7, 10)),
    ("Blues", (0, 3, 5, 6, 7, 10)),
    ("Whole Tone", (0, 2, 4, 6, 8, 10)),
    ("Diminished", (0, 2, 3, 5, 6, 8, 9, 11)),
    ("Hungarian Minor", (0, 2, 3, 6, 7, 8, 11)),
    ("Hirajoshi", (0, 2, 3, 7, 8)),
    ("Chromatic", tuple(range(12))),
)

# (name, scale steps between rows); 0 means "sequential" (rows continue on)
LAYOUTS = (("4ths", 3), ("3rds", 2), ("Sequent", 0))


def note_name(pitch):
    return "%s%d" % (NOTE_NAMES[pitch % 12], pitch // 12 - 2)


def scale_index(name):
    for i, (n, _) in enumerate(SCALES):
        if n.lower() == (name or "").lower():
            return i
    return 0


def melodic_layout(root, intervals, octave, in_key=True, row_steps=3, columns=8):
    """Return 16 (pitch, role) pairs: index 0-7 top row, 8-15 bottom row.

    role: 'root', 'scale' or 'other' (chromatic notes outside the scale).
    The bottom row starts on the root in the given octave, like Push.
    """
    intervals = tuple(intervals) or (0,)
    base = root % 12 + 12 * octave
    result = [None] * 16
    for row in range(2):  # 0 = bottom, 1 = top
        for col in range(columns):
            if in_key:
                n = len(intervals)
                step_index = col + row * (row_steps if row_steps else columns)
                octs, degree = divmod(step_index, n)
                pitch = base + 12 * octs + intervals[degree]
                role = "root" if degree == 0 else "scale"
            else:
                offset = col + row * (5 if row_steps else columns)
                pitch = base + offset
                rel = (pitch - root) % 12
                role = "root" if rel == 0 else ("scale" if rel in intervals else "other")
            pad = (8 + col) if row == 0 else col
            result[pad] = (pitch, role)
    return [(p, r) if 0 <= p <= 127 else (None, "none") for p, r in result]


def drum_layout(offset):
    """16 drum-rack notes: bottom row offset..offset+7, top row offset+8..+15."""
    out = []
    for pad in range(16):
        row = 1 if pad < 8 else 0
        col = pad % 8
        note = offset + row * 8 + col
        out.append(note if 0 <= note <= 127 else None)
    return out
