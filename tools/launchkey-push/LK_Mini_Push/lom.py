"""Small, defensive helpers around Live's object model (LOM).

Everything here works on duck-typed objects so it can be tested outside Live.
"""


def valid(obj):
    # Deleted Live objects compare equal to None even though they are not None.
    return obj is not None and not (obj == None)  # noqa: E711


def safe(fn, default=None):
    try:
        return fn()
    except Exception:
        return default


def visible_tracks(song):
    return list(safe(lambda: song.visible_tracks, None) or safe(lambda: song.tracks, []) or [])


def selected_track(song):
    return safe(lambda: song.view.selected_track)


def select_track(song, track):
    if valid(track):
        safe(lambda: setattr(song.view, "selected_track", track))


def track_index(song, track):
    tracks = visible_tracks(song)
    for i, t in enumerate(tracks):
        if t == track:
            return i
    return -1


def is_midi_track(track):
    return bool(safe(lambda: track.has_midi_input, False))


def can_arm(track):
    return bool(safe(lambda: track.can_be_armed, False))


def walk_devices(devices):
    for device in devices or ():
        yield device
        if safe(lambda: device.can_have_chains, False):
            for chain in safe(lambda: device.chains, []) or []:
                for inner in walk_devices(safe(lambda: chain.devices, [])):
                    yield inner


def find_drum_rack(track):
    if not valid(track):
        return None
    for device in walk_devices(safe(lambda: track.devices, [])):
        if safe(lambda: device.can_have_drum_pads, False):
            return device
    return None


def selected_device(song):
    track = selected_track(song)
    if not valid(track):
        return None
    device = safe(lambda: track.view.selected_device)
    if valid(device):
        return device
    devices = safe(lambda: track.devices, []) or []
    return devices[0] if devices else None


def highlighted_slot(song):
    return safe(lambda: song.view.highlighted_clip_slot)


def target_clip(song):
    """The clip a sequencer or clip action should work on."""
    slot = highlighted_slot(song)
    if valid(slot) and safe(lambda: slot.has_clip, False):
        return slot.clip
    clip = safe(lambda: song.view.detail_clip)
    if valid(clip):
        return clip
    return None


def slot_index(track, slot):
    for i, s in enumerate(safe(lambda: track.clip_slots, []) or []):
        if s == slot:
            return i
    return -1


def beats_per_bar(song):
    return float(safe(lambda: song.signature_numerator, 4) or 4) * 4.0 / float(safe(lambda: song.signature_denominator, 4) or 4)


def param_text(param):
    if not valid(param):
        return ""
    text = safe(lambda: param.str_for_value(param.value))
    if text is None:
        text = safe(lambda: str(param), "")
    return text


def _generic_banks():
    try:
        from _Generic.Devices import parameter_banks, parameter_bank_names  # type: ignore
        return parameter_banks, parameter_bank_names
    except Exception:
        return None, None


def device_banks(device):
    """[(bank_name, [param or None] * 8), ...] using Live's own best-of banks
    when available (the same banks Push shows), else plain pages of 8."""
    if not valid(device):
        return []
    banks_fn, names_fn = _generic_banks()
    if banks_fn is not None:
        banks = safe(lambda: banks_fn(device))
        names = safe(lambda: names_fn(device)) or []
        if banks:
            out = []
            for i, bank in enumerate(banks):
                params = list(bank)[:8] + [None] * (8 - len(list(bank)[:8]))
                name = names[i] if i < len(names) else "Bank %d" % (i + 1)
                out.append((name, params))
            return out
    params = list(safe(lambda: device.parameters, []) or [])[1:]  # skip "Device On"
    out = []
    for i in range(0, max(len(params), 1), 8):
        chunk = params[i:i + 8]
        if not chunk and out:
            break
        out.append(("Bank %d" % (i // 8 + 1), chunk + [None] * (8 - len(chunk))))
    return out
