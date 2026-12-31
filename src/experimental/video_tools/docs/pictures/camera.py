# SPDX-License-Identifier: GPL-2.0-or-later
"""The video tools as in a camera, compiled for this computer, and the diagrams that they show of a scene.

What the camera's waveform unit does is written in frame.c, by the public rule of such a diagram: each point of the picture is counted in the cell for
its place and level, or for its color. All else comes from the C files of the video tools: rows, words, start values, buttons, sizes, places, lines, limits.
"""
import ctypes as C

import scenes
from host import HERE, VIDEO_SRC, compiled, frame

U = C.c_uint32
C_FILES = ("quick_row_items", "quick_line", "quick_touch", "quick_drag", "quick_tap", "quick_keys", "quick_hold", "quick_hint", "quick_menu", "live_dialog", "video_settings",
           "video_rows", "video_page", "video_page_form", "video_line", "video_marker_numbers", "video_number_form", "video_number_page", "video_panel", "video_panel_go",
           "video_panel_lines", "scopes_look", "scopes_plan", "scopes_lines", "scopes_trace", "false_color_levels", "counted_histogram", "counted_cie", "counted_unit",
           "markers_plan", "markers_choices")
OPTIONS = ("R5_SCOPES=1", "R5_VIDEO_MENU=1", "R5_QUICK_ROW=1", "R5_HISTOGRAM=1", "R5_CIE=1", "R5_PLAYBACK=1", "R5_MARKERS=1", "R5_MARKER_LINES=3", "R5_MARKER_FRAME=2390",
           "R5_FALSE_COLOR=3", "R5_FALSE_COLOR_KEY=1")
PLAN = ("scope", "kind", "memory", "left", "top", "x", "y", "columns", "lines", "w", "h", "gain", "percent", "opacity", "spot", "e0", "e1", "e2", "e3", "line")
MAP_WORDS = 640 * 128 // 4
SIGNAL = {scenes.NORMAL: 0, scenes.LOG3: 1, scenes.PQ: 2}  # scopes.h: the scale of the lines
CODING = {scenes.NORMAL: (0, 3, 0), scenes.LOG3: (2, 5, 5), scenes.PQ: (2, 3, 3)}  # counted_picture.h: matrix, range and curve
# video_page.h: rows that open a page, Select Line, Reset Position, a number of the markers, a long list, a user marker
OPENS, NUMBER, RESETS, TYPED, LONG, USER = 0x100, 0x1FF, 0x200, 0x300, 0x400, 0x500
NOTHING = 0xFFFFFFFF
FIELD, WORD, BUTTON, PICTURE, GROUND, TEXT = range(6)  # live_dialog.h
MIDDLE, RIGHT, GREY = 1, 2, 4  # and how a text stands
COLOURS = ("Off", "Yellow", "Blue", "Green", "Red", "Black", "Gray", "White", "Mask 100%", "Mask 75%", "Mask 50%", "Mask 25%")  # markers.h, as the menu names them
MAIN, KIND = "Assistance Functions", "WFM Function"
WAVEFORM_KIND, LINE_KIND, YPBPR_KIND, RGB_KIND, VECTOR_KIND = 0, 1, 2, 4, 8  # scopes_plan.c, scopes_look.c, scopes.h
MOST = 254  # the highest count of a cell; 255 is another color


class Row(C.Structure):
    _fields_ = [("setting", U), ("name", C.c_char * 24), ("values", C.c_void_p)]


class Page(C.Structure):
    _fields_ = [("title", C.c_char * 24), ("rows", C.POINTER(Row)), ("count", U)]


class Words(C.Union):
    _fields_ = [("word", C.c_char * 8), ("text", C.c_void_p)]


class Item(C.Structure):
    _fields_ = [("kind", C.c_uint16), ("x", C.c_int16), ("y", C.c_int16), ("w", C.c_uint16), ("h", C.c_uint16), ("colour", C.c_uint16),
                ("points", C.c_uint16), ("words", Words)]


class Number(C.Structure):
    _fields_ = [("lowest", C.c_int32), ("highest", C.c_int32), ("step", U), ("point", U)]


class Columns(C.Structure):
    _fields_ = [("value", U), ("list", U), ("list_width", U)]


class Tab(C.Structure):
    _fields_ = [("left", U), ("width", U)]


class Range(C.Structure):
    _fields_ = [("first", C.c_uint16), ("last", C.c_uint16)]


