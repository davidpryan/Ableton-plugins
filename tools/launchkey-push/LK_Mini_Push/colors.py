"""Colour helpers: Live colours to exact RGB and to the nearest palette index
(palette indices are needed for the hardware's flash and pulse animations)."""

import colorsys

OFF = 0
WHITE_DIM = 1
WHITE = 3
RED = 5
RED_DIM = 7
ORANGE = 9
YELLOW = 13
YELLOW_DIM = 15
LIME = 17
GREEN = 21
GREEN_DIM = 23
CYAN = 33
LIGHT_BLUE = 37
BLUE = 41
BLUE_DIM = 43
PURPLE = 49
MAGENTA = 53
PINK = 57

# Bright hues of the Novation palette (index, hue in degrees)
_HUES = (
    (RED, 0), (ORANGE, 25), (YELLOW, 55), (LIME, 80), (GREEN, 120), (25, 140),
    (29, 160), (CYAN, 180), (LIGHT_BLUE, 200), (BLUE, 230), (45, 250),
    (PURPLE, 270), (MAGENTA, 300), (PINK, 330),
)

RGB_OFF = (0, 0, 0)
RGB_WHITE = (255, 255, 255)
RGB_WHITE_DIM = (40, 40, 40)
RGB_RED = (255, 0, 0)
RGB_RED_DIM = (60, 0, 0)
RGB_GREEN = (0, 255, 0)
RGB_AMBER = (255, 140, 0)
RGB_BLUE = (0, 80, 255)


def int_to_rgb(color):
    color = int(color or 0)
    return ((color >> 16) & 0xFF, (color >> 8) & 0xFF, color & 0xFF)


def scale_rgb(rgb, factor):
    return tuple(max(0, min(255, int(c * factor))) for c in rgb)


def dim(rgb):
    return scale_rgb(rgb, 0.18)


def nearest_palette(rgb):
    r, g, b = (c / 255.0 for c in rgb)
    h, s, v = colorsys.rgb_to_hsv(r, g, b)
    if v < 0.05:
        return OFF
    if s < 0.2:
        return WHITE if v > 0.5 else WHITE_DIM
    hue = h * 360.0
    best = min(_HUES, key=lambda item: min(abs(item[1] - hue), 360 - abs(item[1] - hue)))
    return best[0] if v > 0.4 else best[0] + 2
