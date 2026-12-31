# SPDX-License-Identifier: GPL-2.0-or-later
"""A small canvas for the pictures of the user guide: areas, lines, letters, and a file that says nothing but the picture.

The letters are drawn from the strokes in GLYPHS, which were made for this file, so no font has to be installed and a word is as wide on every
computer. A word that does not fit stops the program: no picture has a cut word.
"""
import ctypes as C
import struct
import zlib

from host import frame

CAP = 14  # height of a capital letter in the steps of GLYPHS
SPACE = 1  # and more room behind each letter
COSINE = (1.0, 0.9659258262890683, 0.8660254037844387, 0.7071067811865476, 0.5, 0.25881904510252074, 0.0)  # of 0, 15, ... 90 degrees

# Width, then the strokes: points "x,y" from the lower left of the letter, and "@x,y,rx,ry,from,to" for a part of an oval, in degrees
GLYPHS = {
    " ": (6, ""),
    "a": (11, "@5,5,4,5,0,360;9,10 9,0"), "b": (10, "1,14 1,0;@5,5,4,5,0,360"), "c": (9, "@5,5,4,5,45,315"), "d": (11, "@5,5,4,5,0,360;9,14 9,0"),
    "e": (10, "1,5 9,5 @5,5,4,5,0,315"), "f": (7, "@6,11,3,3,75,180 3,0;0.5,10 6.5,10"), "g": (11, "@5,5,4,5,0,360;9,10 9,-1 @5,-1,4,3,360,210"),
    "h": (11, "1,14 1,0;1,6 @5,6,4,4,180,0 9,0"), "i": (3, "1,10 1,0;1,13.6 1,13.6"), "j": (5, "3,10 3,-1 @1,-1,2,3,360,270;3,13.6 3,13.6"),
    "k": (9, "1,14 1,0;8,10 1,4;3.6,6.2 8.5,0"), "l": (3, "1,14 1,0"),
    "m": (17, "1,10 1,0;1,6.5 @4.5,6.5,3.5,3.5,180,0 8,0;8,6.5 @11.5,6.5,3.5,3.5,180,0 15,0"), "n": (11, "1,10 1,0;1,6 @5,6,4,4,180,0 9,0"),
    "o": (10, "@5,5,4,5,0,360"), "p": (10, "1,10 1,-4;@5,5,4,5,0,360"), "q": (11, "@5,5,4,5,0,360;9,10 9,-4"), "r": (7, "1,10 1,0;1,6 @5,6,4,4,180,75"),
    "s": (9, "@4.5,7.5,3.3,2.5,30,270 @4.5,2.5,3.5,2.5,90,-150"), "t": (8, "3.5,13.5 3.5,3 @6.5,3,3,3,180,285;1,10 7,10"),
    "u": (11, "1,10 1,4 @5,4,4,4,180,360 9,4;9,10 9,0"), "v": (10, "1,10 4.8,0 8.6,10"), "w": (14, "1,10 4,0 7,10 10,0 13,10"),
    "x": (9, "1,10 8,0;8,10 1,0"), "y": (10, "1,10 5,0;9,10 3.4,-4 1.5,-4"), "z": (9, "1,10 8,10 1,0 8,0"),
    "A": (12, "1,0 6,14 11,0;3,4.8 9,4.8"), "B": (11, "1,0 1,14 5.5,14 @5.5,10.7,3.3,3.3,90,-90 1,7.4;5.5,7.4 @5.8,3.7,3.9,3.7,90,-90 1,0"),
    "C": (12.5, "@7,7,6,7,45,315"), "D": (12, "1,0 1,14 5,14 @5,7,6,7,90,-90 1,0"), "E": (10, "9,14 1,14 1,0 9,0;1,7.4 8,7.4"),
    "F": (9.5, "9,14 1,14 1,0;1,7.4 8,7.4"), "G": (14, "@7,7,6,7,45,360 8,7"), "H": (12, "1,0 1,14;11,0 11,14;1,7.4 11,7.4"), "I": (3, "1,0 1,14"),
    "J": (8.5, "7,14 7,4 @4,4,3,4,360,180"), "K": (11, "1,0 1,14;10,14 1,5.5;4.3,8.6 10.5,0"), "L": (9.3, "1,14 1,0 8.5,0"),
    "M": (14, "1,0 1,14 7,3 13,14 13,0"), "N": (12, "1,0 1,14 11,0 11,14"), "O": (14.4, "@7.2,7,6.2,7,0,360"),
    "P": (10.3, "1,0 1,14 5.5,14 @5.5,10,4,4,90,-90 1,6"), "Q": (14.4, "@7.2,7,6.2,7,0,360;8.5,3.5 13,-1"),
    "R": (11, "1,0 1,14 5.5,14 @5.5,10,4,4,90,-90 1,6;5.5,6 10,0"), "S": (11, "@5.5,10.4,4.2,3.6,30,270 @5.5,3.4,4.5,3.4,90,-150"),
    "T": (11, "5.5,0 5.5,14;0.5,14 10.5,14"), "U": (12, "1,14 1,5 @6,5,5,5,180,360 11,14"), "V": (12, "1,14 6,0 11,14"),
    "W": (16, "1,14 4.5,0 8,14 11.5,0 15,14"), "X": (11, "1,14 10,0;10,14 1,0"), "Y": (12, "1,14 6,7 11,14;6,7 6,0"), "Z": (11, "1,14 10,14 1,0 10,0"),
    "0": (10.5, "@5.2,7,4.2,7,0,360"), "1": (8, "1.5,11 5,14 5,0"), "2": (10.5, "@5,10,4,4,165,-30 1,0 9.5,0"),
    "3": (10.5, "@5,10.5,3.7,3.5,150,-90 @5,3.6,4.2,3.6,90,-150"), "4": (10.8, "7.5,0 7.5,14 1,4 10,4"), "5": (10.5, "8.5,14 2,14 1.5,7.8 @5,4.6,4.3,4.6,120,-150"),
    "6": (10.5, "@5.2,4.5,4.2,4.5,0,360;7.5,14 1.6,6.5"), "7": (10.5, "1,14 9.5,14 4,0"), "8": (10.5, "@5.2,10.6,3.5,3.4,0,360;@5.2,3.7,4.2,3.7,0,360"),
    "9": (10.5, "@5.2,9.5,4.2,4.5,0,360;8.8,7.5 3.2,0"),
    ".": (3.4, "1.2,0.3 1.2,0.3"), ",": (3.8, "1.8,0.4 0.9,-2.6"), ":": (3.4, "1.2,0.6 1.2,0.6;1.2,9 1.2,9"), "-": (7.5, "1,5.5 6,5.5"), "+": (10.5, "1,6 9,6;5,10 5,2"),
    "&": (13, "11.5,0 2.8,9.5 @5.2,11.3,2.7,2.7,210,-30 @5,3.8,4,3.8,105,360 10.5,6.5"), "/": (8, "1,-1 7,15"), "%": (14, "@3.4,11,2.4,3,0,360;@10.6,3,2.4,3,0,360;10.5,14 3.5,0"), "(": (5, "4,15 1.5,10 1.5,4 4,-1"), ")": (5, "1,15 3.5,10 3.5,4 1,-1"),
    "<": (10, "8,11 1,6 8,1"), ">": (10, "2,11 9,6 2,1"), "'": (3, "1,14 1,11"), "~": (11, "1,5.5 3.2,7.6 7.2,5.4 9.5,7.5"), "=": (10.5, "1,8 9,8;1,4 9,4"),
}


