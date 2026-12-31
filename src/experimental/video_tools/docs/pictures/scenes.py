# SPDX-License-Identifier: GPL-2.0-or-later
"""The scenes in the pictures of the user guide: stills (README.md), and test charts that are calculated.

A scene is light, in linear numbers. A frame of it has the 2048 x 1080 points that the camera's waveform unit counts, with 10 bits for each color.
Exposure and white balance change the light, and the frame is made anew from it: so highlights clip and shadows drown as in a camera.
"""
import ctypes as C
from functools import lru_cache
from pathlib import Path

from host import frame

STILLS = Path(__file__).resolve().parent / "stills"
WIDE, HIGH = 2048, 1080
NORMAL, LOG3, PQ = 0, 1, 2  # frame.c: the tone curves
LUMA = (871, 2929, 296), (1076, 2777, 243), (1076, 2777, 243)  # frame.c: BT.709 and BT.2020, 4096 is 1
CARD = 0.18  # the light from a gray card; white is 1
U = C.c_uint32


class Light:
    """An image in linear light: three numbers for each point."""

    def __init__(self, wide, high, values):
        self.wide, self.high, self.values = wide, high, values

    def mean(self, area):
        """The average color of an area: left, top, right, bottom, as parts of the width and height."""
        parts = (self.wide, self.high) * 2
        out = (C.c_double * 3)()
        frame().light_mean(self.values, self.wide, (U * 4)(*(int(a * b) for a, b in zip(area, parts))), out)
        return tuple(out)


@lru_cache(None)
def still(name):
    file, size = (STILLS / f"{name}.jpg").read_bytes(), (U * 2)()
    if not frame().still_read(file, len(file), size, None, 0):
        raise ValueError(f"{name}.jpg: not a baseline JPEG file with 4:4:4 colors")
    many = 3 * size[0] * size[1]
    levels, values = (C.c_uint16 * many)(), (C.c_double * many)()
    if not frame().still_read(file, len(file), size, levels, many):
        raise ValueError(f"{name}.jpg: damaged")
    frame().still_light(levels, many, values)
    return Light(size[0], size[1], values)


def field(*corners):
    """A plain field: the light in its corners (upper left, upper right, lower left, lower right), even in between."""
    wide, high = 128, 72
    values = []
    for y in range(high):
        for x in range(wide):
            across, down = x / (wide - 1), y / (high - 1)
            values += [(a * (1 - across) + b * across) * (1 - down) + (c * (1 - across) + d * across) * down for a, b, c, d in zip(*corners)]
    return Light(wide, high, (C.c_double * len(values))(*values))