class Box(C.Structure):
    _fields_ = [(name, C.c_uint16) for name in ("x", "y", "w", "h", "colour")]


class Picture(C.Structure):
    _fields_ = [(name, U) for name in ("canvas_w", "canvas_h", "x", "y", "w", "h")]


class MenuRow:
    """One row of a page as it stands on the screen now. values: what can be chosen in the row itself, or on the page of a long list. number: of the
    markers, enum video_marker_number, or None."""

    def __init__(self, name, setting, values, value, grey, opens=False, number=None):
        self.name, self.setting, self.values, self.value, self.grey, self.opens, self.number = name, setting, values, value, grey, opens, number


class MenuPage:
    """tabs: [(name, left, width)] side by side in the title line, or none."""

    def __init__(self, title, tabs, tab_space, rows, height, columns):
        self.title, self.tabs, self.tab_space, self.rows, self.height, self.columns = title, tabs, tab_space, rows, height, columns


class Diagram:
    """The cells of a diagram, and what the display makes of them."""

    def __init__(self, plan, colours, cells):
        self.__dict__.update(plan)
        self.cells = cells
        ground, second, *quarters = [colours[i:i + 4] for i in range(0, 24, 4)]
        self._looks = (U * 4 * 256 * 4)()
        for quarter, table in zip(quarters, self._looks):
            for count_, look in enumerate(table):
                look[:] = self._look(count_, ground, second, quarter)

    @staticmethod
    def _look(count_, ground, second, quarter):
        """How much is left of the picture behind a cell, and what color it adds: 0 to 65025 (255 x 255)."""
        colour, part = (second, 255) if count_ == 255 else (quarter, count_)
        hides = ground[3] * (255 - part) + colour[3] * part
        return [65025 - hides, *(g * ground[3] * (255 - part) // 255 + c * colour[3] * part // 255 for g, c in zip(ground[:3], colour[:3]))]

    def draw(self, canvas, x, y, w, h, opacity=None):
        """Into this area of a canvas. opacity: 0 to 255 instead of the chosen one."""
        nominal = self.lines + 1 & ~1  # with a gain the lowest line is left out, and its place stays free (scopes_look.c)
        for line in range(h):
            first = self.top + line * nominal // h
            rows = max(1, self.top + (line + 1) * nominal // h - first)
            if first - self.top + rows > self.lines:
                break
            out = (C.c_uint8 * (3 * w)).from_buffer(canvas.rows[y + line], 3 * x)
            frame().blend_row(out, w, b"".join(map(bytes, self.cells[first:first + rows])), self.memory, rows, self.left, self.columns, self._looks,
                              self.opacity if opacity is None else opacity)


class Camera:
    """An EOS R5 with all video tools, just started: nothing was chosen yet. There is one: all objects of this class work with the same memory."""

    def __init__(self):
        self.lib = compiled("camera", [HERE / "host_camera.c", HERE / "host_key.c", *(VIDEO_SRC / f"{name}.c" for name in C_FILES)], OPTIONS)
        self.lib.guide_title.restype = C.c_char_p
        self.lib.video_row_grey.restype = C.c_char_p
        self.lib.video_page_columns.restype = Columns
        self.lib.video_page_tab.restype = Tab
        self.lib.video_marker_range.restype = Number
        self.reset()

    # ---- the menu ----
    def reset(self):
        self.lib.guide_reset()
        self.user = 0  # whose pages the three of a user marker are

    def _page(self, n):
        return (Page * self._pages_count()).in_dll(self.lib, "video_pages")[n]

    def _pages_count(self):
        return self.lib.guide_pages()

    def pages(self):
        """All pages of the menu as they stand there now."""
        names = [self._page(n).title.decode() for n in range(self._pages_count() - 1)]  # the last one is that of a long list, and has no name
        names = [name or (f"User Marker {self.user + 1}" if n else self.lib.guide_title().decode()) for n, name in enumerate(names)]
        with_tabs = [name for n, name in enumerate(names) if self.lib.guide_has_tabs(n)]
        tabs = [(name, tab.left, tab.width) for name, tab in zip(with_tabs, map(self.lib.video_page_tab, range(len(with_tabs))))]
        pages = []
        for n, name in enumerate(names):
            page = self._page(n)
            rows = [self._row(row) for row in page.rows[:page.count]]
            pages.append(MenuPage(name, tabs if name in with_tabs else [], self.lib.guide_tab_space(), rows, self.lib.video_row_height(n), self.lib.video_page_columns(n)))
        return pages

    def _row(self, row):
        name, setting = row.name.decode(), self.lib.video_row_for(row.setting, self.user)
        grey, kind = self.lib.video_row_grey(setting), setting & 0xF00
        grey = grey and grey.decode()
        if setting == NUMBER:
            return MenuRow(name, setting, [], "" if grey else str(self.line_number()), grey)
        if kind == TYPED:
            return MenuRow(name, setting, [], "" if grey else self._number(setting - TYPED), grey, number=setting - TYPED)
        shown = setting if kind == 0 else self.lib.video_row_shows(setting) & 0xFFFFFFFF
        if shown == NOTHING:
            return MenuRow(name, setting, [], "", None, opens=kind == OPENS)
        words = [w.value.decode() for w in (C.c_char * 24 * self.lib.video_setting_most(shown)).from_address(row.values)]
        value = words[self.lib.video_setting_chosen(shown)]
        if kind in (0, LONG):
            return MenuRow(name, shown, words, value, grey, opens=kind == LONG)
        return MenuRow(name, setting, [], value, grey, opens=True)

    def _number(self, n):
        out = (C.c_char * 8)()
        self.lib.video_number_words(self.lib.video_marker_chosen(n), self.lib.video_marker_range(n).point, out)
        return out.value.decode()

    def page(self, title):
        return next(page for page in self.pages() if page.title == title)

    def choose(self, title, values):
        """Chooses by the words on the screen, so a picture fails when a word has changed: choose("Waveform Settings", {"Gain": "4x"})."""
        for name, word in values.items():
            row = next(row for row in self.page(title).rows if row.name == name)
            self.lib.video_setting_choose(row.setting, row.values.index(word))
            if next(row for row in self.page(title).rows if row.name == name).value != word:
                raise ValueError(f"{name} did not take {word}")
        self.lib.video_settings_use()

    def type_number(self, title, values):
        """The numbers of a page: type_number("Marker Size", {"Width": 960}), hundredths for a ratio."""
        for name, number in values.items():
            n = next(row for row in self.page(title).rows if row.name == name).number
            self.lib.video_marker_choose(n, number)
            if self.lib.video_marker_chosen(n) != number:
                raise ValueError(f"{name} did not take {number}")
        self.lib.video_settings_use()

    def line_number(self):
        """The line for Select Line, as the menu shows it."""
        return self.lib.video_line_number(self.lib.video_line(), self.lib.video_movie_lines())

    def choose_line(self, number):
        self.lib.video_line_choose(self.lib.video_line_part(number, self.lib.video_movie_lines()))
        self.lib.video_settings_use()
        if self.line_number() != number:
            raise ValueError(f"no line {number}")

    def move(self, vector, x, y):
        """As a finger does it: the middle of the diagram on the rear screen. vector: 0 waveform, parade and histogram, 1 vectorscope and CIE diagram."""
        self.lib.video_place_choose(vector, x // 4 | y // 4 << 8)
        self.lib.video_settings_use()

    # ---- the diagrams ----
    def _plan(self, display):
        out = (U * self.lib.guide_plan_words())()
        if not self.lib.guide_plan(display, out):
            raise ValueError("no diagram is on")
        return dict(zip(PLAN, out)), out[len(PLAN):]

    def plan(self, display=0):
        """How the diagram is counted and where it stands on this display: the names in PLAN."""
        return self._plan(display)[0]

    def diagram(self, scene, display=0, zebra=(0, 0), playback=False, rgb=False):
        """zebra: Canon's two levels in percent. playback: the scene is an image in playback. rgb: Canon's setting for the histogram."""
        self.lib.guide_zebra((U * 2)(*zebra))
        kind = next(row.value for row in self.page(MAIN).rows if row.name == KIND)
        if playback or kind not in ("Waveform Monitor", "Vectorscope"):
            return self._counted(scene, display, playback, rgb)
        plan, colours = self._plan(display)
        cells = count(plan, scene)[0]
        memory = (U * MAP_WORDS)()
        words = plan["memory"] * 10 // 32
        quarter = plan["memory"] // 4
        for y, line in enumerate(cells):  # 10 bits for a cell: the quarter of the line, then the count
            number = 0
            for x in range(len(line) - 1, -1, -1):
                number = number << 10 | line[x] << 2 | x // quarter
            memory[y * words:(y + 1) * words] = [number >> 32 * i & 0xFFFFFFFF for i in range(words)]
        self.lib.guide_finish(memory, SIGNAL[scene.curve])
        return Diagram(plan, colours, unpacked(memory, plan["memory"]))

    def _counted(self, scene, display, playback, rgb):
        """A diagram that the processor makes."""
        out, memory = (U * self.lib.guide_plan_words())(), (U * MAP_WORDS)()
        if not self.lib.guide_counted(display, int(rgb), int(playback), scene.packed(), (U * 5)(scenes.WIDE // 2, scenes.HIGH // 2, *CODING[scene.curve]), out, memory):
            raise ValueError("no diagram")
        return Diagram(dict(zip(PLAN, out)), out[len(PLAN):], unpacked(memory, out[PLAN.index("memory")]))

    # ---- false color, key, row, framing lines ----
    def false_color(self, gamma=0, clip=0):
        """[(first level, last level, color, word)] of 12 bits. gamma: Canon's number of the curve, 0 is the normal picture; clip: the highest level of 10 bits."""
        ranges = (Range * 6)()
        self.lib.false_color_levels(gamma, clip, ranges)
        items = self.key()
        fields, words = [i for i in items if i.kind == FIELD], [i for i in items if i.kind == WORD]
        return [(r.first, r.last, self.colour(f.colour), w.label) for r, f, w in zip(ranges, fields, words)]

    def colour(self, number):
        value = self.lib.guide_colour(number)
        return value >> 16 & 255, value >> 8 & 255, value & 255

    def _items(self):
        count = U.in_dll(self.lib, "guide_count").value
        items = [Item.from_buffer_copy(item) for item in (Item * 64).in_dll(self.lib, "guide_items")[:count]]
        for item in items:
            item.label = item.words.word.decode() if item.kind == WORD else C.string_at(item.words.text).decode() if item.kind == TEXT else None
        return items

    def key(self):
        if not self.lib.guide_key():
            raise ValueError("no key")
        return self._items()

    def row(self, display=0, row=0, free=0, focus=0, measure=0):
        """measure, of the CIE diagram: 0 there is none, 1 it is being measured, 2 it stands."""
        self.lib.guide_row(display, row, free, focus, measure)
        return self._items()

    def panel(self, title, open_list=None, focus=0, right=1, display=0):
        """The panel while recording. open_list: the name of the row whose values it shows."""
        page = [page.title for page in self.pages()].index(title)
        row = [row.name for row in self.page(title).rows].index(open_list) + 1 if open_list else 0
        self.lib.guide_panel(display, page, row, 0, focus, right)
        return self._items()

    def hint(self):
        self.lib.guide_hint()
        return self._items()

    def markers(self, canvas, picture, display=0):
        """The markers that are chosen: [(x, y, w, h, color)]. The color as in COLOURS."""
        boxes = (Box * 28)()
        return [(b.x, b.y, b.w, b.h, COLOURS[b.colour]) for b in boxes[:self.lib.guide_markers(display, C.byref(Picture(*canvas, *picture)), boxes)]]


def unpacked(memory, across):
    """The cells of a map, line by line."""
    words = across * 10 // 32
    out = []
    for y in range(MAP_WORDS // words):
        number = int.from_bytes(C.string_at(C.byref(memory, 4 * y * words), 4 * words), "little")
        out.append([number >> 10 * x + 2 & 255 for x in range(across)])
    return out


def count(plan, scene):
    """The cells of a diagram as the unit writes them, and how many points were counted."""
    memory, percent = plan["memory"], plan["percent"]
    high = 256 if plan["kind"] == VECTOR_KIND else 128
    cells, second = (U * (memory * high))(), (C.c_uint8 * (memory * high))()
    counted = frame().count(scene.points(), scenes.WIDE, scenes.HIGH, scene.curve, plan["kind"], plan["line"], memory, plan["gain"], percent * 1024 // 100 - 1 if percent else 0, plan["spot"],
                            (U * 4)(*(plan[f"e{i}"] for i in range(4))), cells, second)
    marked = [255 if again else min(n, MOST) for n, again in zip(cells, second)]
    if sum(cells) != counted:
        raise ValueError("points were lost")
    return [marked[y * memory:(y + 1) * memory] for y in range(high)], counted
