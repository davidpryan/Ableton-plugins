"""LK Mini Push: Push and Move style workflows for the Launchkey Mini MK4.

The script talks to Live through the plain control surface interface
(receive_midi, build_midi_map, update_display) and polls the Live set ten
times a second, sending only LED and display changes. Pads that play notes are
translated by Live itself, so they stay as tight as any MIDI input.
"""

import time

from . import colors as C
from . import lom
from . import protocol as P
from .scales import LAYOUTS, SCALES, drum_layout, melodic_layout, note_name, scale_index

try:  # pragma: no cover - only inside Live
    import Live  # type: ignore
except Exception:  # pragma: no cover
    Live = None

# Pad modes
SESSION = "Session"
NOTES = "Notes"
SEQUENCER = "Sequencer"
MIX = "Mix"
NATIVE = "Native"  # pads handed back to the keyboard (chords, arp, custom)
DAW_CYCLE = (SESSION, SEQUENCER, MIX)

# Encoder modes
DEVICE = "Device"
MIXER = "Mixer"
SENDS = "Sends"
GLOBAL = "Global"
ENC_LAYOUT_TO_MODE = {
    P.ENC_LAYOUT_PLUGIN: DEVICE,
    P.ENC_LAYOUT_MIXER: MIXER,
    P.ENC_LAYOUT_SENDS: SENDS,
    P.ENC_LAYOUT_TRANSPORT: GLOBAL,
}

SESSION_ROW_ROLES = ("Clips", "Stop", "Mute", "Solo", "Arm", "Select")
MIX_ROW_ROLES = ("Mute", "Solo", "Arm", "Stop")
RESOLUTIONS = (("1/16", 0.25), ("1/8", 0.5), ("1/32", 0.125), ("1/4", 1.0),
               ("1/16T", 1.0 / 6.0), ("1/8T", 1.0 / 3.0))
REPEAT_RATES = (("1/4", 1.0), ("1/8", 0.5), ("1/8T", 1.0 / 3.0), ("1/16", 0.25),
                ("1/16T", 1.0 / 6.0), ("1/32", 0.125), ("1/32T", 1.0 / 12.0))
FIXED_LENGTHS = (0, 1, 2, 4, 8, 16)

# Function-held action layer (pad index 0-7 top row, 8-15 bottom row)
ACTIONS = (
    "Undo", "Redo", "Duplicate", "Delete", "Double", "Quantize", "New", "Fixed Len",
    "Metronome", "Tap Tempo", "Session Rec", "Automation", "Capture", "Repeat", "Accent", "Stop All",
)
ACTION_COLORS = (
    C.WHITE, C.WHITE_DIM, C.GREEN, C.RED, C.CYAN, C.LIGHT_BLUE, C.LIME, C.YELLOW,
    C.WHITE, C.WHITE, C.RED, C.RED_DIM, C.PURPLE, C.ORANGE, C.YELLOW, C.RED,
)

TAP_SECONDS = 0.4
DISPLAY_HOLD_SECONDS = 1.2


LAUNCH_Q_NAMES = ("None", "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/2T", "1/4", "1/4T",
                  "1/8", "1/8T", "1/16", "1/16T", "1/32")
REC_Q_NAMES = ("None", "1/4", "1/8", "1/8T", "1/8+T", "1/16", "1/16T", "1/16+T", "1/32")


def _enum_name(names, value):
    try:
        return names[int(value)]
    except Exception:
        return "-"


def clamp(v, lo, hi):
    return lo if v < lo else hi if v > hi else v


def _pad_col_row(pad):
    """pad 0-7 top row, 8-15 bottom row -> (column, row) with row 0 at the top."""
    return pad % 8, pad // 8