def _direction(degrees: int) -> tuple:
    """Cosine and sine, for steps of 15 degrees, from a table: the same number on every computer."""
    step = degrees // 15 % 24
    quarter, rest = divmod(step, 6)
    c, s = COSINE[rest], COSINE[6 - rest]
    return ((c, s), (-s, c), (-c, -s), (s, -c))[quarter]


def _strokes(text: str) -> list:
    """The lines (x0, y0, x1, y1) of a letter."""
    lines = []
    for stroke in filter(None, text.split(";")):
        points = []
        for part in stroke.split():
            if part[0] != "@":
                points.append(tuple(map(float, part.split(","))))
                continue
            x, y, rx, ry, first, last = map(float, part[1:].split(","))
            step = 15 if last > first else -15
            for degrees in range(int(first), int(last) + (1 if step > 0 else -1), step):
                c, s = _direction(degrees)
                points.append((x + rx * c, y + ry * s))
        lines += [(*a, *b) for a, b in zip(points, points[1:])]
    return lines


def _distance2(px, py, x0, y0, x1, y1):
    """From a point to a line, squared."""
    dx, dy = x1 - x0, y1 - y0
    long2 = dx * dx + dy * dy
    t = ((px - x0) * dx + (py - y0) * dy) / long2 if long2 else 0.0
    t = 0.0 if t < 0.0 else 1.0 if t > 1.0 else t
    ex, ey = x0 + t * dx - px, y0 + t * dy - py
    return ex * ex + ey * ey


