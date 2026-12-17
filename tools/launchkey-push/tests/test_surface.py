import pytest

from fakes import CInstance, Clip, DrumRack, Song
from LK_Mini_Push import protocol as P
from LK_Mini_Push import surface as S
from LK_Mini_Push.scales import drum_layout, melodic_layout


class Clock(object):
    def __init__(self):
        self.t = 100.0

    def __call__(self):
        return self.t


@pytest.fixture
def rig():
    song = Song()
    c = CInstance(song)
    clock = Clock()
    s = S.LKMiniPush(c, clock=clock)
    clock.t += 1.0  # past the start-up layout echo guard
    return s, song, c, clock


def pad(s, i, down=True, vel=100):
    s.receive_midi((0x90, P.PAD_NOTES[i], vel if down else 0))


def tap(s, i):
    pad(s, i, True)
    pad(s, i, False)


def button(s, cc, down=True):
    s.receive_midi((0xB0, cc, 127 if down else 0))


def press(s, cc):
    button(s, cc, True)
    button(s, cc, False)


def encoder(s, i, delta):
    s.receive_midi((0xBF, P.ENCODER_CCS[i], 64 + delta))


def layout(s, cc, value):
    s.receive_midi((0xB6, cc, value))


# ---------------------------------------------------------------- start-up
def test_startup_enters_daw_mode_and_relative_encoders(rig):
    s, song, c, clock = rig
    assert (0x9F, 0x0C, 0x7F) in c.sent
    assert (0xB6, 0x45, 0x7F) in c.sent
    assert (0xB6, 0x1D, 0x02) in c.sent


def test_disconnect_leaves_daw_mode(rig):
    s, song, c, clock = rig
    s.disconnect()
    assert c.sent[-1] == (0x9F, 0x0C, 0x00)


def test_midi_map_forwards_pads_and_controls(rig):
    s, song, c, clock = rig
    s.build_midi_map(0)
    assert (0, 0x60) in c.forwarded_notes and (0, 0x77) in c.forwarded_notes
    assert (15, 0x55) in c.forwarded_ccs and (0, P.BTN_FUNCTION) in c.forwarded_ccs
    assert not c.translations


# ---------------------------------------------------------------- session
def test_session_pad_launches_clip_and_selects_slot(rig):
    s, song, c, clock = rig
    song.tracks[2].clip_slots[1].clip = Clip()
    tap(s, 8 + 2)  # bottom row, column 3 = scene 2
    assert song.tracks[2].clip_slots[1].fired == 1
    assert song.view.highlighted_clip_slot is song.tracks[2].clip_slots[1]


def test_empty_slot_stops_track_unless_armed(rig):
    s, song, c, clock = rig
    tap(s, 0)
    assert song.tracks[0].stopped == 1
    song.tracks[0].arm = True
    s.fixed_length = 2
    tap(s, 0)
    assert song.tracks[0].clip_slots[0].fire_kwargs == {"record_length": 8.0}


def test_scene_button_and_scrolling(rig):
    s, song, c, clock = rig
    press(s, P.BTN_SCENE)
    assert song.scenes[0].fired == 1
    press(s, P.BTN_DOWN)
    assert s.scene_offset == 1
    press(s, P.BTN_SCENE)
    assert song.scenes[1].fired == 1
    button(s, P.BTN_SHIFT, True)
    press(s, P.BTN_SCENE)
    assert "stop_all" in song.log


def test_function_tap_cycles_bottom_row_roles(rig):
    s, song, c, clock = rig
    press(s, P.BTN_FUNCTION)
    press(s, P.BTN_FUNCTION)
    assert S.SESSION_ROW_ROLES[s.session_row_role] == "Mute"
    tap(s, 8 + 1)
    assert song.tracks[1].mute is True


def test_track_buttons_select_and_ring_follows(rig):
    s, song, c, clock = rig
    for _ in range(8):
        press(s, P.BTN_TRACK_RIGHT)
    assert song.view.selected_track is song.tracks[8]
    s.refresh()
    assert s.track_offset == 8
    assert c.highlight[:2] == (8, 0)


def test_session_leds_use_exact_clip_colour_and_pulse_when_playing(rig):
    s, song, c, clock = rig
    clip = Clip(color=0x00FF00)
    song.tracks[0].clip_slots[0].clip = clip
    s.refresh()
    assert P.pad_rgb(0x60, (0, 255, 0)) in c.sent
    clip.is_playing = True
    c.sent.clear()
    s.refresh()
    assert any(m[0] == 0x92 and m[1] == 0x60 for m in c.sent)
    c.sent.clear()
    s.refresh()
    assert not [m for m in c.sent if m[:1] == (0x92,)]  # unchanged -> nothing re-sent


