"""Launchkey Mini MK4 DAW-mode protocol.

Numbers come from Novation's Launchkey MK4 Programmer's Reference (v2) and the
Ardour Launchkey MK4 surface, which drives the same hardware. Channels below
are 0-based (0 = MIDI channel 1).
"""

SYSEX_HEADER = (0xF0, 0x00, 0x20, 0x29, 0x02, 0x13)  # 0x13 = Mini MK4

# Status bytes
NOTE_ON = 0x90
NOTE_OFF = 0x80
CC = 0xB0

# Pads in DAW layout: top row 0x60-0x67, bottom row 0x70-0x77, channel 1.
PAD_CHANNEL = 0
TOP_ROW = tuple(range(0x60, 0x68))
BOTTOM_ROW = tuple(range(0x70, 0x78))
PAD_NOTES = TOP_ROW + BOTTOM_ROW  # index 0-7 top, 8-15 bottom

# LED animation channels for pads (palette colour by velocity)
LED_STATIC = 0
LED_FLASH = 1
LED_PULSE = 2

# Buttons (CC on the DAW port, channel 1 for LED feedback)
BTN_SHIFT = 0x3F
BTN_SCENE = 0x68
BTN_FUNCTION = 0x69
BTN_UP = 0x6A
BTN_DOWN = 0x6B
BTN_TRACK_LEFT = 0x67
BTN_TRACK_RIGHT = 0x66
BTN_TRACK_LEFT_SHIFTED = 0x6D
BTN_TRACK_RIGHT_SHIFTED = 0x6C
BTN_ENC_BANK_UP = 0x33
BTN_ENC_BANK_DOWN = 0x34
BTN_PLAY = 0x73
BTN_RECORD = 0x75
BUTTONS = (BTN_SHIFT, BTN_SCENE, BTN_FUNCTION, BTN_UP, BTN_DOWN, BTN_TRACK_LEFT,
           BTN_TRACK_RIGHT, BTN_TRACK_LEFT_SHIFTED, BTN_TRACK_RIGHT_SHIFTED,
           BTN_ENC_BANK_UP, BTN_ENC_BANK_DOWN, BTN_PLAY, BTN_RECORD)
BUTTON_CHANNEL = 0

# Encoders: CC 0x55-0x5C on channel 16; touch on channel 15.
ENCODER_CCS = tuple(range(0x55, 0x5D))
ENCODER_CHANNEL = 15
ENCODER_TOUCH_CHANNEL = 14
RELATIVE_CENTRE = 64

# Layout reports / requests (feature-control channel 7)
FEATURE_CHANNEL = 6
CC_PAD_LAYOUT = 0x1D
CC_ENCODER_LAYOUT = 0x1E
PAD_LAYOUT_DRUM = 1
PAD_LAYOUT_DAW = 2
ENC_LAYOUT_MIXER = 1
ENC_LAYOUT_PLUGIN = 2
ENC_LAYOUT_SENDS = 4
ENC_LAYOUT_TRANSPORT = 5

CC_ENCODER_RELATIVE = 0x45
CC_TOUCH_EVENTS = 0x47
CC_PADS_FIXED_VELOCITY = 0x69

# Display targets
DISPLAY_STATIONARY = 0x20
DISPLAY_TEMPORARY = 0x21
DISPLAY_ENCODER_BASE = 0x15  # 0x15-0x1C = encoders 1-8
DISPLAY_PAD_MODE_NAME = 0x22
DISPLAY_DRUM_MODE_NAME = 0x23
DISPLAY_MIXER_MODE_NAME = 0x24
DISPLAY_PLUGIN_MODE_NAME = 0x25
DISPLAY_SENDS_MODE_NAME = 0x26
DISPLAY_TRANSPORT_MODE_NAME = 0x27

ARRANGE_NAME_TEXT = 1        # two lines: name, text value
ARRANGE_TITLE_NAME_VALUE = 2  # three lines
DISPLAY_AUTO_ON_CHANGE = 0x40
DISPLAY_AUTO_ON_TOUCH = 0x20
DISPLAY_TRIGGER = 31
DISPLAY_CANCEL = 0

MAX_TEXT = 20


def daw_mode(on):
    return (0x9F, 0x0C, 0x7F if on else 0x00)


def feature_controls(on):
    return (0x9F, 0x0B, 0x7F if on else 0x00)


def feature_cc(cc, value):
    return (CC | FEATURE_CHANNEL, cc & 0x7F, value & 0x7F)


def pad_color(note, palette_index, animation=LED_STATIC):
    return (NOTE_ON | animation, note & 0x7F, palette_index & 0x7F)


def pad_rgb(note, rgb):
    """Exact colour. rgb channels 0-255, sent as 0-127."""
    r, g, b = rgb
    return SYSEX_HEADER + (0x01, 0x43, note & 0x7F, (r >> 1) & 0x7F, (g >> 1) & 0x7F, (b >> 1) & 0x7F, 0xF7)


def button_light(cc, value):
    return (CC | BUTTON_CHANNEL, cc & 0x7F, value & 0x7F)


def clean_text(text):
    out = []
    for ch in str(text if text is not None else ""):
        o = ord(ch)
        if 0x20 <= o <= 0x7E:
            out.append(o)
        elif ch == "\u266d":  # flat
            out.append(0x1D)
        else:
            out.append(0x3F if o > 0x7E else 0x20)
        if len(out) >= MAX_TEXT:
            break
    return tuple(out)


def configure_display(target, arrangement, auto_change=True, auto_touch=True):
    config = arrangement & 0x1F
    if auto_change:
        config |= DISPLAY_AUTO_ON_CHANGE
    if auto_touch:
        config |= DISPLAY_AUTO_ON_TOUCH
    return SYSEX_HEADER + (0x04, target & 0x7F, config & 0x7F, 0xF7)


def trigger_display(target):
    return SYSEX_HEADER + (0x04, target & 0x7F, DISPLAY_TRIGGER, 0xF7)


def display_text(target, field, text, show=False):
    field_byte = (field & 0x3F) | (0x40 if show else 0)
    return SYSEX_HEADER + (0x06, target & 0x7F, field_byte) + clean_text(text) + (0xF7,)


def is_sysex(msg):
    return len(msg) > 0 and msg[0] == 0xF0