class LKMiniPush(object):
    def __init__(self, c_instance, clock=time.monotonic):
        self._c = c_instance
        self._clock = clock
        self.song = c_instance.song()
        # pads / modes
        self.pad_mode = SESSION
        self.enc_mode = DEVICE
        self.shift = False
        self.function = False
        self.function_used = False
        self.held_pads = {}
        self.session_row_role = 0
        self.mix_row_role = 0
        self.track_offset = 0
        self.scene_offset = 0
        # notes
        self.octave = 3
        self.in_key = True
        self.layout = 0
        self.root = 0
        self.scale = 1  # Minor until Live tells us otherwise
        self.drum_offset = 36
        # sequencer
        self.resolution = 0
        self.seq_page = 0
        self.seq_follow = True
        self.seq_pitch = 60
        self.loop_view = False
        self.accent = False
        self.held_steps = {}
        # global
        self.fixed_length = 0
        self.repeat_rate = 3
        self.enc_bank = {DEVICE: 0, MIXER: 0, SENDS: 0, GLOBAL: 0}
        self.device_banks = {}
        self._accum = [0.0] * 8
        self._enum_accum = {}
        self._turned_at = [0.0] * 8
        self._touched = [False] * 8
        self._led = {}
        self._buttons = {}
        self._text = {}
        self._implicit = None
        self._ignore_layout_until = 0.0
        self._translated = False
        self._last_track = None
        self._startup()

    # ------------------------------------------------------------------ Live API
    def disconnect(self):
        self._release_implicit_arm()
        for pad in range(16):
            self._send(P.pad_color(P.PAD_NOTES[pad], 0))
        self._send(P.daw_mode(False))

    def connect_script_instances(self, instanciated_scripts):
        pass

    def application(self):
        return Live.Application.get_application() if Live else None

    def suggest_input_port(self):
        return "Launchkey Mini MK4"

    def suggest_output_port(self):
        return "Launchkey Mini MK4"

    def suggest_map_mode(self, cc_no, channel):
        return -1

    def can_lock_to_devices(self):
        return False

    def lock_to_device(self, device):
        pass

    def unlock_from_device(self, device):
        pass

    def toggle_lock(self):
        pass

    def restore_bank(self, bank):
        pass

    def instance_identifier(self):
        return self._c.instance_identifier() if hasattr(self._c, "instance_identifier") else 0

    def port_settings_changed(self):
        self.refresh_state()

    def refresh_state(self):
        self._led.clear()
        self._buttons.clear()
        self._text.clear()
        self._startup()

    def update_display(self):
        try:
            self.refresh()
        except Exception as e:  # never let a refresh error kill the script
            self._log("refresh error: %r" % (e,))

    def build_midi_map(self, midi_map_handle):
        mm = getattr(Live, "MidiMap", None) if Live else None
        forward_cc = getattr(mm, "forward_midi_cc", None) if mm else None
        forward_note = getattr(mm, "forward_midi_note", None) if mm else None
        handle = self._c.handle()
        if forward_cc is None:
            forward_cc = getattr(self._c, "forward_midi_cc", None)
            forward_note = getattr(self._c, "forward_midi_note", None)
        for ch in (P.BUTTON_CHANNEL, P.FEATURE_CHANNEL, P.ENCODER_CHANNEL):
            for cc in P.BUTTONS + (P.CC_PAD_LAYOUT, P.CC_ENCODER_LAYOUT):
                if ch == P.ENCODER_CHANNEL and cc in P.ENCODER_CCS:
                    continue
                forward_cc(handle, midi_map_handle, ch, cc)
        for cc in P.ENCODER_CCS:
            forward_cc(handle, midi_map_handle, P.ENCODER_CHANNEL, cc)
            forward_cc(handle, midi_map_handle, P.ENCODER_TOUCH_CHANNEL, cc)
        translations = self.pad_translations()
        translate = getattr(self._c, "set_note_translation", None)
        self._translated = bool(translations) and translate is not None
        for pad, note in enumerate(P.PAD_NOTES):
            target = translations.get(pad) if translations else None
            if target is not None and translate is not None:
                translate(note, P.PAD_CHANNEL, target, 0)
            else:
                forward_note(handle, midi_map_handle, P.PAD_CHANNEL, note)

    def receive_midi(self, midi_bytes):
        try:
            self._receive(tuple(midi_bytes))
        except Exception as e:
            self._log("input error: %r" % (e,))

    def _receive(self, msg):
        if not msg or P.is_sysex(msg) or len(msg) < 3:
            return
        status, data1, data2 = msg[0] & 0xF0, msg[1], msg[2]
        channel = msg[0] & 0x0F
        if status in (P.NOTE_ON, P.NOTE_OFF) and channel == P.PAD_CHANNEL and data1 in P.PAD_NOTES:
            pressed = status == P.NOTE_ON and data2 > 0
            self.on_pad(P.PAD_NOTES.index(data1), pressed, data2)
        elif status == P.CC:
            if channel == P.ENCODER_CHANNEL and data1 in P.ENCODER_CCS:
                self.on_encoder(P.ENCODER_CCS.index(data1), data2 - P.RELATIVE_CENTRE)
            elif channel == P.ENCODER_TOUCH_CHANNEL and data1 in P.ENCODER_CCS:
                self._touched[P.ENCODER_CCS.index(data1)] = data2 > 0
            elif data1 == P.CC_PAD_LAYOUT:
                self.on_pad_layout(data2)
            elif data1 == P.CC_ENCODER_LAYOUT:
                self.on_encoder_layout(data2)
            elif data1 in P.BUTTONS:
                self.on_button(data1, data2 > 0)

    # ------------------------------------------------------------------ output
    def _send(self, msg):
        self._c.send_midi(tuple(msg))

    def _log(self, text):
        if hasattr(self._c, "log_message"):
            self._c.log_message("LK Mini Push: " + text)

    def _rebuild(self):
        if hasattr(self._c, "request_rebuild_midi_map"):
            self._c.request_rebuild_midi_map()

    def notify(self, title, text=""):
        self._send(P.configure_display(P.DISPLAY_TEMPORARY, P.ARRANGE_NAME_TEXT, False, False))
        self._send(P.display_text(P.DISPLAY_TEMPORARY, 0, title))
        self._send(P.display_text(P.DISPLAY_TEMPORARY, 1, text, show=True))
        if hasattr(self._c, "show_message"):
            self._c.show_message("%s %s" % (title, text))

    def _startup(self):
        self._send(P.daw_mode(True))
        self._send(P.feature_controls(True))
        self._send(P.feature_cc(P.CC_ENCODER_RELATIVE, 127))
        self._send(P.feature_cc(P.CC_TOUCH_EVENTS, 127))
        self._send(P.feature_cc(P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DAW))
        self._ignore_layout_until = self._clock() + 0.5
        self._send(P.configure_display(P.DISPLAY_STATIONARY, P.ARRANGE_TITLE_NAME_VALUE, False, False))
        for i in range(8):
            self._send(P.configure_display(P.DISPLAY_ENCODER_BASE + i, P.ARRANGE_TITLE_NAME_VALUE))

    # ------------------------------------------------------------------ modes
    def set_pad_mode(self, mode):
        if mode == self.pad_mode:
            return
        self.pad_mode = mode
        self._led.clear()
        self.loop_view = False
        self.held_pads.clear()
        self.held_steps.clear()
        self._rebuild()
        self.notify("Pads", self.pad_mode_label())

    def pad_mode_label(self):
        if self.pad_mode == NOTES:
            return "Drums" if self.drum_rack() is not None else "Notes"
        if self.pad_mode == SEQUENCER:
            return "Steps"
        return self.pad_mode

    def on_pad_layout(self, value):
        if self._clock() < self._ignore_layout_until:
            return
        if value == P.PAD_LAYOUT_DAW:
            if self.pad_mode in DAW_CYCLE:
                i = DAW_CYCLE.index(self.pad_mode)
                self.set_pad_mode(DAW_CYCLE[(i + 1) % len(DAW_CYCLE)])
            else:
                self.set_pad_mode(SESSION)
        elif value == P.PAD_LAYOUT_DRUM:
            # Keep the pads on the DAW layout so they stay ours, and play notes.
            self._send(P.feature_cc(P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DAW))
            self._ignore_layout_until = self._clock() + 0.5
            self._led.clear()
            self.set_pad_mode(NOTES)
        else:
            self.set_pad_mode(NATIVE)

    def on_encoder_layout(self, value):
        mode = ENC_LAYOUT_TO_MODE.get(value)
        if mode and mode != self.enc_mode:
            self.enc_mode = mode
            self._text.clear()
            self.notify("Encoders", mode)

    # ------------------------------------------------------------------ buttons
    def on_button(self, cc, pressed):
        if cc == P.BTN_SHIFT:
            self.shift = pressed
            return
        if cc == P.BTN_FUNCTION:
            return self._on_function(pressed)
        if not pressed:
            return
        if cc == P.BTN_PLAY:
            return self._play()
        if cc == P.BTN_RECORD:
            return self._record()
        if cc in (P.BTN_TRACK_LEFT, P.BTN_TRACK_RIGHT, P.BTN_TRACK_LEFT_SHIFTED, P.BTN_TRACK_RIGHT_SHIFTED):
            direction = -1 if cc in (P.BTN_TRACK_LEFT, P.BTN_TRACK_LEFT_SHIFTED) else 1
            shifted = self.shift or cc in (P.BTN_TRACK_LEFT_SHIFTED, P.BTN_TRACK_RIGHT_SHIFTED)
            return self._track_button(direction, shifted)
        if cc in (P.BTN_UP, P.BTN_DOWN):
            direction = 1 if cc == P.BTN_UP else -1
            if self.shift:
                return self._bank(direction)
            return self._up_down(direction)
        if cc in (P.BTN_ENC_BANK_UP, P.BTN_ENC_BANK_DOWN):
            direction = -1 if cc == P.BTN_ENC_BANK_UP else 1
            if self.shift and self.enc_mode == DEVICE:
                return self._step_device(direction)
            return self._bank(direction)
        if cc == P.BTN_SCENE:
            return self._scene_button()

    def _on_function(self, pressed):
        self.function = pressed
        if pressed:
            self.function_used = False
        else:
            if not self.function_used:
                self._function_tap()
        self._text.clear()
        if self._translated or self.pad_mode == NOTES:
            self._rebuild()

    def _function_tap(self):
        if self.pad_mode == SESSION:
            self.session_row_role = (self.session_row_role + 1) % len(SESSION_ROW_ROLES)
            self.notify("Bottom row", SESSION_ROW_ROLES[self.session_row_role])
        elif self.pad_mode == MIX:
            self.mix_row_role = (self.mix_row_role + 1) % len(MIX_ROW_ROLES)
            self.notify("Bottom row", MIX_ROW_ROLES[self.mix_row_role])
        elif self.pad_mode == NOTES:
            self._toggle_repeat()
        elif self.pad_mode == SEQUENCER:
            self.resolution = (self.resolution + 1) % len(RESOLUTIONS)
            self.notify("Step size", RESOLUTIONS[self.resolution][0])

    def _play(self):
        song = self.song
        if self.shift:
            if song.is_playing:
                song.stop_playing()
            else:
                lom.safe(song.continue_playing)
            return
        if song.is_playing:
            song.stop_playing()
        else:
            song.start_playing()

    def _record(self):
        song = self.song
        if self.shift:
            if lom.safe(lambda: song.can_capture_midi, False):
                song.capture_midi()
                self.notify("Capture MIDI")
            return
        app = self.application()
        arrangement = app is not None and lom.safe(lambda: app.view.is_view_visible("Arranger"), False) \
            and not lom.safe(lambda: app.view.is_view_visible("Session"), True)
        if arrangement:
            song.record_mode = not song.record_mode
        else:
            self._session_record()

    def _session_record(self):
        song = self.song
        track = lom.selected_track(song)
        if self.fixed_length and lom.valid(track) and lom.safe(lambda: track.arm, False):
            slot = self._next_empty_slot(track)
            if slot is not None:
                self._fire_slot(slot, record=True)
                return
        song.session_record = not song.session_record

    def _track_button(self, direction, shifted):
        song = self.song
        tracks = lom.visible_tracks(song)
        if not tracks:
            return
        if shifted and self.enc_mode == DEVICE and self.pad_mode not in (SESSION, MIX):
            return self._step_device(direction)
        if shifted:
            self.track_offset = clamp(self.track_offset + 8 * direction, 0, max(0, len(tracks) - 1))
            self.notify("Tracks", "%d-%d" % (self.track_offset + 1, self.track_offset + 8))
            return
        i = lom.track_index(song, lom.selected_track(song))
        i = clamp((i if i >= 0 else 0) + direction, 0, len(tracks) - 1)
        lom.select_track(song, tracks[i])
        self.notify("Track", lom.safe(lambda: tracks[i].name, ""))

    def _up_down(self, direction):
        song = self.song
        if self.pad_mode in (SESSION, MIX):
            scenes = len(lom.safe(lambda: song.scenes, []) or [])
            self.scene_offset = clamp(self.scene_offset - direction, 0, max(0, scenes - 2))
            self._select_scene(self.scene_offset)
            self.notify("Scenes", "%d-%d" % (self.scene_offset + 1, self.scene_offset + 2))
        elif self.pad_mode == NOTES:
            if self.drum_rack() is not None:
                self.drum_offset = clamp(self.drum_offset + 4 * direction, 0, 112)
                self._sync_drum_offset()
                self.notify("Drum pads", "%s-%s" % (note_name(self.drum_offset), note_name(self.drum_offset + 15)))
            else:
                self.octave = clamp(self.octave + direction, 0, 9)
                self.notify("Octave", str(self.octave - 2))
            self._rebuild()
        elif self.pad_mode == SEQUENCER:
            rack = self.drum_rack()
            if rack is not None:
                pad = lom.safe(lambda: rack.view.selected_drum_pad)
                note = lom.safe(lambda: pad.note, self.drum_offset)
                note = clamp(note + direction, 0, 127)
                pads = lom.safe(lambda: rack.drum_pads, []) or []
                if note < len(pads):
                    lom.safe(lambda: setattr(rack.view, "selected_drum_pad", pads[note]))
                self.notify("Drum pad", lom.safe(lambda: pads[note].name, note_name(note)))
            else:
                self.seq_pitch = self._step_in_scale(self.seq_pitch, direction)
                self.notify("Step note", note_name(self.seq_pitch))

    def _scene_button(self):
        song = self.song
        if self.pad_mode == SEQUENCER:
            self.loop_view = not self.loop_view
            self.notify("Loop" if self.loop_view else "Steps", "pages" if self.loop_view else "")
            return
        if self.shift:
            song.stop_all_clips()
            self.notify("Stop all clips")
            return
        scenes = lom.safe(lambda: song.scenes, []) or []
        if self.scene_offset < len(scenes):
            scenes[self.scene_offset].fire()
            self._select_scene(self.scene_offset)

    def _select_scene(self, index):
        scenes = lom.safe(lambda: self.song.scenes, []) or []
        if 0 <= index < len(scenes):
            lom.safe(lambda: setattr(self.song.view, "selected_scene", scenes[index]))

    def _bank(self, direction):
        mode = self.enc_mode
        if mode == DEVICE:
            device = lom.selected_device(self.song)
            banks = self._banks_for(device)
            if not banks:
                return
            key = self._device_key(device)
            bank = clamp(self.device_banks.get(key, 0) + direction, 0, len(banks) - 1)
            self.device_banks[key] = bank
            self.notify(lom.safe(lambda: device.name, "Device"), banks[bank][0])
        else:
            limits = {MIXER: 2, SENDS: max(1, len(lom.safe(lambda: self.song.return_tracks, []) or [])), GLOBAL: 2}
            self.enc_bank[mode] = clamp(self.enc_bank[mode] + direction, 0, limits[mode] - 1)
            self.notify(mode, self._enc_bank_name())
        self._text.clear()

    def _step_device(self, direction):
        track = lom.selected_track(self.song)
        if not lom.valid(track):
            return
        devices = list(lom.walk_devices(lom.safe(lambda: track.devices, [])))
        if not devices:
            return
        current = lom.selected_device(self.song)
        i = 0
        for n, d in enumerate(devices):
            if d == current:
                i = n
        i = clamp(i + direction, 0, len(devices) - 1)
        lom.safe(lambda: self.song.view.select_device(devices[i]))
        self.notify("Device", lom.safe(lambda: devices[i].name, ""))
        self._text.clear()

    # ------------------------------------------------------------------ pads
    def on_pad(self, pad, pressed, velocity):
        if pressed:
            self.held_pads[pad] = self._clock()
        else:
            self.held_pads.pop(pad, None)
        if self.function:
            if pressed:
                self.function_used = True
                self.run_action(pad)
            return
        if self.pad_mode == SESSION:
            if pressed:
                self._session_pad(pad)
        elif self.pad_mode == MIX:
            if pressed:
                self._mix_pad(pad)
        elif self.pad_mode == SEQUENCER:
            if self.loop_view:
                self._loop_pad(pad, pressed)
            else:
                self._step_pad(pad, pressed)

    def ring_tracks(self):
        tracks = lom.visible_tracks(self.song)
        return [tracks[i] if i < len(tracks) else None for i in range(self.track_offset, self.track_offset + 8)]

    def _session_pad(self, pad):
        col, row = _pad_col_row(pad)
        track = self.ring_tracks()[col]
        if not lom.valid(track):
            return
        if row == 1 and self.session_row_role != 0:
            return self._track_role(track, SESSION_ROW_ROLES[self.session_row_role])
        slots = lom.safe(lambda: track.clip_slots, []) or []
        scene = self.scene_offset + row
        if scene >= len(slots):
            return
        slot = slots[scene]
        lom.safe(lambda: setattr(self.song.view, "highlighted_clip_slot", slot))
        if slot.has_clip:
            slot.fire()
        elif lom.safe(lambda: track.arm, False) or lom.safe(lambda: track.implicit_arm, False):
            self._fire_slot(slot, record=True)
        else:
            lom.safe(track.stop_all_clips)

    def _fire_slot(self, slot, record=False):
        if record and self.fixed_length:
            length = self.fixed_length * lom.beats_per_bar(self.song)
            try:
                slot.fire(record_length=length)
                return
            except Exception:
                pass
        slot.fire()

    def _track_role(self, track, role):
        if role == "Stop":
            lom.safe(track.stop_all_clips)
        elif role == "Mute":
            lom.safe(lambda: setattr(track, "mute", not track.mute))
        elif role == "Solo":
            lom.safe(lambda: setattr(track, "solo", not track.solo))
        elif role == "Arm":
            if lom.can_arm(track):
                track.arm = not track.arm
        elif role == "Select":
            lom.select_track(self.song, track)

    def _mix_pad(self, pad):
        col, row = _pad_col_row(pad)
        track = self.ring_tracks()[col]
        if not lom.valid(track):
            return
        if row == 0:
            lom.select_track(self.song, track)
        else:
            self._track_role(track, MIX_ROW_ROLES[self.mix_row_role])

    # ------------------------------------------------------------------ notes
    def drum_rack(self):
        return lom.find_drum_rack(lom.selected_track(self.song))

    def _sync_scale_from_live(self):
        song = self.song
        before = (self.root, self.scale)
        self._read_scale(song)
        if (self.root, self.scale) != before and self.pad_mode == NOTES:
            self._rebuild()

    def _read_scale(self, song):
        root = lom.safe(lambda: song.root_note)
        if isinstance(root, int):
            self.root = root % 12
        name = lom.safe(lambda: song.scale_name)
        if isinstance(name, str) and name:
            idx = scale_index(name)
            if SCALES[idx][0].lower() == name.lower():
                self.scale = idx

    def scale_intervals(self):
        return SCALES[self.scale][1]

    def note_layout(self):
        return melodic_layout(self.root, self.scale_intervals(), self.octave, self.in_key, LAYOUTS[self.layout][1])

    def _sync_drum_offset(self):
        rack = self.drum_rack()
        if rack is not None:
            lom.safe(lambda: setattr(rack.view, "drum_pads_scroll_position", self.drum_offset // 4))

    def pad_translations(self):
        """{pad: midi note} for pads Live should turn into notes, else {}."""
        if self.pad_mode != NOTES or self.function:
            return {}
        if self.drum_rack() is not None:
            return {i: n for i, n in enumerate(drum_layout(self.drum_offset)) if n is not None}
        return {i: p for i, (p, _) in enumerate(self.note_layout()) if p is not None}

    def _step_in_scale(self, pitch, direction):
        intervals = self.scale_intervals()
        p = pitch
        for _ in range(12):
            p = clamp(p + direction, 0, 127)
            if (p - self.root) % 12 in intervals:
                return p
        return clamp(pitch + direction, 0, 127)

    def _toggle_repeat(self):
        nr = getattr(self._c, "note_repeat", None)
        if nr is None:
            self.notify("Note repeat", "n/a")
            return
        nr.enabled = not nr.enabled
        if nr.enabled:
            nr.repeat_rate = REPEAT_RATES[self.repeat_rate][1]
        self.notify("Note repeat", "%s %s" % ("On" if nr.enabled else "Off", REPEAT_RATES[self.repeat_rate][0]))

    # ------------------------------------------------------------------ sequencer
    def step_length(self):
        return RESOLUTIONS[self.resolution][1]

    def seq_note(self):
        rack = self.drum_rack()
        if rack is not None:
            pad = lom.safe(lambda: rack.view.selected_drum_pad)
            note = lom.safe(lambda: pad.note)
            return note if isinstance(note, int) else self.drum_offset
        return self.seq_pitch

    def seq_clip(self, create=False):
        clip = lom.target_clip(self.song)
        if lom.valid(clip) and lom.safe(lambda: clip.is_midi_clip, False):
            return clip
        if not create:
            return None
        track = lom.selected_track(self.song)
        if not lom.is_midi_track(track):
            self.notify("Steps", "Pick a MIDI track")
            return None
        slot = lom.highlighted_slot(self.song)
        if not lom.valid(slot) or slot.has_clip or lom.slot_index(track, slot) < 0:
            slot = self._next_empty_slot(track)
        if slot is None:
            return None
        bars = self.fixed_length or 1
        slot.create_clip(bars * lom.beats_per_bar(self.song))
        lom.safe(lambda: setattr(self.song.view, "highlighted_clip_slot", slot))
        self.notify("New clip", "%d bar%s" % (bars, "" if bars == 1 else "s"))
        return slot.clip

    def _next_empty_slot(self, track):
        slots = lom.safe(lambda: track.clip_slots, []) or []
        current = lom.slot_index(track, lom.highlighted_slot(self.song))
        for i in list(range(max(current, 0), len(slots))) + list(range(0, max(current, 0))):
            if not slots[i].has_clip:
                return slots[i]
        return None

    def step_time(self, pad, clip):
        step = self.seq_page * 16 + pad
        return lom.safe(lambda: clip.loop_start, 0.0) + step * self.step_length()

    def notes_at(self, clip, pitch, start, span):
        notes = lom.safe(lambda: clip.get_notes_extended(pitch, 1, start, span), []) or []
        return list(notes)

    def _step_pad(self, pad, pressed):
        if pressed:
            clip = self.seq_clip(create=True)
            if clip is None:
                return
            pitch, start, span = self.seq_note(), self.step_time(pad, clip), self.step_length()
            existed = bool(self.notes_at(clip, pitch, start, span))
            if not existed:
                velocity = 127 if self.accent else 100
                self._add_note(clip, pitch, start, span, velocity)
            self.held_steps[pad] = {"at": self._clock(), "existed": existed, "edited": False}
        else:
            info = self.held_steps.pop(pad, None)
            if not info or not info["existed"] or info["edited"]:
                return
            if self._clock() - info["at"] > TAP_SECONDS * 2:
                return
            clip = self.seq_clip()
            if clip is not None:
                start = self.step_time(pad, clip)
                lom.safe(lambda: clip.remove_notes_extended(self.seq_note(), 1, start, self.step_length()))

    def _add_note(self, clip, pitch, start, duration, velocity):
        spec_type = getattr(getattr(Live, "Clip", None), "MidiNoteSpecification", None) if Live else None
        if spec_type is not None:
            spec = spec_type(pitch=pitch, start_time=start, duration=duration, velocity=velocity, mute=False)
        else:
            spec = dict(pitch=pitch, start_time=start, duration=duration, velocity=velocity, mute=False)
        clip.add_new_notes((spec,))

    def _loop_pad(self, pad, pressed):
        clip = self.seq_clip()
        if not pressed or clip is None:
            return
        page_len = 16 * self.step_length()
        others = [p for p in self.held_pads if p != pad]
        if others:
            first, last = sorted((others[0], pad))
            self._set_loop(clip, first * page_len, (last + 1) * page_len)
            self.notify("Loop", "pages %d-%d" % (first + 1, last + 1))
            return
        self.seq_page = pad
        self.seq_follow = False
        loop_start = lom.safe(lambda: clip.loop_start, 0.0)
        loop_end = lom.safe(lambda: clip.loop_end, page_len)
        page_end = loop_start + (pad + 1) * page_len
        if page_end > loop_end + 1e-6:
            self._set_loop(clip, loop_start, page_end)
            self.notify("Loop", "%d pages" % (pad + 1))
        else:
            self.notify("Page", str(pad + 1))

    def _set_loop(self, clip, start, end):
        if start >= lom.safe(lambda: clip.loop_end, 0.0):
            clip.loop_end = end
            clip.loop_start = start
        else:
            clip.loop_start = start
            clip.loop_end = end
        lom.safe(lambda: setattr(clip, "end_marker", max(end, clip.end_marker)))

    # ------------------------------------------------------------------ actions
    def run_action(self, pad):
        name = ACTIONS[pad]
        song = self.song
        clip = lom.target_clip(song)
        track = lom.selected_track(song)
        slot = lom.highlighted_slot(song)
        if name == "Undo":
            if lom.safe(lambda: song.can_undo, True):
                song.undo()
        elif name == "Redo":
            if lom.safe(lambda: song.can_redo, True):
                song.redo()
        elif name == "Duplicate":
            index = lom.slot_index(track, slot) if lom.valid(track) else -1
            if index >= 0 and lom.safe(lambda: slot.has_clip, False):
                new_index = lom.safe(lambda: track.duplicate_clip_slot(index), index + 1)
                slots = track.clip_slots
                if isinstance(new_index, int) and 0 <= new_index < len(slots):
                    song.view.highlighted_clip_slot = slots[new_index]
            else:
                scene = lom.safe(lambda: list(song.scenes).index(song.view.selected_scene), 0)
                song.duplicate_scene(scene)
        elif name == "Delete":
            if self.pad_mode == SEQUENCER and clip is not None and lom.safe(lambda: clip.is_midi_clip, False):
                clip.remove_notes_extended(self.seq_note(), 1, 0.0, max(clip.length, clip.loop_end) + 1)
                name = "Clear notes"
            elif lom.valid(slot) and slot.has_clip:
                slot.delete_clip()
        elif name == "Double":
            if clip is not None and lom.safe(lambda: clip.is_midi_clip, False):
                clip.duplicate_loop()
        elif name == "Quantize":
            if clip is not None:
                grid = lom.safe(lambda: song.midi_recording_quantization, 0) or self._sixteenth()
                clip.quantize(grid, 1.0)
        elif name == "New":
            if lom.valid(track):
                empty = self._next_empty_slot(track)
                if empty is not None:
                    song.view.highlighted_clip_slot = empty
                    if lom.is_midi_track(track):
                        empty.create_clip((self.fixed_length or 1) * lom.beats_per_bar(song))
        elif name == "Fixed Len":
            i = FIXED_LENGTHS.index(self.fixed_length) if self.fixed_length in FIXED_LENGTHS else 0
            self.fixed_length = FIXED_LENGTHS[(i + 1) % len(FIXED_LENGTHS)]
            return self.notify("Fixed length", "%d bars" % self.fixed_length if self.fixed_length else "Off")
        elif name == "Metronome":
            song.metronome = not song.metronome
        elif name == "Tap Tempo":
            song.tap_tempo()
            return self.notify("Tempo", "%.1f" % song.tempo)
        elif name == "Session Rec":
            self._session_record()
        elif name == "Automation":
            song.session_automation_record = not song.session_automation_record
        elif name == "Capture":
            if lom.safe(lambda: song.can_capture_midi, False):
                song.capture_midi()
        elif name == "Repeat":
            return self._toggle_repeat()
        elif name == "Accent":
            self.accent = not self.accent
            return self.notify("Accent", "On" if self.accent else "Off")
        elif name == "Stop All":
            song.stop_all_clips()
        self.notify(name)

    def _sixteenth(self):
        rq = getattr(getattr(Live, "Song", None), "RecordingQuantization", None) if Live else None
        return getattr(rq, "rec_q_sixtenth", 5) if rq is not None else 5

    # ------------------------------------------------------------------ encoders
    def on_encoder(self, index, delta):
        self._turned_at[index] = self._clock()
        if self.function:
            self.function_used = True
            return self._setup_encoder(index, delta)
        if self.pad_mode == SEQUENCER and self.held_steps:
            return self._step_edit_encoder(index, delta)
        target = self.encoder_targets()[index]
        if target is None:
            return
        getter, setter = target[3], target[4]
        if setter is not None:
            setter(delta)
        elif getter is not None:
            self._nudge_param(index, getter(), delta)

    def _nudge_param(self, index, param, delta):
        if not lom.valid(param) or not lom.safe(lambda: param.is_enabled, True):
            return
        lo, hi = param.min, param.max
        if lom.safe(lambda: param.is_quantized, False):
            self._accum[index] += delta
            if abs(self._accum[index]) >= 3:
                step = 1 if self._accum[index] > 0 else -1
                self._accum[index] = 0
                param.value = clamp(param.value + step, lo, hi)
            return
        fine = 0.25 if self.shift else 1.0
        param.value = clamp(param.value + delta * (hi - lo) / 128.0 * fine, lo, hi)

    def _enc_bank_name(self):
        mode = self.enc_mode
        bank = self.enc_bank[mode]
        if mode == MIXER:
            return ("Volume", "Pan")[bank]
        if mode == SENDS:
            returns = lom.safe(lambda: self.song.return_tracks, []) or []
            return "Send " + (lom.safe(lambda: returns[bank].name, chr(65 + bank)) if bank < len(returns) else chr(65 + bank))
        if mode == GLOBAL:
            return ("Global", "Clip")[bank]
        return ""

    def encoder_targets(self):
        """8 entries of (title, name, value_text, param_getter, delta_setter) or None."""
        song = self.song
        out = [None] * 8
        mode = self.enc_mode
        if mode == DEVICE:
            device = lom.selected_device(song)
            banks = self._banks_for(device)
            if banks:
                bank = clamp(self.device_banks.get(self._device_key(device), 0), 0, len(banks) - 1)
                title = "%s: %s" % (lom.safe(lambda: device.name, ""), banks[bank][0])
                for i, p in enumerate(banks[bank][1][:8]):
                    if lom.valid(p):
                        out[i] = (title, lom.safe(lambda: p.name, ""), lom.param_text(p), (lambda p=p: p), None)
            return out
        if mode in (MIXER, SENDS):
            bank = self.enc_bank[mode]
            title = self._enc_bank_name()
            for i, track in enumerate(self.ring_tracks()):
                if not lom.valid(track):
                    continue
                mixer = track.mixer_device
                if mode == MIXER:
                    param = mixer.volume if bank == 0 else mixer.panning
                else:
                    sends = lom.safe(lambda: mixer.sends, []) or []
                    param = sends[bank] if bank < len(sends) else None
                if lom.valid(param):
                    out[i] = (title, track.name, lom.param_text(param), (lambda p=param: p), None)
            return out
        # GLOBAL
        bank = self.enc_bank[GLOBAL]
        if bank == 0:
            track = lom.selected_track(song)
            master = lom.safe(lambda: song.master_track.mixer_device)
            entries = [
                ("Tempo", "%.2f" % song.tempo, None, self._delta_tempo),
                ("Swing", "%d%%" % round(lom.safe(lambda: song.swing_amount, 0.0) * 100), None,
                 self._delta_attr(song, "swing_amount", 0.0, 1.0, 0.01)),
                ("Master", lom.param_text(lom.safe(lambda: master.volume)), (lambda: master.volume), None),
                ("Cue", lom.param_text(lom.safe(lambda: master.cue_volume)), (lambda: master.cue_volume), None),
                ("Trk Vol", lom.param_text(lom.safe(lambda: track.mixer_device.volume)),
                 (lambda: track.mixer_device.volume), None),
                ("Trk Pan", lom.param_text(lom.safe(lambda: track.mixer_device.panning)),
                 (lambda: track.mixer_device.panning), None),
                ("Groove", "%d%%" % round(lom.safe(lambda: song.groove_amount, 0.0) * 100), None,
                 self._delta_attr(song, "groove_amount", 0.0, 1.3125, 0.01)),
                ("Launch Q", _enum_name(LAUNCH_Q_NAMES, lom.safe(lambda: song.clip_trigger_quantization)), None,
                 self._delta_enum(song, "clip_trigger_quantization", 0, 13)),
            ]
            title = "Global"
        else:
            clip = lom.target_clip(song)
            title = lom.safe(lambda: clip.name, "") or "Clip"
            if clip is None:
                return out
            audio = lom.safe(lambda: clip.is_audio_clip, False)
            entries = [
                ("Loop Pos", "%.2f" % clip.loop_start, None, self._delta_loop_pos(clip)),
                ("Loop Len", "%.2f" % (clip.loop_end - clip.loop_start), None, self._delta_loop_len(clip)),
                ("Start", "%.2f" % lom.safe(lambda: clip.start_marker, 0.0), None,
                 self._delta_attr(clip, "start_marker", -1e6, 1e6, 0.25)),
                ("Transpose", str(lom.safe(lambda: clip.pitch_coarse, "-")) if audio else "-", None,
                 self._delta_attr(clip, "pitch_coarse", -48, 48, 1, integer=True) if audio else None),
                ("Detune", str(lom.safe(lambda: clip.pitch_fine, "-")) if audio else "-", None,
                 self._delta_attr(clip, "pitch_fine", -50, 49, 1, integer=True) if audio else None),
                ("Gain", lom.safe(lambda: clip.gain_display_string, "-") if audio else "-", None,
                 self._delta_attr(clip, "gain", 0.0, 1.0, 0.005) if audio else None),
                ("Repeat", REPEAT_RATES[self.repeat_rate][0], None, self._delta_repeat_rate),
                ("Rec Q", _enum_name(REC_Q_NAMES, lom.safe(lambda: song.midi_recording_quantization)), None,
                 self._delta_enum(song, "midi_recording_quantization", 0, 8)),
            ]
        for i, (name, value, getter, setter) in enumerate(entries):
            out[i] = (title, name, value, getter, setter)
        return out

    def _delta_tempo(self, delta):
        step = 0.1 if self.shift else 1.0
        self.song.tempo = clamp(self.song.tempo + delta * step, 20.0, 999.0)

    def _delta_attr(self, obj, attr, lo, hi, step, integer=False):
        def apply(delta):
            value = getattr(obj, attr) + delta * step
            value = clamp(value, lo, hi)
            setattr(obj, attr, int(round(value)) if integer else value)
        return apply

    def _delta_enum(self, obj, attr, lo, hi):
        def apply(delta):
            acc = self._enum_accum.get(attr, 0) + delta
            if abs(acc) < 3:
                self._enum_accum[attr] = acc
                return
            self._enum_accum[attr] = 0
            current = getattr(obj, attr)
            value = clamp(int(current) + (1 if acc > 0 else -1), lo, hi)
            values = getattr(type(current), "values", None)  # Live's Boost.Python enums
            setattr(obj, attr, values[value] if isinstance(values, dict) and value in values else value)
        return apply

    def _delta_loop_pos(self, clip):
        def apply(delta):
            step = self.step_length() * (1 if self.shift else 4)
            length = clip.loop_end - clip.loop_start
            start = max(0.0, clip.loop_start + (step if delta > 0 else -step))
            self._set_loop(clip, start, start + length)
        return apply

    def _delta_loop_len(self, clip):
        def apply(delta):
            step = self.step_length() * (1 if self.shift else 4)
            end = max(clip.loop_start + step, clip.loop_end + (step if delta > 0 else -step))
            self._set_loop(clip, clip.loop_start, end)
        return apply

    def _delta_repeat_rate(self, delta):
        self.repeat_rate = clamp(self.repeat_rate + (1 if delta > 0 else -1), 0, len(REPEAT_RATES) - 1)
        nr = getattr(self._c, "note_repeat", None)
        if nr is not None:
            nr.repeat_rate = REPEAT_RATES[self.repeat_rate][1]

    # Function + encoders: setup page (scale, layout, sequencer)
    def setup_targets(self):
        nr = getattr(self._c, "note_repeat", None)
        return [
            ("Root", note_name(self.root + 24)[:-1], self._set_root),
            ("Scale", SCALES[self.scale][0], self._set_scale),
            ("Layout", LAYOUTS[self.layout][0], self._set_layout),
            ("Keys", "In key" if self.in_key else "Chromatic", self._set_in_key),
            ("Repeat", "%s %s" % (REPEAT_RATES[self.repeat_rate][0], "on" if nr is not None and nr.enabled else "off"),
             self._delta_repeat_rate),
            ("Fixed Len", "%d bars" % self.fixed_length if self.fixed_length else "Off", self._set_fixed_length),
            ("Step Size", RESOLUTIONS[self.resolution][0], self._set_resolution),
            ("Follow", "On" if self.seq_follow else "Off", self._set_follow),
        ]

    def _setup_encoder(self, index, delta):
        self._accum[index] += delta
        if abs(self._accum[index]) < 2:
            return
        step = 1 if self._accum[index] > 0 else -1
        self._accum[index] = 0
        self.setup_targets()[index][2](step)
        self._rebuild()

    def _set_root(self, step):
        self.root = (self.root + step) % 12
        lom.safe(lambda: setattr(self.song, "root_note", self.root))

    def _set_scale(self, step):
        self.scale = (self.scale + step) % len(SCALES)
        lom.safe(lambda: setattr(self.song, "scale_name", SCALES[self.scale][0]))

    def _set_layout(self, step):
        self.layout = (self.layout + step) % len(LAYOUTS)

    def _set_in_key(self, step):
        self.in_key = not self.in_key

    def _set_fixed_length(self, step):
        i = FIXED_LENGTHS.index(self.fixed_length) if self.fixed_length in FIXED_LENGTHS else 0
        self.fixed_length = FIXED_LENGTHS[clamp(i + step, 0, len(FIXED_LENGTHS) - 1)]

    def _set_resolution(self, step):
        self.resolution = (self.resolution + step) % len(RESOLUTIONS)

    def _set_follow(self, step):
        self.seq_follow = not self.seq_follow

    # Hold step(s) + encoders: per-step note editing (Push / Move style)
    STEP_PARAMS = ("Velocity", "Length", "Nudge", "Chance", "Vel Range", "Pitch", "Mute", "")

    def held_notes(self, clip):
        notes = []
        for pad in sorted(self.held_steps):
            start = self.step_time(pad, clip)
            notes.extend(self.notes_at(clip, self.seq_note(), start, self.step_length()))
        return notes

    def _step_edit_encoder(self, index, delta):
        clip = self.seq_clip()
        if clip is None:
            return
        for info in self.held_steps.values():
            info["edited"] = True
        notes = lom.safe(lambda: clip.get_notes_extended(0, 128, 0.0, max(clip.length, clip.loop_end) + 1), []) or []
        held = {(round(n.start_time, 6), n.pitch) for n in self.held_notes(clip)}
        if not held:
            return
        step = self.step_length()
        changed = False
        for n in notes:
            if (round(n.start_time, 6), n.pitch) not in held:
                continue
            changed = True
            if index == 0:
                n.velocity = clamp(n.velocity + delta, 1, 127)
            elif index == 1:
                n.duration = max(step / 8.0, n.duration + delta * step / 4.0)
            elif index == 2:
                n.start_time = max(0.0, n.start_time + delta * step / 16.0)
            elif index == 3:
                n.probability = clamp(round(n.probability + delta * 0.01, 2), 0.0, 1.0)
            elif index == 4:
                n.velocity_deviation = clamp(n.velocity_deviation + delta, -127, 127)
            elif index == 5 and self.drum_rack() is None:
                n.pitch = clamp(n.pitch + delta, 0, 127)
            elif index == 6:
                n.mute = delta > 0
        if changed:
            clip.apply_note_modifications(notes)

    def step_edit_values(self, clip):
        notes = self.held_notes(clip) if clip is not None else []
        if not notes:
            return ["-"] * 8
        n = notes[0]
        return [
            str(n.velocity), "%.2f" % n.duration, "%+.3f" % (n.start_time - round(n.start_time / self.step_length()) * self.step_length()),
            "%d%%" % round(lom.safe(lambda: n.probability, 1.0) * 100), "%+d" % lom.safe(lambda: n.velocity_deviation, 0),
            note_name(n.pitch), "Muted" if n.mute else "On", "",
        ]

    # ------------------------------------------------------------------ helpers
    def _device_key(self, device):
        return lom.safe(lambda: device._live_ptr, None) or id(device)

    def _banks_for(self, device):
        return lom.device_banks(device) if lom.valid(device) else []

    def _release_implicit_arm(self):
        if self._implicit is not None:
            lom.safe(lambda: setattr(self._implicit, "implicit_arm", False))
            self._implicit = None

    def _auto_arm(self):
        track = lom.selected_track(self.song)
        wants = self.pad_mode in (NOTES, SEQUENCER) and lom.can_arm(track) and lom.is_midi_track(track)
        if not wants:
            self._release_implicit_arm()
            return
        if track != self._implicit:
            self._release_implicit_arm()
            try:
                track.implicit_arm = True
                self._implicit = track
            except Exception:
                pass

    def _follow_selection(self):
        song = self.song
        track = lom.selected_track(song)
        if track == self._last_track:
            return
        self._last_track = track
        i = lom.track_index(song, track)
        if i >= 0 and not (self.track_offset <= i < self.track_offset + 8):
            self.track_offset = (i // 8) * 8
        rack = self.drum_rack()
        if rack is not None:
            pos = lom.safe(lambda: rack.view.drum_pads_scroll_position)
            if isinstance(pos, int):
                self.drum_offset = clamp(pos * 4, 0, 112)
        if self.pad_mode == NOTES or self.pad_mode == SEQUENCER:
            self._rebuild()

    # ------------------------------------------------------------------ refresh
    def refresh(self):
        self._sync_scale_from_live()
        self._follow_selection()
        self._auto_arm()
        if self.pad_mode == SEQUENCER and self.seq_follow and not self.held_steps and not self.loop_view:
            clip = self.seq_clip()
            if clip is not None and lom.safe(lambda: clip.is_playing, False):
                step = self._playing_step(clip)
                if step is not None:
                    self.seq_page = step // 16
        if hasattr(self._c, "set_session_highlight"):
            lom.safe(lambda: self._c.set_session_highlight(self.track_offset, self.scene_offset, 8, 2, False))
        if self.pad_mode != NATIVE:
            for pad, state in enumerate(self.pad_states()):
                self._set_pad(pad, state)
        self._update_buttons()
        self._update_displays()

    def _set_pad(self, pad, state):
        if self._led.get(pad) == state:
            return
        previous = self._led.get(pad)
        self._led[pad] = state
        note = P.PAD_NOTES[pad]
        kind = state[0]
        if kind == "rgb":
            if previous is None or previous[0] != "rgb":
                self._send(P.pad_color(note, 0))
            self._send(P.pad_rgb(note, state[1]))
        elif kind == "pulse":
            self._send(P.pad_color(note, state[1], P.LED_PULSE))
        elif kind == "flash":
            self._send(P.pad_color(note, 0))
            self._send(P.pad_color(note, state[1], P.LED_FLASH))
        else:
            self._send(P.pad_color(note, state[1]))

    def pad_states(self):
        if self.function:
            return [("pal", ACTION_COLORS[i]) for i in range(16)]
        if self.pad_mode == SESSION:
            return self._session_states()
        if self.pad_mode == MIX:
            return self._mix_states()
        if self.pad_mode == NOTES:
            return self._note_states()
        return self._loop_states() if self.loop_view else self._step_states()

    def _track_rgb(self, track):
        return C.int_to_rgb(lom.safe(lambda: track.color, 0xFFFFFF))

    def _slot_state(self, track, slot):
        if not lom.valid(slot):
            return ("pal", 0)
        if slot.has_clip:
            clip = slot.clip
            rgb = C.int_to_rgb(lom.safe(lambda: clip.color, 0xFFFFFF))
            if lom.safe(lambda: clip.is_recording, False):
                return ("pulse", C.RED)
            if lom.safe(lambda: clip.is_triggered, False):
                return ("flash", C.nearest_palette(rgb))
            if lom.safe(lambda: clip.is_playing, False):
                return ("pulse", C.nearest_palette(rgb))
            return ("rgb", rgb)
        if lom.safe(lambda: slot.is_triggered, False):
            return ("flash", C.RED if lom.safe(lambda: track.arm, False) else C.GREEN)
        if lom.safe(lambda: track.arm, False) or lom.safe(lambda: track.implicit_arm, False):
            return ("rgb", C.RGB_RED_DIM)
        return ("pal", 0)

    def _role_state(self, track, role):
        if not lom.valid(track):
            return ("pal", 0)
        if role == "Stop":
            playing = any(lom.safe(lambda s=s: s.is_playing, False) for s in lom.safe(lambda: track.clip_slots, []) or [])
            return ("pal", C.RED if playing else C.RED_DIM)
        if role == "Mute":
            return ("pal", C.YELLOW_DIM if track.mute else C.YELLOW)
        if role == "Solo":
            return ("pal", C.BLUE if track.solo else C.BLUE_DIM)
        if role == "Arm":
            if not lom.can_arm(track):
                return ("pal", 0)
            return ("pal", C.RED if track.arm else C.RED_DIM)
        if role == "Select":
            selected = track == lom.selected_track(self.song)
            return ("rgb", C.RGB_WHITE) if selected else ("rgb", C.dim(self._track_rgb(track)))
        return ("pal", 0)

    def _session_states(self):
        out = []
        tracks = self.ring_tracks()
        for pad in range(16):
            col, row = _pad_col_row(pad)
            track = tracks[col]
            if not lom.valid(track):
                out.append(("pal", 0))
                continue
            if row == 1 and self.session_row_role != 0:
                out.append(self._role_state(track, SESSION_ROW_ROLES[self.session_row_role]))
                continue
            slots = lom.safe(lambda: track.clip_slots, []) or []
            scene = self.scene_offset + row
            out.append(self._slot_state(track, slots[scene] if scene < len(slots) else None))
        return out

    def _mix_states(self):
        out = []
        tracks = self.ring_tracks()
        for pad in range(16):
            col, row = _pad_col_row(pad)
            track = tracks[col]
            if row == 0:
                out.append(self._role_state(track, "Select"))
            else:
                out.append(self._role_state(track, MIX_ROW_ROLES[self.mix_row_role]))
        return out

    def _note_states(self):
        track = lom.selected_track(self.song)
        rgb = self._track_rgb(track)
        rack = self.drum_rack()
        out = []
        if rack is not None:
            pads = lom.safe(lambda: rack.drum_pads, []) or []
            selected = lom.safe(lambda: rack.view.selected_drum_pad)
            for note in drum_layout(self.drum_offset):
                if note is None or note >= len(pads):
                    out.append(("pal", 0))
                    continue
                pad = pads[note]
                chains = lom.safe(lambda: pad.chains, []) or []
                if pad == selected:
                    out.append(("rgb", C.RGB_WHITE))
                elif chains:
                    chain_color = lom.safe(lambda: chains[0].color, 0)
                    out.append(("rgb", C.int_to_rgb(chain_color) if chain_color else rgb))
                else:
                    out.append(("rgb", C.RGB_WHITE_DIM if (note // 4) % 2 else (20, 20, 30)))
            return out
        for pitch, role in self.note_layout():
            if pitch is None:
                out.append(("pal", 0))
            elif role == "root":
                out.append(("rgb", rgb))
            elif role == "scale":
                out.append(("rgb", C.RGB_WHITE_DIM))
            else:
                out.append(("pal", 0))
        return out

    def _playing_step(self, clip):
        if not lom.safe(lambda: clip.is_playing, False):
            return None
        pos = lom.safe(lambda: clip.playing_position, None)
        if pos is None:
            return None
        return int((pos - lom.safe(lambda: clip.loop_start, 0.0)) / self.step_length() + 1e-6)

    def _step_states(self):
        clip = self.seq_clip()
        track = lom.selected_track(self.song)
        rgb = self._track_rgb(track)
        if clip is None:
            return [("rgb", C.RGB_WHITE_DIM) if pad % 4 == 0 else ("pal", 0) for pad in range(16)]
        step = self.step_length()
        page_start = self.step_time(0, clip)
        loop_end = lom.safe(lambda: clip.loop_end, page_start + 16 * step)
        notes = self.notes_at(clip, self.seq_note(), page_start, 16 * step)
        occupied = {}
        for n in notes:
            idx = int((n.start_time - page_start) / step + 1e-6)
            occupied[idx] = max(occupied.get(idx, 0), n.velocity)
        playing = self._playing_step(clip)
        out = []
        for pad in range(16):
            absolute = self.seq_page * 16 + pad
            t = page_start + pad * step
            if playing is not None and absolute == playing:
                out.append(("rgb", C.RGB_WHITE))
            elif pad in occupied:
                vel = occupied[pad]
                out.append(("rgb", C.scale_rgb(rgb, 0.35 + 0.65 * vel / 127.0)))
            elif t >= loop_end - 1e-6:
                out.append(("pal", 0))
            else:
                out.append(("rgb", C.RGB_WHITE_DIM if pad % 4 == 0 else (12, 12, 12)))
        return out

    def _loop_states(self):
        clip = self.seq_clip()
        if clip is None:
            return [("pal", 0)] * 16
        page_len = 16 * self.step_length()
        pages = int(round((clip.loop_end - clip.loop_start) / page_len + 0.4999))
        playing = self._playing_step(clip)
        playing_page = playing // 16 if playing is not None else None
        rgb = self._track_rgb(lom.selected_track(self.song))
        out = []
        for pad in range(16):
            if pad == playing_page:
                out.append(("rgb", C.RGB_GREEN))
            elif pad == self.seq_page:
                out.append(("rgb", C.RGB_WHITE))
            elif pad < pages:
                out.append(("rgb", C.dim(rgb)))
            else:
                out.append(("pal", 0))
        return out

    def _update_buttons(self):
        song = self.song
        recording = lom.safe(lambda: song.session_record, False) or lom.safe(lambda: song.record_mode, False)
        lights = {
            P.BTN_PLAY: 127 if lom.safe(lambda: song.is_playing, False) else 0,
            P.BTN_RECORD: 127 if recording else 0,
            P.BTN_FUNCTION: 127 if self.function else 20,
            P.BTN_SCENE: 127 if self.loop_view else 40,
        }
        for cc, value in lights.items():
            if self._buttons.get(cc) != value:
                self._buttons[cc] = value
                self._send(P.button_light(cc, value))

    def _set_text(self, target, field, text, show=False):
        key = (target, field)
        if self._text.get(key) == text and not show:
            return
        self._text[key] = text
        self._send(P.display_text(target, field, text, show))

    def _update_displays(self):
        song = self.song
        track = lom.selected_track(song)
        self._set_text(P.DISPLAY_STATIONARY, 0, self.pad_mode_label() + " | " + self.enc_mode)
        self._set_text(P.DISPLAY_STATIONARY, 1, lom.safe(lambda: track.name, "") or "")
        self._set_text(P.DISPLAY_STATIONARY, 2, self.status_line())
        now = self._clock()
        if self.function:
            labels = [("Setup", name, value) for name, value, _ in self.setup_targets()]
        elif self.pad_mode == SEQUENCER and self.held_steps:
            clip = self.seq_clip()
            values = self.step_edit_values(clip)
            labels = [("Step", self.STEP_PARAMS[i], values[i]) for i in range(8)]
        else:
            labels = [(t[0], t[1], t[2]) if t else (self.enc_mode, "", "") for t in self.encoder_targets()]
        for i, (title, name, value) in enumerate(labels):
            target = P.DISPLAY_ENCODER_BASE + i
            recent = now - self._turned_at[i] < DISPLAY_HOLD_SECONDS
            self._set_text(target, 0, title)
            self._set_text(target, 1, name)
            if self._text.get((target, 2)) != value:
                self._set_text(target, 2, value, show=recent)

    def status_line(self):
        if self.pad_mode in (SESSION, MIX):
            role = SESSION_ROW_ROLES[self.session_row_role] if self.pad_mode == SESSION else MIX_ROW_ROLES[self.mix_row_role]
            return "S%d-%d  %s" % (self.scene_offset + 1, self.scene_offset + 2, role)
        if self.pad_mode == NOTES:
            if self.drum_rack() is not None:
                return "Pads %s-%s" % (note_name(self.drum_offset), note_name(self.drum_offset + 15))
            return "%s %s %s" % (note_name(self.root + 24)[:-1], SCALES[self.scale][0][:9], "Oct %d" % (self.octave - 2))
        if self.pad_mode == SEQUENCER:
            return "%s %s pg%d" % (note_name(self.seq_note()), RESOLUTIONS[self.resolution][0], self.seq_page + 1)
        return "Keyboard modes"