# ---------------------------------------------------------------- modes
def test_pad_layout_reports_switch_modes(rig):
    s, song, c, clock = rig
    layout(s, P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DAW)
    assert s.pad_mode == S.SEQUENCER
    layout(s, P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DAW)
    assert s.pad_mode == S.MIX
    clock.t += 1
    layout(s, P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DRUM)
    assert s.pad_mode == S.NOTES
    assert c.sent.count((0xB6, 0x1D, 0x02)) >= 2  # forced back to the DAW layout
    layout(s, P.CC_PAD_LAYOUT, P.PAD_LAYOUT_DAW)  # the echo of our own request
    assert s.pad_mode == S.NOTES
    clock.t += 1
    layout(s, P.CC_PAD_LAYOUT, 14)  # Chord Map: hand pads back to the keyboard
    assert s.pad_mode == S.NATIVE


def test_encoder_layout_reports_switch_encoder_modes(rig):
    s, song, c, clock = rig
    layout(s, P.CC_ENCODER_LAYOUT, P.ENC_LAYOUT_MIXER)
    assert s.enc_mode == S.MIXER
    layout(s, P.CC_ENCODER_LAYOUT, P.ENC_LAYOUT_TRANSPORT)
    assert s.enc_mode == S.GLOBAL


def test_mix_mode_selects_and_mutes(rig):
    s, song, c, clock = rig
    s.set_pad_mode(S.MIX)
    tap(s, 3)
    assert song.view.selected_track is song.tracks[3]
    tap(s, 8 + 4)
    assert song.tracks[4].mute


# ---------------------------------------------------------------- notes / drums
def test_melodic_notes_are_translated_in_key(rig):
    s, song, c, clock = rig
    song.root_note, song.scale_name = 2, "Dorian"
    s.set_pad_mode(S.NOTES)
    s.refresh()
    c.translations.clear()
    s.build_midi_map(0)
    t = {src: dst for src, ch, dst, _ in c.translations}
    assert t[0x70] == 2 + 36  # bottom-left = root, octave 3 (C1 = 36)
    assert t[0x71] == 2 + 36 + 2
    assert t[0x60] == 2 + 36 + 5  # top row = up a 4th (3 scale steps)
    assert song.tracks[0].implicit_arm


def test_octave_buttons_and_function_releases_translation(rig):
    s, song, c, clock = rig
    s.set_pad_mode(S.NOTES)
    press(s, P.BTN_UP)
    assert s.octave == 4
    button(s, P.BTN_FUNCTION, True)
    assert s.pad_translations() == {}
    tap(s, 0)  # Undo through the action layer
    button(s, P.BTN_FUNCTION, False)
    assert "undo" in song.log
    assert s.pad_translations()


def test_drum_rack_tracks_get_a_drum_layout(rig):
    s, song, c, clock = rig
    song.tracks[0].devices = [DrumRack()]
    s.set_pad_mode(S.NOTES)
    s.refresh()
    assert s.pad_mode_label() == "Drums"
    t = s.pad_translations()
    assert t[8] == 36 and t[15] == 43 and t[0] == 44
    press(s, P.BTN_UP)
    assert s.pad_translations()[8] == 40


def test_layouts():
    lay = melodic_layout(0, (0, 2, 4, 5, 7, 9, 11), 3, True, 3)
    assert [p for p, _ in lay[8:]] == [36, 38, 40, 41, 43, 45, 47, 48]
    chrom = melodic_layout(0, (0, 2, 4, 5, 7, 9, 11), 3, False, 3)
    assert chrom[9] == (37, "other") and chrom[0][0] == 41
    assert drum_layout(36)[8:] == list(range(36, 44))


# ---------------------------------------------------------------- sequencer
def test_step_sequencer_creates_clip_and_toggles_steps(rig):
    s, song, c, clock = rig
    s.set_pad_mode(S.SEQUENCER)
    tap(s, 4)
    clip = song.tracks[0].clip_slots[0].clip
    assert clip is not None and clip.length == 4.0
    assert [(n.pitch, n.start_time) for n in clip.notes] == [(60, 1.0)]
    tap(s, 4)
    assert clip.notes == []


def test_hold_step_and_turn_encoder_edits_velocity(rig):
    s, song, c, clock = rig
    s.set_pad_mode(S.SEQUENCER)
    song.tracks[0].clip_slots[0].clip = Clip()
    tap(s, 0)
    pad(s, 0, True)
    encoder(s, 0, 5)
    encoder(s, 1, 4)
    s.refresh()
    pad(s, 0, False)
    note = song.tracks[0].clip_slots[0].clip.notes[0]
    assert note.velocity == 105 and note.duration == pytest.approx(0.5)


def test_sequencer_follows_selected_drum_pad(rig):
    s, song, c, clock = rig
    rack = DrumRack()
    song.tracks[0].devices = [rack]
    song.tracks[0].clip_slots[0].clip = Clip()
    s.set_pad_mode(S.SEQUENCER)
    press(s, P.BTN_UP)
    assert rack.view.selected_drum_pad.note == 37
    tap(s, 2)
    assert song.tracks[0].clip_slots[0].clip.notes[0].pitch == 37