class Scene:
    """gain: exposure and white balance. grain: the noise of a sensor, 0 for a pure signal."""

    def __init__(self, light, gain=(1.0, 1.0, 1.0), curve=NORMAL, grain=1.0, above=1.0):
        self.light, self.gain, self.curve, self.grain, self.above = light, gain, curve, grain, above
        self._points = self._packed = None

    @classmethod
    def metered(cls, light, area, level, neutral=True, **more):
        """Exposed so that this area gets this much light. neutral: it is gray, so the white balance is made there."""
        mean = light.mean(area)
        if not neutral:
            mean = (0.2126 * mean[0] + 0.7152 * mean[1] + 0.0722 * mean[2],) * 3
        return cls(light, tuple(level / v for v in mean), **more)

    def lit(self, stops=0, colour=(1.0, 1.0, 1.0)):
        """The same scene with more or less exposure, or in light of another color."""
        return Scene(self.light, tuple(g * c * 2.0 ** stops for g, c in zip(self.gain, colour)), self.curve, self.grain, self.above)

    def log3(self):
        return Scene(self.light, self.gain, LOG3, self.grain, self.above)

    def hdr(self):
        return Scene(self.light, self.gain, PQ, self.grain, self.above)

    def packed(self):
        """At half the size, as Canon has a picture in its memory (frame.c)."""
        if self._packed is None:
            self._packed = (C.c_uint8 * (WIDE * HIGH // 8 * 5))()
            frame().pack(self.points(), WIDE, HIGH, self.curve, self._packed)
        return self._packed

    def points(self):
        if self._points is None:
            self._points = (C.c_uint16 * (3 * WIDE * HIGH))()
            frame().develop(self.light.values, self.light.wide, self.light.high, (C.c_double * 3)(*self.gain), C.c_double(self.above), C.c_double(self.grain),
                            self.curve, self._points, WIDE, HIGH)
        return self._points

    def level(self, x, y, size=16):
        """The brightness around a place, 0 to 1023, as the waveform counts it. x, y: parts of the width and height."""
        left, top, points = int(x * WIDE) - size // 2, int(y * HIGH) - size // 2, self.points()
        red, green, blue = LUMA[self.curve]
        total = sum(red * points[i] + green * points[i + 1] + blue * points[i + 2]
                    for row in range(top, top + size) for i in range(3 * (row * WIDE + left), 3 * (row * WIDE + left + size), 3))
        return total / (4096 * size * size)

    def draw(self, canvas, x, y, w, h, ranges=()):
        """Into this area of a canvas. ranges: (first level, last level, color) of false color."""
        out = (C.c_uint8 * (3 * w * h))()
        words = [v for first, last, colour in ranges for v in (first, last, *colour)]
        frame().shrink(self.points(), WIDE, HIGH, out, w, h, (U * max(1, len(words)))(*words), len(ranges))
        for n in range(h):
            canvas.rows[y + n][3 * x:3 * (x + w)] = out[3 * w * n:3 * w * (n + 1)]


class Signal(Scene):
    """Upright bars with exact levels, without light, noise or curve. curve: how the levels are to be read."""

    def __init__(self, *colours, curve=NORMAL):
        super().__init__(None, curve=curve)
        row = [v for x in range(WIDE) for v in colours[x // 2 * 2 * len(colours) // WIDE]]  # a bar begins at an even point: two have one color
        self._points = (C.c_uint16 * (3 * WIDE * HIGH))()
        line = bytes((C.c_uint16 * len(row))(*row))
        C.memmove(self._points, line * HIGH, len(line) * HIGH)

    def filmed(self):
        """The bars as a camera sees them on a chart: with noise."""
        chart = Scene(None, curve=self.curve)
        chart._points = (C.c_uint16 * (3 * WIDE * HIGH))()
        frame().roughen(self.points(), chart._points, 3 * WIDE * HIGH, C.c_double(5.0))
        return chart


FULL = 767  # 75 %
BAR_COLOURS = (1, 1, 1), (1, 1, 0), (0, 1, 1), (0, 1, 0), (1, 0, 1), (1, 0, 0), (0, 0, 1)
BARS = Signal(*(tuple(FULL * v for v in colour) for colour in BAR_COLOURS))
# In Canon Log 3 with the colors of BT.2020: light from the wall behind them, then red, yellow, green, cyan, blue and magenta that BT.709 does not have
WIDE_LIGHT = (0.18, 0.18, 0.18), (0.40, 0.02, 0.01), (0.45, 0.36, 0.01), (0.02, 0.40, 0.03), (0.02, 0.35, 0.40), (0.02, 0.03, 0.45), (0.36, 0.02, 0.36)


@lru_cache(None)
def saturated():
    return Signal(*(tuple(round(1023 * frame().curve_at(LOG3, v)) for v in colour) for colour in WIDE_LIGHT), curve=LOG3).filmed()


WALL = Scene(field(*((v,) * 3 for v in (0.62, 0.40, 0.56, 0.36))))  # a white wall, lit from the left
WARM, COOL = (1.30, 1.0, 0.58), (0.72, 1.0, 1.42)  # the wrong white balance

# Where a scene is metered, as parts of its width and height
CARD_AREA = (0.115, 0.750, 0.215, 0.890)
BACKDROP_AREA = (0.300, 0.050, 0.400, 0.300)
# What the marks in the first waveform mean: a place in the scene of 1024 x 576, and how far from it its letter stands, there and in the diagram
PLACES = {"A": (168, 470, (48, -40), (48, -40)), "B": (512, 200, (90, -30), (60, -40)), "C": (97, 28, (46, 34), (46, 34)), "D": (860, 300, (40, -40), (40, -46))}


@lru_cache(None)
def interview():
    return Scene.metered(still("interview"), CARD_AREA, CARD)


@lru_cache(None)
def skin_tones():
    return Scene.metered(still("skin-tones"), BACKDROP_AREA, 0.05)


@lru_cache(None)
def night():
    return Scene(still("night")).lit(2)


@lru_cache(None)
def green_screen():
    return Scene.metered(still("green-screen"), (0.4, 0.3, 0.6, 0.7), 0.22, neutral=False)
