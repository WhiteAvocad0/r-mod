# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of R Mod's own pages in Canon's menu (--video-menu), where the video tools of an image are set.

The entry Battery info. of the Setup menu opens it. video_menu_hook.S answers Canon's two questions about the entry (tools/video_menu.py),
video_page.c opens the page and hears what is chosen, video_page_form.c describes it for Canon, video_rows.c has its rows, video_settings.c the
values, video_marker_numbers.c the numbers of the markers and video_settings_file.c their two files on the card. Canon finds the description in the table of live_table.c, as it finds the key to the
colours of false color.

Admits the choice, names the guard pages and checks the linked image: the bindings to Canon's functions, the names of the files, the places of the
state and what each file imports. tools/video_menu.py checks the hooks.
"""
from __future__ import annotations

import re
import struct

import canon_names
import false_color_key
import quick_row

OFF = "off"
FLAG = "--video-menu"
CHOICES = (OFF, "on")
GUARD_EXTENSION = "video-menu-guards.json"  # guard pages only; the two hooks are those of --scopes
LIVE_MODULES = ("live_dialog", "live_dialog_items", "live_table")  # shared with the key to the colours
IMPORTS = {  # what each object may take from the rest of the image
    "video_page": {"video_line", "video_line_number", "video_movie_lines", "video_number_form", "video_number_open", "video_number_text",
                   "live_table_in_use", "live_table_number", "live_table_put", "live_table_ready", "root_mod_active", "video_page_columns",
                   "video_page_form", "video_pages", "video_row_grey", "video_row_height", "video_setting_choose", "video_setting_chosen",
                   "video_setting_most", "video_setting_values", "video_settings_state"},
    "video_page_form": {"live_dialog_api", "video_pages"},
    "video_number_form": {"live_dialog_api"},
    "video_number_page": {"video_line", "video_line_choose", "video_line_number", "video_line_part", "video_number_digit", "video_number_step",
                          "video_page_api", "video_page_colours", "video_page_dialog", "video_page_make", "video_page_number", "video_page_over",
                          "video_page_state", "video_page_text", "video_page_title", "video_number_words"},
    "video_line": set(),
    "video_rows": {"scopes_state", "video_setting_chosen"},
    "video_settings": {"video_choice_state", "video_marker_from_file", "video_marker_to_file", "video_marker_use"},
    "video_marker_numbers": set(),
    "canon_histogram": {"live_dialog_api", "live_dialog_cancelled", "live_request_answer", "live_request_claim", "live_request_free", "live_request_log",
                        "live_request_post", "live_request_timers", "scopes_api", "scopes_state", "video_setting_is"},
    "video_settings_file": {"root_mod_active", "video_page_busy", "video_settings_from_choice", "video_settings_from_file", "video_settings_state",
                            "video_settings_to_file", "video_settings_use"},
}
MARKER_IMPORTS = {  # and what they take more in an image with markers, for the pages of the markers
    "video_page": {"video_marker_chosen", "video_marker_range", "video_number_words", "video_row_for", "video_row_shows"},
    "video_number_page": {"video_marker_choose", "video_marker_chosen", "video_marker_range"},
    "video_marker_numbers": {"video_settings_state"},
}
OWN_MODULES = tuple(IMPORTS)
C_MODULES = (*OWN_MODULES, *LIVE_MODULES)
SOURCE_NAMES = ("video_page.h", "video_page_canon.h", "video_settings.h", "canon_histogram.h", "canon_histogram_canon.h", "video_line.h", "video_marker_numbers.h", "video_number_page.h", "video_number_canon.h", *(f"{name}.c" for name in OWN_MODULES))
TOOL_NAMES = ("video_page.py", GUARD_EXTENSION)

SYMBOLS = ("video_page_step", "video_page_open", "video_page_form", "video_page_api", "video_page_state", "video_pages",
           "video_settings_use", "video_settings_state", "canon_histogram_step", "canon_histogram_api", "canon_histogram_state", "scopes_trace_run",
           "scopes_trace_state", "scopes_marks_step", "scopes_marks_api", "scopes_marks_state", "video_number_api", "video_number_state", "video_marker_state")
OBJECTS = {"video_number_state": 188, "video_settings_state": 224, "canon_histogram_state": 92, "scopes_trace_state": 596, "scopes_marks_state": 56}  # bytes in our own memory
NUMBERS = 30  # of the markers, places in the file, 2 bytes each
FILE_PATHS = (b"B:/RMODTOOL.CFG\0", b"B:/RMODTOO2.CFG\0")
OWN_CALLS = 4  # the first entries of struct video_page_api: read, write, ask and root_mod_active
FRAME_CALLS = ("FRAME_OBJECT_MAKE", "FRAME_OBJECT_SET", "FRAME_OBJECT_SHOW")  # struct scopes_marks_api
NUMBER_CALLS = ("PAGE_FRAMES", "PAGE_FOCUS", "TOUCH_IS_ON", "TOUCH_ONLY", "TOUCH_LOOK", "DIALOG_MOVE")  # struct video_number_api, behind two of our own
# Canon's functions behind them, in their order there
CALLS = tuple(canon_names.NAMES[name].number for name in (
    "PAGE_MAKE", "PAGE_DIALOG", "PAGE_TITLE", "PAGE_MENU_FIELD", "PAGE_TOUCH", "PAGE_ROWS", "PAGE_TOUCH_FIELDS", "PAGE_SHOW", "PAGE_REMOVE",
    "PAGE_ROW_EVENT", "PAGE_LIST_OPENS", "PAGE_LIST_CLOSES", "DIALOG_LISTS", "DIALOG_SET", "DIALOG_GET", "DIALOG_FOCUS", "DIALOG_LIST_VALUE",
    "DIALOG_DRAW", "DIALOG_LIST_GREY", "DIALOG_ITEM_VISIBLE", "PAGE_TITLE_DIALOG", "REASON_MAKE", "REASON_OPEN",
    "TOUCH_STATE", "TOUCH_FIELDS", "DRAWING_LOCK", "DRAWING_HOLD", "DRAWING_UNLOCK", "DRAWING_RESUME"))


def admit(choice: str | None) -> str:
    """The choice of a build; None is off."""
    choice = OFF if choice is None else choice
    if choice not in CHOICES:
        raise ValueError(f"unknown {FLAG} {choice!r}; choose one of {', '.join(CHOICES)}")
    return choice


def enabled(choice: str) -> bool:
    return choice != OFF


def defines(choice: str) -> list[str]:
    """For the compiler. Without the option nothing of this is in the image."""
    return ["-DR5_VIDEO_MENU=1"] if enabled(choice) else []


def page_bytes(*, colors: bool, markers: bool, row: bool = False) -> int:
    """struct video_page_state: a piece for each page with rows, and what the markers need more."""
    return 532 + 96 * (false_color_key.menu_pages(colors=colors, markers=markers, row=row) - 1) + 16 * markers


def facts(choice: str) -> dict:
    """What build.json says about the page."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"facts of the page need {FLAG}")
    return {"choice": choice, "opened_by": 'the entry "Battery info." of Canon\'s Setup menu', "drawn_by": "Canon's menu",
            "kept_in": [path[3:-1].decode() for path in FILE_PATHS]}


