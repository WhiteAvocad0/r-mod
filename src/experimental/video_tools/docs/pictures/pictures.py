# SPDX-License-Identifier: GPL-2.0-or-later
"""The pictures of the user guide, one function each. A new one: write a function with @picture, run the program, and put the picture into
the guide. The pages of the menu need nothing: each page of video_rows.c has its picture by itself.

One set of pictures serves all languages. So there are no words in them but those that stand on the camera's screen; a mark, A or 1, leads to the
text of the guide. Which rows, words, buttons and places there are comes from the C files; how menus and buttons look does not.
"""
import scenes
from camera import BUTTON, FIELD, GREY, GROUND, LINE_KIND, MIDDLE, PICTURE, RIGHT, TEXT, WORD, Camera, MenuRow
from canvas import Canvas

PAPER, PANEL, EDGE = (24, 29, 36), (38, 46, 56), (74, 86, 101)
INK, PALE, ACCENT, ORANGE, YELLOW = (232, 237, 242), (158, 170, 184), (64, 190, 174), (255, 150, 40), (250, 214, 40)
BLACK, WHITE = (0, 0, 0), (255, 255, 255)
LINES = {"Yellow": YELLOW, "Blue": (60, 110, 240), "Green": (60, 200, 90), "Red": (225, 60, 50), "Black": BLACK, "Gray": (135, 135, 135), "White": WHITE}  # markers
GAP = 12
# Rear screen and viewfinder: the points of the display, and where the live picture stands on it (scopes_look.c)
SCREEN, LIVE = (1024, 682), (0, 53, 1024, 576)
FINDER, FINDER_LIVE = (1600, 1200), (96, 204, 1408, 792)
FIRST_ROW, WAVEFORM_ROW, VECTOR_ROW, LINE_ROW = 1, 2, 3, 4  # quick_row.h

PICTURES = {}


def picture(function):
    PICTURES[function.__name__.replace("_", "-")] = function
    return function


def mark(canvas, x, y, word):
    canvas.disc(x, y, 17, PAPER)
    canvas.disc(x, y, 15, ACCENT)
    canvas.text(x, y, word, 15, PAPER, "middle")


def point(canvas, x, y, away, word):
    """A dot on the very place, and its letter beside it."""
    canvas.line(x, y, x + away[0], y + away[1], PAPER, 5)
    canvas.line(x, y, x + away[0], y + away[1], ACCENT, 2)
    canvas.disc(x, y, 7, PAPER)
    canvas.disc(x, y, 5, ACCENT)
    mark(canvas, x + away[0], y + away[1], word)