def test_loop_view_extends_and_sets_loop(rig):
    s, song, c, clock = rig
    clip = Clip(length=4.0)
    song.tracks[0].clip_slots[0].clip = clip
    s.set_pad_mode(S.SEQUENCER)
    press(s, P.BTN_SCENE)
    assert s.loop_view
    tap(s, 1)
    assert clip.loop_end == 8.0
    pad(s, 2, True)
    pad(s, 3, True)
    assert (clip.loop_start, clip.loop_end) == (8.0, 16.0)


def test_playhead_and_follow(rig):
    s, song, c, clock = rig
    clip = Clip(length=8.0)
    clip.is_playing = True
    clip.playing_position = 5.0
    song.tracks[0].clip_slots[0].clip = clip
    s.set_pad_mode(S.SEQUENCER)
    s.refresh()
    assert s.seq_page == 1
    assert s._led[4] == ("rgb", (255, 255, 255))


# ---------------------------------------------------------------- encoders
def test_device_encoders_move_parameters(rig):
    s, song, c, clock = rig
    rack = DrumRack()
    song.tracks[0].devices = [rack]
    encoder(s, 0, 10)
    assert rack.parameters[1].value == pytest.approx(0.5 + 10 / 128.0)
    s.refresh()
    assert any(m[:8] == P.SYSEX_HEADER + (0x06, 0x15) for m in c.sent)


def test_mixer_and_global_encoders(rig):
    s, song, c, clock = rig
    layout(s, P.CC_ENCODER_LAYOUT, P.ENC_LAYOUT_MIXER)
    encoder(s, 2, -10)
    assert song.tracks[2].mixer_device.volume.value < 0.85
    layout(s, P.CC_ENCODER_LAYOUT, P.ENC_LAYOUT_TRANSPORT)
    encoder(s, 0, 3)
    assert song.tempo == 123.0
    layout(s, P.CC_ENCODER_LAYOUT, P.ENC_LAYOUT_SENDS)
    encoder(s, 1, 8)
    assert song.tracks[1].mixer_device.sends[0].value > 0


def test_function_encoders_change_scale(rig):
    s, song, c, clock = rig
    button(s, P.BTN_FUNCTION, True)
    encoder(s, 0, 2)
    encoder(s, 1, 2)
    button(s, P.BTN_FUNCTION, False)
    assert song.root_note == 1 and song.scale_name == "Dorian"
    assert s.session_row_role == 0  # used as a modifier, so no tap action


# ---------------------------------------------------------------- actions
def test_actions(rig):
    s, song, c, clock = rig
    slot = song.tracks[0].clip_slots[0]
    slot.clip = Clip()
    button(s, P.BTN_FUNCTION, True)
    tap(s, 2)  # Duplicate
    assert song.tracks[0].clip_slots[1].has_clip
    assert song.view.highlighted_clip_slot is song.tracks[0].clip_slots[1]
    tap(s, 4)  # Double
    assert song.tracks[0].clip_slots[1].clip.doubled
    tap(s, 5)  # Quantize
    assert song.tracks[0].clip_slots[1].clip.quantized == (5, 1.0)
    tap(s, 7)  # Fixed length
    assert s.fixed_length == 1
    tap(s, 8)  # Metronome
    assert song.metronome
    tap(s, 13)  # Note repeat
    assert c.note_repeat.enabled and c.note_repeat.repeat_rate == 0.25
    tap(s, 3)  # Delete
    assert not song.tracks[0].clip_slots[1].has_clip
    button(s, P.BTN_FUNCTION, False)


def test_transport_buttons(rig):
    s, song, c, clock = rig
    press(s, P.BTN_PLAY)
    assert song.is_playing
    press(s, P.BTN_PLAY)
    assert not song.is_playing
    press(s, P.BTN_RECORD)
    assert song.session_record
    button(s, P.BTN_SHIFT, True)
    press(s, P.BTN_RECORD)
    assert "capture" in song.log


def test_refresh_survives_odd_sets():
    song = Song(n_tracks=0, n_scenes=0)
    c = CInstance(song)
    song.view.selected_track = None
    song.view.highlighted_clip_slot = None
    s = S.LKMiniPush(c)
    for mode in (S.SESSION, S.NOTES, S.SEQUENCER, S.MIX):
        s.set_pad_mode(mode)
        s.refresh()
        for i in range(16):
            tap(s, i)
        for cc in P.BUTTONS:
            press(s, cc)
        for i in range(8):
            encoder(s, i, 1)
    assert not [m for m in c.messages if "error" in m]


def test_protocol_messages():
    assert P.display_text(0x21, 1, "Hi", True) == P.SYSEX_HEADER + (0x06, 0x21, 0x41, 72, 105, 0xF7)
    assert P.pad_rgb(0x60, (255, 0, 128)) == P.SYSEX_HEADER + (0x01, 0x43, 0x60, 127, 0, 64, 0xF7)
    assert P.configure_display(0x15, 2) == P.SYSEX_HEADER + (0x04, 0x15, 0x62, 0xF7)
    assert all(0 <= b <= 0x7F for b in P.display_text(0x20, 0, "Ünïcode ♭ text that is far too long")[1:-1])