def check_object(name: str, undefined: str, disassembly: str, *, screenshot: bool, row: bool = False, playback: bool = False,
                 markers: bool = False) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction."""
    if name in LIVE_MODULES:
        false_color_key.check_object(name, undefined, disassembly)
        return
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {n for n in imports if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    # The files of the screenshot come first, so the file of the settings asks for them
    allowed = IMPORTS[name] | ({"one_press_state", "inject_guard"} if screenshot and name == "video_settings_file" else set())
    allowed = allowed | MARKER_IMPORTS.get(name, set()) if markers else allowed
    allowed = quick_row.imports(name, allowed) if row else allowed
    if playback and name == "video_rows":  # its rows are not grey in photo mode, so it does not ask what hinders the diagram (tools/counted.py)
        allowed = allowed - {"scopes_state"}
    if imports != allowed:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(imports ^ allowed)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def _check_calls(data: bytes, symbols: dict) -> None:
    """The bindings of the pages: three functions of our own, the question whether the boot checks passed, then Canon's. And those of
    canon_histogram.c, scopes_marks.c and video_number_page.c."""
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    at = symbols["_resident_load_offset"] + symbols["video_page_api"] - start
    *own, active = struct.unpack_from(f"<{OWN_CALLS}I", data, at)
    calls = struct.unpack_from(f"<{len(CALLS)}I", data, at + 4 * OWN_CALLS)
    if any(not f & 1 or not start <= f < end for f in own) or active != symbols.get("root_mod_active", -1) | 1 or calls != CALLS:
        raise ValueError("linked video page API table mismatch")
    for table, own, names in (("canon_histogram_api", 0, ("HISTOGRAM_SHOW",)), ("scopes_marks_api", 0, FRAME_CALLS), ("video_number_api", 2, NUMBER_CALLS)):
        linked = struct.unpack_from(f"<{own + len(names)}I", data, symbols["_resident_load_offset"] + symbols[table] - start)
        if any(not f & 1 or not start <= f < end for f in linked[:own]) or linked[own:] != tuple(canon_names.NAMES[name].number for name in names):
            raise ValueError(f"linked {table} table mismatch")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, *, row: bool = False, colors: bool = False, markers: bool = False,
                  minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("symbols of the page missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("video menu: Canon heap floor")
    false_color_key.check_live(data, symbols, sizes, pages=false_color_key.menu_pages(colors=colors, markers=markers, row=row), row=row)
    false_color_key.check_objects(symbols, sizes, {**OBJECTS, "video_page_state": page_bytes(colors=colors, markers=markers, row=row),
                                                   "video_marker_state": 2 * NUMBERS * (3 if markers else 1), **(quick_row.MENU_OBJECTS if row else {})})
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name not in (*OBJECTS, "video_page_state", "video_marker_state") and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    _check_calls(data, symbols)
    if any(data.count(path) != 1 for path in FILE_PATHS):
        raise ValueError("the names of the files with the settings differ")
    return {**t, "state_address": symbols["video_page_state"], "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