def pairs(camera, parts, **more):
    """Below each other: a scene, and beside it the diagram that these choices show of it, on black. Marked A, B, C. more: for each diagram, a list of
    what Camera.diagram() takes."""
    shown = []
    for n, (scene, choices) in enumerate(parts):
        camera.reset()
        for title, values in choices.items():
            camera.choose_line(values) if title == LINE else camera.choose(title, values)
        shown.append((scene, camera.diagram(scene, **{name: values[n] for name, values in more.items()})))
    wide = max(diagram.w for _, diagram in shown)
    canvas = Canvas(GAP + 456 + GAP + wide + GAP, GAP + sum(diagram.h + GAP for _, diagram in shown), PAPER)
    y = GAP
    for n, (scene, diagram) in enumerate(shown):
        scene.draw(canvas, GAP, y, 456, 256)
        if diagram.kind == LINE_KIND:
            canvas.rect(GAP, y + 256 * diagram.line // scenes.HIGH - 1, 456, 2, ORANGE)
        canvas.rect(GAP + 456 + GAP, y, diagram.w, diagram.h, BLACK)
        diagram.draw(canvas, GAP + 456 + GAP, y, diagram.w, diagram.h, opacity=255)
        if len(shown) > 1:
            mark(canvas, GAP + 432, y + 232, "ABC"[n])
        y += diagram.h + GAP
    return canvas


# ---- the live picture ----
def draw_markers(canvas, camera, display, area, place=(0, 0, 1.0)):
    """The markers that are chosen, for a picture that has this area on the display. place: where the upper left corner of the display lies on the canvas, and
    how much smaller it is there."""
    left, top, part = place
    for x, y, w, h, colour in camera.markers(display, area):
        x, y, w, h = left + x * part, top + y * part, max(2, w * part), max(2, h * part)
        if colour.startswith("Mask"):
            canvas.rect(x, y, w, h, BLACK, int(colour.split()[1][:-1]) * 255 // 100)
        else:
            canvas.rect(x, y, w, h, LINES[colour])


def screen(camera, scene, markers=False, finder=0, **more):
    """A display with the live picture and the diagram that is chosen for it. more: what Camera.diagram() takes."""
    size, live = ((SCREEN, LIVE), (FINDER, FINDER_LIVE))[finder]
    canvas = Canvas(*size, BLACK)
    scene.draw(canvas, *live)
    if markers:
        draw_markers(canvas, camera, size, live)
    shown = camera.diagram(scene, finder, **more)
    if shown.spot:
        x, y, w, h = live
        left, right, top, bottom = shown.e0 * w // 2048, shown.e1 * w // 2048, shown.e2 * h // 1080, shown.e3 * h // 1080
        canvas.frame(x + left, y + top, right - left, bottom - top, ORANGE, 3 + finder)
    if shown.kind == LINE_KIND:
        x, y, w, h = live
        canvas.rect(x, y + h * shown.line // scenes.HIGH - 1, w, 3 + finder, ORANGE)
    shown.draw(canvas, shown.x, shown.y, shown.w, shown.h)
    return canvas


def buttons(canvas, items, steps):
    """The quick row, the panel, the hint or the key to the colors. steps: how many the display has each way."""
    across, down = canvas.width / steps[0], canvas.height / steps[1]
    is_open = sum(item.kind == BUTTON for item in items) > 1
    for item in items:
        x, y, w, h = item.x * across, item.y * down, item.w * across, item.h * down
        if item.kind == GROUND:
            canvas.rect(x, y, w, h, BLACK)
        elif item.kind == BUTTON:
            canvas.rect(x, y, w, h, ACCENT if item.colour == 1 else PANEL, 255 if item.colour else 190, radius=9)
        elif item.kind == FIELD:
            canvas.rect(x, y, w, h, YELLOW)
        elif item.kind == WORD:
            canvas.text(x + w / 2, y + h / 2, item.label, item.points * down * 0.66, WHITE, "middle", edge=BLACK, room=w + 2)
        elif item.kind == TEXT:
            side = item.colour & (MIDDLE | RIGHT)
            canvas.text(x + (0, w / 2, w)[side], y + h / 2, item.label, item.points * down * 0.66, PALE if item.colour & GREY else WHITE, ("left", "middle", "right")[side], room=w + 2)
        elif item.kind == PICTURE:
            symbol(canvas, x + w / 2, y + h / 2, is_open)


def symbol(canvas, x, y, close):
    """What stands on the button that opens the row and closes it."""
    if close:
        canvas.line(x - 13, y - 13, x + 13, y + 13, WHITE, 5)
        canvas.line(x - 13, y + 13, x + 13, y - 13, WHITE, 5)
        return
    for n, high in enumerate((8, 17, 27, 34, 22, 12)):
        canvas.rect(x - 24 + 8 * n, y + 18 - high, 7, high, WHITE)


@picture
def overview(camera):
    canvas = screen(camera, scenes.interview(), markers=True)
    buttons(canvas, camera.row(), (720, 480))
    mark(canvas, 772, 250, "1")
    mark(canvas, 342, 150, "2")
    mark(canvas, 680, 641, "3")
    return canvas


# ---- how to read a diagram ----
# The pages, as the C files name them
MAIN, WAVE, VECTOR, EXTENDED, TRACE = "Assistance Functions", "Waveform Settings", "Vectorscope Settings", "Extended Settings", "Trace and Lines"
MARKERS, CENTER, FRAMES, USERS, SIZES, PLACES = "Markers", "Center Marker", "Frames and Masks", "User Markers", "Marker Size", "Marker Position"
SIZE, GAIN, LINE = "Size: LCD/VF", "Gain", "Select Line"
LARGE = {WAVE: {SIZE: "2x"}}
PARADE = {WAVE: {SIZE: "2x", "Type": "RGB"}}
SCOPE = {MAIN: {"WFM Function": "Vectorscope"}}
NO_MARKERS = {CENTER: {"Color": "Off"}, MARKERS: {"Grid Marker": "Off"}, FRAMES: {"Aspect Marker": "Off"}}  # the camera of the pictures starts with some


def choose_all(camera, choices):
    for title, values in choices.items():
        camera.choose(title, values)


@picture
def waveform(camera):
    """The scene, and below it its waveform just as wide."""
    camera.choose(WAVE, {SIZE: "Fullscreen"})
    diagram = camera.diagram(scenes.interview())
    canvas = Canvas(1024, 576 + GAP + 512, PAPER)
    scenes.interview().draw(canvas, 0, 0, 1024, 576)
    canvas.rect(0, 576 + GAP, 1024, 512, BLACK)
    diagram.draw(canvas, 0, 576 + GAP, 1024, 512, opacity=255)
    for name, (x, y, away, away_below) in scenes.PLACES.items():
        point(canvas, x, y, away, name)
        line = 4 * (127 - int(scenes.interview().level(x / 1024, y / 576)) // 8) + 2  # four lines for each of the 128
        point(canvas, x, 576 + GAP + max(line, 8), away_below, name)
    return canvas


@picture
def select_line(camera):
    """One line has few points for each column, so the trace is weak: with Attack at Max."""
    return pairs(camera, [(scenes.interview(), {WAVE: {SIZE: "2x", "Type": LINE}, TRACE: {"Attack": "Max"}, LINE: number}) for number in (374, 880)])


@picture
def waveform_exposure(camera):
    return pairs(camera, [(scenes.interview().lit(stops), LARGE) for stops in (-2, 0, 2)])


@picture
def waveform_log(camera):
    return pairs(camera, ((scenes.interview(), LARGE), (scenes.interview().log3(), LARGE)))


@picture
def hdr_nits(camera):
    frame = scenes.interview().hdr()
    return pairs(camera, [(frame, {WAVE: {SIZE: "2x", "Vertical Scale for HDR": scale}}) for scale in ("IRE", "PQ/HLG")])


@picture
def zebra_lines(camera):
    return pairs(camera, [(scenes.interview(), {**LARGE, EXTENDED: {"Waveform Lines": "Zebra"}})], zebra=[(60, 95)])


@picture
def histogram(camera):
    choices = {MAIN: {"WFM Function": "Histogram"}, **LARGE}
    return pairs(camera, [(scenes.interview(), choices)] * 2, rgb=[False, True])


@picture
def cie(camera):
    """Two scenes side by side, and below each its diagram just as wide."""
    camera.choose(MAIN, {"WFM Function": "CIE Diagram"})
    camera.choose(VECTOR, {SIZE: "2x"})
    canvas = Canvas(3 * GAP + 2 * 512, 3 * GAP + 288 + 512, PAPER)
    for n, scene in enumerate((scenes.skin_tones(), scenes.saturated())):
        x, diagram = GAP + (512 + GAP) * n, camera.diagram(scene)
        scene.draw(canvas, x, GAP, 512, 288)
        canvas.rect(x, 2 * GAP + 288, 512, 512, BLACK)
        diagram.draw(canvas, x, 2 * GAP + 288, 512, 512, opacity=255)
        mark(canvas, x + 488, GAP + 264, "AB"[n])
    return canvas


@picture
def parade_cast(camera):
    return pairs(camera, [(scenes.WALL.lit(0, colour), PARADE) for colour in ((1, 1, 1), scenes.WARM, scenes.COOL)])


@picture
def vectorscope_boxes(camera):
    for title, values in {**SCOPE, VECTOR: {SIZE: "Fullscreen"}}.items():
        camera.choose(title, values)
    chart = scenes.BARS.filmed()
    diagram = camera.diagram(chart)
    canvas = Canvas(GAP + 456 + GAP + 512 + GAP, 512 + 2 * GAP, PAPER)
    chart.draw(canvas, GAP, GAP, 456, 512)
    canvas.rect(2 * GAP + 456, GAP, 512, 512, BLACK)
    diagram.draw(canvas, 2 * GAP + 456, GAP, 512, 512, opacity=255)
    return canvas


@picture
def vectorscope_use(camera):
    middle = {**SCOPE, VECTOR: {GAIN: "4x"}}
    return pairs(camera, ((scenes.WALL, middle), (scenes.WALL.lit(0, scenes.WARM), middle), (scenes.skin_tones(), middle)))


@picture
def false_color(camera):
    canvas = Canvas(1024, 576, PAPER)
    scenes.interview().draw(canvas, 0, 0, 1024, 576, [(first, last, colour) for first, last, colour, _ in camera.false_color()])
    for item in camera.key():  # it stands on the screen, whose picture begins at LIVE
        x, y, w, h = (item.x * 1024 / 720, item.y * 682 / 480 - LIVE[1], item.w * 1024 / 720, item.h * 682 / 480)
        if item.kind == FIELD:
            canvas.rect(x, y, w, h, camera.colour(item.colour))
            canvas.frame(x, y, w, h, WHITE, 1)
        elif item.kind == WORD:
            canvas.text(x + w / 2, y + h / 2, item.label, item.points, WHITE, "middle", edge=BLACK, room=w)
    return canvas


@picture
def false_color_levels(camera):
    """The same frame in Canon Log 3 twice. Its highest level is the one at which frame.c clips."""
    small, frame = (480, 270), scenes.interview().log3()
    canvas = Canvas(3 * GAP + 2 * small[0], 2 * GAP + small[1], PAPER)
    for n, levels in enumerate((camera.false_color(5, max(frame.points()[:])), camera.false_color())):
        x = GAP + (small[0] + GAP) * n
        frame.draw(canvas, x, GAP, *small, [(first, last, colour) for first, last, colour, _ in levels])
        mark(canvas, x + 456, GAP + 24, "AB"[n])
    return canvas


@picture
def spot(camera):
    camera.choose(WAVE, {"Type": "Line+Spot"})
    return screen(camera, scenes.interview()).crop(100, 53, 924, 530)


# ---- settings of a diagram ----
def three_sizes(camera, finder, smaller):
    """The whole display each time, so the share of its picture can be seen."""
    shown = []
    for size in ("Normal", "2x", "Fullscreen"):
        camera.choose(WAVE, {SIZE: size})
        display = screen(camera, scenes.interview(), finder=finder)
        shown.append(display.crop(0, 0, display.width // smaller * smaller, display.height // smaller * smaller).shrink(smaller))
    wide, high = shown[0].width, shown[0].height
    canvas = Canvas(GAP + 3 * (wide + GAP), high + 2 * GAP, PAPER)
    for n, display in enumerate(shown):
        canvas.paste(GAP + (wide + GAP) * n, GAP, display)
        canvas.frame(GAP + (wide + GAP) * n - 1, GAP - 1, wide + 2, high + 2, EDGE, 1)
        mark(canvas, GAP + (wide + GAP) * n + 20, GAP + high - 20, "ABC"[n])
    return canvas


@picture
def sizes(camera):
    return three_sizes(camera, 0, 3)


@picture
def sizes_finder(camera):
    camera.choose(MAIN, {"WFM: VF": "On"})
    return three_sizes(camera, 1, 5)


@picture
def opacity(camera):
    canvas = Canvas(GAP + 3 * (288 + GAP), 190 + 2 * GAP, PAPER)
    for n, value in enumerate(("100%", "Standard (60%)", "20%")):
        camera.choose(MAIN, {"WFM Opacity Level": value})
        canvas.paste(GAP + (288 + GAP) * n, GAP, screen(camera, scenes.interview()).crop(628, 246, 288, 190))
        mark(canvas, GAP + (288 + GAP) * n + 260, GAP + 162, "ABC"[n])
    return canvas


@picture
def gain(camera):
    return pairs(camera, [(scenes.green_screen(), {WAVE: {SIZE: "2x", GAIN: value, **({"Y Position": level} if level else {})}})
                          for value, level in (("1x", None), ("2x", "15%"), ("4x", "30%"))])


@picture
def attack(camera):
    return pairs(camera, [(scenes.night(), {**LARGE, TRACE: {"Attack": value}}) for value in ("Normal", "High", "Max")])


# ---- the menu ----
def menu_page(page, open_list=None):
    """A page of the menu in a look of our own. The places count from the upper left in the 720 x 480 steps of the C files."""
    scale, top = 1.25, 92
    canvas = Canvas(int(720 * scale), int((top + len(page.rows) * page.height + 16) * scale), PAPER)
    canvas.frame(0, 0, canvas.width, canvas.height, EDGE, 1)

    def words(x, y, text, size, colour, **more):
        canvas.text(x * scale, y * scale, text, size, colour, **more)
    if page.tabs:
        for name, left, wide in page.tabs:
            is_open = name == page.title
            canvas.rect(left * scale, 24 * scale, wide * scale, 46 * scale, ACCENT if is_open else PANEL, radius=8)
            words(left + page.tab_space, 47, name, 17, PAPER if is_open else PALE, room=(wide - page.tab_space) * scale)
    else:
        words(30, 46, page.title, 19, INK)
        canvas.rect(26 * scale, 70 * scale, 668 * scale, 2, ACCENT)
    for n, row in enumerate(page.rows):
        y = top + n * page.height
        if n == (open_list if open_list is not None else 0):
            canvas.rect(26 * scale, (y + 2) * scale, 668 * scale, (page.height - 4) * scale, PANEL, radius=8)
            canvas.rect(26 * scale, (y + 8) * scale, 4 * scale, (page.height - 16) * scale, ACCENT)
        colour = EDGE if row.grey else INK
        words(42, y + page.height / 2, row.name, 16, colour, room=(page.columns.value - 46) * scale)
        words(page.columns.value, y + page.height / 2, row.value, 16, EDGE if row.grey else ACCENT, room=(690 - page.columns.value) * scale)
        if row.opens:
            x, middle = 668 * scale, (y + page.height / 2) * scale
            canvas.line(x, middle - 8, x + 9, middle, INK, 2.5)
            canvas.line(x, middle + 8, x + 9, middle, INK, 2.5)
    if open_list is not None:
        row = page.rows[open_list]
        x, first = page.columns.list, top + min(open_list, len(page.rows) - len(row.values)) * page.height
        canvas.rect(x * scale, first * scale, page.columns.list_width * scale, len(row.values) * page.height * scale, PANEL)
        for n, value in enumerate(row.values):
            y = first + n * page.height
            if value == row.value:
                canvas.rect((x + 4) * scale, (y + 3) * scale, (page.columns.list_width - 8) * scale, (page.height - 6) * scale, ACCENT, radius=8)
            words(page.columns.value, y + page.height / 2, value, 16, PAPER if value == row.value else INK)
        canvas.frame(x * scale, first * scale, page.columns.list_width * scale, len(row.values) * page.height * scale, ACCENT, 2)
    return canvas


@picture
def menu_list(camera):
    page = camera.page(WAVE)
    return menu_page(page, [row.name for row in page.rows].index("Type"))


@picture
def menu_more_values(camera):
    """The page of a long list (video_page.c): six values, with the one in use among them, and the row that goes on."""
    page = camera.page(FRAMES)
    row = next(row for row in page.rows if row.name == "Marker Aspect Ratio")
    first = min(row.values.index(row.value) // 6 * 6, len(row.values) - 6)
    page.title = row.name
    page.rows = [MenuRow(value, 0, [], "Selected" if value == row.value else "", None) for value in row.values[first:first + 6]] + [MenuRow("More values", 0, [], "", None)]
    return menu_page(page)


@picture
def number_page(camera):
    """The page of Select Line (video_number_page.c). Four digits, one in the frame, and two buttons."""
    camera.choose(WAVE, {"Type": LINE})
    canvas = Canvas(900, 600, PAPER)
    canvas.frame(0, 0, 900, 600, EDGE, 1)
    canvas.text(38, 58, LINE, 19, INK)
    canvas.rect(32, 88, 836, 2, ACCENT)
    canvas.text(450, 130, "Available Range : 0~1079", 17, INK, "middle")
    for n, digit in enumerate(f"{camera.line_number():04d}"):
        x = 280 + 92 * n
        canvas.rect(x, 246, 78, 98, PANEL, radius=8)
        canvas.text(x + 39, 295, digit, 40, INK, "middle")
        if n == 0:
            canvas.frame(x, 246, 78, 98, ACCENT, 4)
            for tip, foot in ((204, 224), (386, 366)):
                canvas.line(x + 39, tip, x + 21, foot, INK, 4)
                canvas.line(x + 39, tip, x + 57, foot, INK, 4)
    for x, word in ((262, "OK"), (466, "Cancel")):
        canvas.rect(x, 474, 172, 62, PANEL, radius=8)
        canvas.text(x + 86, 505, word, 18, INK, "middle")
    return canvas


def file_name(title):
    return "menu-" + title.lower().replace(" ", "-")


# ---- the quick row ----
def row_of(camera, row, below, **more):
    canvas = screen(camera, scenes.interview(), markers=True)  # the button Marks says that they are on
    buttons(canvas, camera.row(0, row, **more), (720, 480))
    return canvas.crop(0, below, 1024, 682 - below)


@picture
def quick_row(camera):
    return row_of(camera, FIRST_ROW, 240, free=1)


@picture
def quick_row_types(camera):
    camera.choose(WAVE, {"Type": "RGB"})
    upper = row_of(camera, WAVEFORM_ROW, 436)  # its Menu stands above the row
    camera.choose(MAIN, SCOPE[MAIN])
    lower = row_of(camera, VECTOR_ROW, 490)
    canvas = Canvas(1024, upper.height + GAP + lower.height, PAPER)
    canvas.paste(0, 0, upper)
    canvas.paste(0, upper.height + GAP, lower)
    mark(canvas, 40, 94, "A")
    mark(canvas, 40, upper.height + GAP + 40, "B")
    return canvas


@picture
def quick_row_line(camera):
    """The row that moves the line: the line in the picture, its number on the button, and its waveform. With Attack at Max, as in select_line."""
    camera.choose(WAVE, {"Type": LINE})
    camera.choose(TRACE, {"Attack": "Max"})
    camera.choose_line(374)
    canvas = screen(camera, scenes.interview())
    buttons(canvas, camera.row(0, LINE_ROW), (720, 480))
    return canvas.crop(0, 150, 1024, 532)


@picture
def quick_move(camera):
    """The diagram covers a face; the button says Free, and a finger drags it over the shirt. Marked in B: where it was, and the way of the finger."""
    camera.choose(MARKERS, {"Show on": "Off"})
    upper = screen(camera, scenes.skin_tones())
    was = camera.plan()
    buttons(upper, camera.row(0, FIRST_ROW, free=1), (720, 480))
    camera.move(0, 832, 512)
    lower = screen(camera, scenes.skin_tones())
    now = camera.plan()
    lower.frame(was["x"], was["y"], was["w"], was["h"], ACCENT, 2)
    begin, end = ((plan["x"] + plan["w"] // 2, plan["y"] + plan["h"] // 2) for plan in (was, now))
    lower.line(*begin, *end, ACCENT, 6)
    lower.disc(*begin, 9, ACCENT)
    lower.disc(*end, 16, ACCENT)
    canvas = Canvas(1024, 582 + GAP + 529, PAPER)
    canvas.paste(0, 0, upper.crop(0, 100, 1024, 582))
    canvas.paste(0, 582 + GAP, lower.crop(0, 100, 1024, 529))
    mark(canvas, 40, 40, "A")
    mark(canvas, 40, 582 + GAP + 40, "B")
    return canvas


@picture
def quick_row_finder(camera):
    camera.choose(MAIN, {"WFM: VF": "On"})
    canvas = screen(camera, scenes.interview(), markers=True, finder=1)
    buttons(canvas, camera.row(1, FIRST_ROW, focus=4), (720, 540))
    return canvas.crop(80, 188, 1440, 824).shrink(2)


@picture
def quick_hint(camera):
    camera.choose(MAIN, {"WFM: VF": "On"})
    canvas = screen(camera, scenes.interview(), finder=1)
    buttons(canvas, camera.hint(), (720, 540))
    return canvas.crop(80, 188, 1440, 824).shrink(2)


@picture
def panel(camera):
    """The diagram is at the right, so the panel stands at the left."""
    canvas = Canvas(1024, 2 * 400 + GAP, PAPER)
    for n, more in enumerate(({"focus": 3}, {"open_list": "WFM Function"})):
        display = screen(camera, scenes.interview())
        buttons(display, camera.panel(MAIN, right=0, **more), (720, 480))
        canvas.paste(0, n * (400 + GAP), display.crop(0, 80, 1024, 400))
        mark(canvas, 990, n * (400 + GAP) + 30, "AB"[n])
    return canvas


@picture
def playback(camera):
    """An image in playback has no buttons of ours, and its diagram is counted by the processor."""
    choose_all(camera, {**PARADE, TRACE: {"Attack": "High"}})
    return screen(camera, scenes.skin_tones(), playback=True).crop(0, 53, 1024, 576)


# ---- markers ----
SMALL = 480, 270


def frames_with(camera, parts, numbers=(), scene=scenes.interview):
    """A frame with these markers, side by side, two in a row. numbers: for each of them, what is typed."""
    rows = (len(parts) + 1) // 2
    canvas = Canvas(3 * GAP + 2 * SMALL[0], GAP + rows * (SMALL[1] + GAP), PAPER)
    for n, choices in enumerate(parts):
        camera.reset()
        choose_all(camera, NO_MARKERS)
        for user, title, values in choices:
            camera.user = user
            camera.choose(title, values)
        for user, title, values in numbers[n] if numbers else ():
            camera.user = user
            camera.type_number(title, values)
        x, y, part = GAP + (SMALL[0] + GAP) * (n % 2), GAP + (SMALL[1] + GAP) * (n // 2), SMALL[0] / LIVE[2]
        scene().draw(canvas, x, y, *SMALL)
        draw_markers(canvas, camera, SCREEN, LIVE, (x - LIVE[0] * part, y - LIVE[1] * part, part))
        mark(canvas, x + 24, y + SMALL[1] - 24, "ABCD"[n])
    return canvas


@picture
def framing_lines(camera):
    aspect = [[(0, FRAMES, {"Aspect Marker": "Yellow", "Marker Aspect Ratio": ratio})] for ratio in ("2.39:1", "9:16")]
    return frames_with(camera, [[(0, CENTER, {"Color": "Yellow"})], [(0, MARKERS, {"Grid Marker": "Yellow"})], *aspect])


@picture
def center_marker(camera):
    """The middle of the screen, twice as large."""
    canvas = Canvas(GAP + 4 * (240 + GAP), 240 + 2 * GAP, PAPER)
    choose_all(camera, NO_MARKERS)
    for n, kind in enumerate(("Cross 1", "Cross 2", "Dot 1", "Dot 2")):
        camera.choose(CENTER, {"Color": "Yellow", "Type": kind})
        display = Canvas(*SCREEN, BLACK)
        scenes.interview().draw(display, *LIVE)
        draw_markers(display, camera, SCREEN, LIVE)
        x, part = GAP + (240 + GAP) * n, display.crop(452, 281, 120, 120)
        for y in range(240):
            row = part.rows[y // 2]
            canvas.rows[GAP + y][3 * x:3 * (x + 240)] = b"".join(row[3 * (i // 2):3 * (i // 2) + 3] for i in range(240))
        mark(canvas, x + 24, GAP + 216, "ABCD"[n])
    return canvas


@picture
def masks(camera):
    parts = [[(0, FRAMES, {"Aspect Marker": mask, "Marker Aspect Ratio": ratio})] for mask, ratio in (("Mask 50%", "2.39:1"), ("Mask 100%", "9:16"))]
    return frames_with(camera, parts, scene=scenes.skin_tones)  # its background is bright enough for the half mask


@picture
def safe_area(camera):
    safe = {"Safe Area Marker": "Yellow", "Marker Safe Area %": "90% of Side"}
    return frames_with(camera, [[(0, FRAMES, safe)], [(0, FRAMES, {"Aspect Marker": "White", "Marker Aspect Ratio": "2.39:1", **safe, "Safe Area Basis": "Aspect Marker"})]])


@picture
def user_markers(camera):
    two = [(user, title, values) for user, colour, ratio in ((0, "Yellow", "9:16"), (1, "Green", "4:5"))
           for title, values in ((f"User Marker {user + 1}", {"Color": colour}), (SIZES, {"Size Method": "Ref. Area & Ratio"}), (f"User Marker {user + 1}", {"Aspect Ratio": ratio}))]
    logo = [(0, "User Marker 1", {"Color": "Yellow"}), (0, SIZES, {"Size Method": "Pixel"}), (0, PLACES, {"Position Method": "Upper-left Coordinates"})]
    return frames_with(camera, [two, logo], [[], [(0, SIZES, {"Width": 360, "Height": 160}), (0, PLACES, {"Horizontal": 1500, "Vertical": 60})]])


def draw_all(only=()):
    """[(name, canvas)] of all pictures, each from a camera that has just started."""
    camera = Camera()
    makers = {**PICTURES, **{file_name(page.title): (lambda camera, title=page.title: menu_page(camera.page(title))) for page in camera.pages()}}
    for name in only or makers:
        camera.reset()
        yield name, makers[name](camera)
