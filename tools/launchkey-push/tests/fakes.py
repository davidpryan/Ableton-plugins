"""A tiny fake of the parts of Live's object model the script uses."""


class Obj(object):
    def __init__(self, **kw):
        self.__dict__.update(kw)


class Param(object):
    def __init__(self, name, value=0.5, lo=0.0, hi=1.0, quantized=False):
        self.name, self.value, self.min, self.max = name, value, lo, hi
        self.is_quantized = quantized
        self.is_enabled = True

    def str_for_value(self, v):
        return "%.2f" % v


class Note(object):
    def __init__(self, pitch, start_time, duration, velocity, mute=False):
        self.pitch, self.start_time, self.duration, self.velocity, self.mute = pitch, start_time, duration, velocity, mute
        self.probability = 1.0
        self.velocity_deviation = 0


class Clip(object):
    def __init__(self, length=4.0, midi=True, color=0xFF0000):
        self.length = length
        self.loop_start, self.loop_end = 0.0, length
        self.start_marker, self.end_marker = 0.0, length
        self.is_midi_clip, self.is_audio_clip = midi, not midi
        self.color = color
        self.name = "clip"
        self.is_playing = self.is_triggered = self.is_recording = False
        self.playing_position = 0.0
        self.notes = []
        self.doubled = False
        self.quantized = None

    def get_notes_extended(self, from_pitch, span, from_time, time_span):
        return [n for n in self.notes if from_pitch <= n.pitch < from_pitch + span
                and from_time - 1e-9 <= n.start_time < from_time + time_span - 1e-9]

    def add_new_notes(self, specs):
        for s in specs:
            self.notes.append(Note(s["pitch"], s["start_time"], s["duration"], s["velocity"], s["mute"]))

    def remove_notes_extended(self, from_pitch, span, from_time, time_span):
        gone = self.get_notes_extended(from_pitch, span, from_time, time_span)
        self.notes = [n for n in self.notes if n not in gone]

    def apply_note_modifications(self, notes):
        pass  # notes are edited in place

    def duplicate_loop(self):
        self.doubled = True
        self.loop_end = self.loop_start + 2 * (self.loop_end - self.loop_start)

    def quantize(self, grid, amount):
        self.quantized = (grid, amount)


class Slot(object):
    def __init__(self, track):
        self.track = track
        self.clip = None
        self.fired = 0
        self.fire_kwargs = None
        self.is_triggered = False

    @property
    def has_clip(self):
        return self.clip is not None

    @property
    def is_playing(self):
        return self.clip is not None and self.clip.is_playing

    def fire(self, **kw):
        self.fired += 1
        self.fire_kwargs = kw

    def create_clip(self, length):
        self.clip = Clip(length)

    def delete_clip(self):
        self.clip = None


class DrumPad(object):
    def __init__(self, note):
        self.note = note
        self.name = "Pad %d" % note
        self.chains = [Obj(color=0x00FF00)] if 36 <= note < 52 else []


class DrumRack(object):
    can_have_drum_pads = True
    can_have_chains = True

    def __init__(self):
        self.name = "Drum Rack"
        self.drum_pads = [DrumPad(n) for n in range(128)]
        self.chains = []
        self.parameters = [Param("Device On")] + [Param("Macro %d" % i) for i in range(1, 9)]
        self.view = Obj(selected_drum_pad=self.drum_pads[36], drum_pads_scroll_position=9)


class Track(object):
    def __init__(self, name, scenes=4, midi=True, color=0x3366FF):
        self.name = name
        self.color = color
        self.has_midi_input = midi
        self.can_be_armed = True
        self.arm = self.mute = self.solo = False
        self.implicit_arm = False
        self.clip_slots = [Slot(self) for _ in range(scenes)]
        self.devices = []
        self.stopped = 0
        self.view = Obj(selected_device=None)
        self.mixer_device = Obj(volume=Param("Volume", 0.85), panning=Param("Pan", 0.0, -1.0, 1.0),
                                sends=[Param("A", 0.0), Param("B", 0.0)])

    def stop_all_clips(self):
        self.stopped += 1

    def duplicate_clip_slot(self, index):
        self.clip_slots[index + 1].clip = Clip(self.clip_slots[index].clip.length)
        return index + 1


class Scene(object):
    def __init__(self):
        self.fired = 0

    def fire(self):
        self.fired += 1


class Song(object):
    def __init__(self, n_tracks=10, n_scenes=4):
        self.tracks = [Track("T%d" % i, n_scenes) for i in range(n_tracks)]
        self.visible_tracks = self.tracks
        self.return_tracks = [Obj(name="Reverb"), Obj(name="Delay")]
        self.scenes = [Scene() for _ in range(n_scenes)]
        self.master_track = Obj(mixer_device=Obj(volume=Param("Master", 0.85), cue_volume=Param("Cue", 0.85)))
        first = self.tracks[0] if self.tracks else None
        self.view = Obj(selected_track=first, highlighted_clip_slot=first.clip_slots[0] if first and n_scenes else None,
                        detail_clip=None, selected_scene=self.scenes[0] if self.scenes else None)
        self.view.select_device = lambda d: setattr(self.view.selected_track.view, "selected_device", d)
        self.is_playing = False
        self.tempo = 120.0
        self.swing_amount = 0.0
        self.groove_amount = 1.0
        self.metronome = False
        self.session_record = False
        self.record_mode = False
        self.session_automation_record = False
        self.clip_trigger_quantization = 4
        self.midi_recording_quantization = 0
        self.signature_numerator = self.signature_denominator = 4
        self.root_note = 0
        self.scale_name = "Minor"
        self.can_undo = self.can_redo = True
        self.can_capture_midi = True
        self.log = []

    def start_playing(self):
        self.is_playing = True

    def stop_playing(self):
        self.is_playing = False

    def continue_playing(self):
        self.is_playing = True

    def stop_all_clips(self):
        self.log.append("stop_all")

    def undo(self):
        self.log.append("undo")

    def redo(self):
        self.log.append("redo")

    def tap_tempo(self):
        self.log.append("tap")

    def capture_midi(self):
        self.log.append("capture")

    def duplicate_scene(self, i):
        self.log.append(("dup_scene", i))


class CInstance(object):
    def __init__(self, song):
        self._song = song
        self.sent = []
        self.translations = []
        self.forwarded_notes = []
        self.forwarded_ccs = []
        self.rebuilds = 0
        self.messages = []
        self.note_repeat = Obj(enabled=False, repeat_rate=1.0)
        self.highlight = None

    def song(self):
        return self._song

    def handle(self):
        return 1

    def send_midi(self, msg):
        self.sent.append(msg)

    def request_rebuild_midi_map(self):
        self.rebuilds += 1

    def show_message(self, m):
        self.messages.append(m)

    def log_message(self, m):
        self.messages.append(m)

    def set_note_translation(self, from_note, from_ch, to_note, to_ch):
        self.translations.append((from_note, from_ch, to_note, to_ch))

    def forward_midi_note(self, handle, mm, ch, note):
        self.forwarded_notes.append((ch, note))

    def forward_midi_cc(self, handle, mm, ch, cc):
        self.forwarded_ccs.append((ch, cc))

    def set_session_highlight(self, *args):
        self.highlight = args