def _cover(lines, half):
    """How much a pen of this half width covers each point: {(x, y): 17 to 255}, in 15 steps, so that a picture has few colors and its file is small."""
    cover = {}
    for x0, y0, x1, y1 in lines:
        reach = half + 1
        for y in range(int(min(y0, y1) - reach), int(max(y0, y1) + reach) + 1):
            for x in range(int(min(x0, x1) - reach), int(max(x0, x1) + reach) + 1):
                part = half + 0.5 - _distance2(x + 0.5, y + 0.5, x0, y0, x1, y1) ** 0.5
                if part > 0:
                    cover[x, y] = max(cover.get((x, y), 0), 17 * min(15, int(part * 15 + 1)))
    return cover


def text_width(text: str, size: float) -> float:
    return (sum(GLYPHS[letter][0] + SPACE for letter in text) - SPACE) * size / CAP


class Canvas:
    def __init__(self, width: int, height: int, colour: tuple):
        self.width, self.height = width, height
        self.rows = [bytearray(bytes(colour) * width) for _ in range(height)]

    def _blend(self, x: int, y: int, colour: tuple, alpha: int) -> None:
        if 0 <= x < self.width and 0 <= y < self.height:
            row, at = self.rows[y], 3 * x
            for i in range(3):
                row[at + i] += (colour[i] - row[at + i]) * alpha // 255

    def rect(self, x, y, w, h, colour, alpha=255, radius=0) -> None:
        """An area, with round corners if wanted. alpha: how much it hides, 255 is all."""
        x, y, w, h = round(x), round(y), round(w), round(h)
        for line in range(max(0, y), min(self.height, y + h)):
            edge = min(line - y, y + h - 1 - line)
            inset = 0.0
            if edge < radius:
                up = radius - edge - 0.5
                inset = radius - (radius * radius - up * up) ** 0.5
            whole, first, last = int(inset), max(0, x + int(inset)), min(self.width, x + w - int(inset))
            if last <= first:
                continue
            if inset:  # both ends in part
                part = int((1 - (inset - whole)) * alpha)
                self._blend(first, line, colour, part)
                self._blend(last - 1, line, colour, part)
                first, last = first + 1, last - 1
            row = self.rows[line]
            if alpha == 255:
                row[3 * first:3 * last] = bytes(colour) * (last - first)
            else:
                for i in range(3):
                    table = bytes(v + (colour[i] - v) * alpha // 255 for v in range(256))
                    row[3 * first + i:3 * last + i:3] = row[3 * first + i:3 * last + i:3].translate(table)

    def frame(self, x, y, w, h, colour, thick=2) -> None:
        self.rect(x, y, w, thick, colour)
        self.rect(x, y + h - thick, w, thick, colour)
        self.rect(x, y, thick, h, colour)
        self.rect(x + w - thick, y, thick, h, colour)

    def line(self, x0, y0, x1, y1, colour, thick=2.0) -> None:
        for (x, y), alpha in _cover([(x0, y0, x1, y1)], thick / 2).items():
            self._blend(x, y, colour, alpha)

    def dashes(self, x, y0, y1, colour) -> None:
        """An upright dashed line."""
        for y in range(round(y0), round(y1), 10):
            self.rect(x, y, 1, min(5, y1 - y), colour)

    def disc(self, x, y, radius, colour) -> None:
        self.line(x, y, x, y, colour, 2 * radius)

    def text(self, x, y, text, size, colour, align="left", edge=None, room=None, glyphs={}) -> None:
        """One line of words. y: the middle of its capital letters. align: which part of the words stands at x. room: so wide it may be."""
        wide = text_width(text, size)
        x -= {"left": 0, "middle": wide / 2, "right": wide}[align]
        if wide > (room or self.width) or x < 0 or x + wide > self.width or not size / 2 <= y <= self.height - size * 0.8:
            raise ValueError(f"no room for the words: {text!r}")
        for colour_now, more in ((edge, 1.2), (colour, 0.0)):
            at = x
            for letter in text if colour_now else "":
                place, quarter = divmod(round(at * 4), 4)  # letters stand at quarters of a point
                key = letter, size, more, quarter
                if key not in glyphs:
                    scale = size / CAP
                    lines = [(a * scale + quarter / 4, size / 2 - b * scale, c * scale + quarter / 4, size / 2 - d * scale) for a, b, c, d in _strokes(GLYPHS[letter][1])]
                    glyphs[key] = _cover([tuple(v + 64 for v in line) for line in lines], size * 0.062 + 0.15 + more)  # + 64: int() rounds down there
                for (px, py), alpha in glyphs[key].items():
                    self._blend(place + px - 64, round(y) + py - 64, colour_now, alpha)
                at += (GLYPHS[letter][0] + SPACE) * size / CAP

    def crop(self, x, y, w, h):
        part = Canvas(0, 0, (0, 0, 0))
        part.width, part.height, part.rows = w, h, [row[3 * x:3 * (x + w)] for row in self.rows[y:y + h]]
        return part

    def paste(self, x, y, other) -> None:
        for n, row in enumerate(other.rows):
            self.rows[y + n][3 * x:3 * (x + other.width)] = row

    def shrink(self, times: int):
        """A smaller copy: each of its points is the average of times x times points."""
        small = Canvas(self.width // times, self.height // times, (0, 0, 0))
        for y, row in enumerate(small.rows):
            lines = self.rows[y * times:(y + 1) * times]
            for i in range(3):
                parts = [line[3 * k + i:3 * times * small.width:3 * times] for line in lines for k in range(times)]
                row[i::3] = bytes(sum(values) // (times * times) for values in zip(*parts))
        return small


def _chunk(tag: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


QUALITY = 90  # of a JPEG file


def encode(canvas: Canvas) -> tuple:
    """(".png" or ".jpg", the file). A menu has few colors and stays exact as PNG; what shows a scene is a JPEG file."""
    points = [[bytes(row[i:i + 3]) for i in range(0, len(row), 3)] for row in canvas.rows]
    colours = sorted(set().union(*points))
    if len(colours) > 256:
        room = 3 * canvas.width * canvas.height + 4096
        out = (C.c_uint8 * room)()
        size = frame().jpeg_write(b"".join(canvas.rows), canvas.width, canvas.height, QUALITY, out, room)
        if size > room:
            raise ValueError("no room for the file")
        return ".jpg", bytes(out[:size])
    number = {colour: i for i, colour in enumerate(colours)}
    raw = b"".join(b"\0" + bytes(number[p] for p in row) for row in points)
    head = struct.pack(">IIBBBBB", canvas.width, canvas.height, 8, 3, 0, 0, 0)
    return ".png", b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", head) + _chunk(b"PLTE", b"".join(colours)) + _chunk(b"IDAT", zlib.compress(raw, 9)) + _chunk(b"IEND", b"")


def chunks(png: bytes) -> list:
    """The parts of a PNG file: [(name, data)]."""
    parts, at = [], 8
    while at < len(png):
        size = struct.unpack_from(">I", png, at)[0]
        parts.append((png[at + 4:at + 8], png[at + 8:at + 8 + size]))
        at += 12 + size
    return parts


def content(file: bytes) -> list:
    """What a picture shows. Two computers can pack the points of a PNG file into other bytes, so files are compared by this. A JPEG file is the
    same everywhere."""
    if file[:2] == b"\xff\xd8":
        return [(b"JPEG", file)]
    return [(name, data) for name, data in chunks(file) if name != b"IDAT"] + [(b"IDAT", zlib.decompress(b"".join(d for n, d in chunks(file) if n == b"IDAT")))]
