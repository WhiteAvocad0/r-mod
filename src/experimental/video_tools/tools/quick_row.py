# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the quick row (--quick-row): the most used settings of the diagrams as buttons over the live picture.

quick_row.c opens and closes the row and does what its buttons say, quick_row_items.c lays it out, quick_line.c moves the line of Select Line, quick_keys.c hears the dials, the joystick, SET and
the depth-of-field button, quick_menu.c goes from the row to R Mod's page in Canon's menu, quick_touch.c says which finger is ours, quick_drag.c
lets the diagram follow one, and quick_tap.c changes its size with a tap. quick_hold.c lets SET or Magnify open the row in place of the depth-of-field button,
and quick_hint.c says in the viewfinder which button it is. While a clip is recorded Canon opens no menu, so video_panel.c, video_panel_go.c and
video_panel_lines.c show the pages of the menu as a panel in place of the row, from the same table (video_rows.c). Canon's window system draws the row, as it draws the key to the colours of false color.

One hook, in Canon's function for GUI events, takes a finger on the row away from Canon. --screenshot stands in the same window: with both options the
hook of the screenshot asks quick_touch_take() first, and this option brings only its guard pages.

Admits the choice, names the hook and checks the linked image: the hook with its patch record, the bindings, the place of the state, what each file imports.
"""
from __future__ import annotations

import re
import struct

import canon_names
from contracts import thumb_branch
import false_color_key

OFF = "off"
FLAG = "--quick-row"
CHOICES = (OFF, "on")
HOOK_EXTENSION = "quick-row-hooks.json"    # the hook and its guard pages
GUARD_EXTENSION = "quick-row-guards.json"  # with --screenshot, whose hook stands there: guard pages only
HOOK = (0xE04A8028, 8, "0146784808b58368", "quick_touch_entry")
SCREENSHOT_ENTRY = "combo_gui_dispatch_entry"  # combo_observe_hook.S begins with the same question
IMPORTS = {  # what each object may take from the rest of the image
    "quick_row": {"live_dialog_apply", "live_dialog_cancelled", "live_dialog_event", "live_dialog_picture", "live_dialog_step", "live_dialog_write",
                  "observer_api", "quick_line_again", "quick_line_hold", "quick_line_number", "quick_line_press", "quick_line_was_held",
                  "quick_button_long", "quick_hint_items", "quick_hint_state", "quick_hint_step", "quick_hold_step", "quick_keys_begin", "quick_keys_dial", "quick_keys_next", "quick_keys_set_down",
                  "quick_menu_press", "quick_drag_box", "quick_drag_step", "quick_menu_step", "quick_row_button", "quick_row_items", "quick_row_places",
                  "quick_tap", "quick_tap_box", "quick_touch_state", "quick_touch_tap", "root_mod_active", "scopes_clean_page", "scopes_state", "video_line", "video_line_choose", "video_page_busy",
                  "video_panel_box", "video_panel_draw", "video_panel_finger", "video_panel_key", "video_panel_open", "video_panel_state", "video_panel_step",
                  "video_marks_switch", "video_place", "video_place_choose", "video_setting_choose", "video_setting_chosen", "video_setting_values",
                  "video_settings_state"},
    "quick_row_items": {"video_number_text"},
    "quick_line": {"quick_row_put_line", "video_line", "video_line_number", "video_line_part", "video_movie_lines"},
    "quick_touch": {"live_dialog_picture", "quick_hold_take", "quick_keys_take", "quick_row_api"},
    "quick_hint": {"video_setting_chosen"},
    "quick_hold": {"live_dialog_picture", "quick_row_api", "quick_touch_state"},
    "video_panel": {"video_panel_at", "video_panel_begin", "video_panel_fit", "video_panel_from_word", "video_panel_height", "video_panel_items",
                    "video_panel_move", "video_panel_press", "video_panel_tap", "video_panel_word", "video_panel_x", "video_panel_y", "video_place",
                    "video_setting_chosen"},
    "video_panel_go": {"video_panel_count", "video_panel_reason", "video_panel_row", "video_panel_setting", "video_setting_chosen", "video_setting_values"},
    "video_panel_lines": {"video_number_text", "video_pages", "video_place", "video_row_grey", "video_setting_chosen", "video_setting_values"},
    "quick_drag": {"quick_row_put", "quick_touch_state", "scopes_look_free", "scopes_look_size", "scopes_state", "video_setting_used"},
    "quick_tap": {"quick_drag_diagram", "quick_drag_moved", "quick_row_put_size", "scopes_state", "video_setting_chosen", "video_setting_used",
                  "video_setting_values"},
    "quick_keys": {"quick_row_api", "quick_row_wants_keys"},
    "quick_menu": {"live_dialog_cancelled", "live_request_answer", "live_request_claim", "live_request_free", "live_request_post",
                   "live_request_timers", "quick_row_api", "video_page_from_row", "video_page_open"},
}
C_MODULES = tuple(IMPORTS)
MARKER_IMPORTS = {"video_panel_lines": {"video_row_shows"}}  # with the pages of the framing lines: a row can show a value of the page that it opens
MORE_IMPORTS = {  # and what the files of the diagrams and of the menu take more with this option: the place that a finger gave a diagram
    "scopes": {"scopes_look_place"}, "scopes_look": {"video_place"}, "video_page": {"video_place", "video_place_choose"},
    "video_settings_file": {"quick_row_state"},  # is it open?
}
NOT_IMPORTED = {"waveform_open_driver": {"video_choice_state"}}  # the unit is always opened: a button can switch the diagram on at any moment
SOURCE_NAMES = ("quick_row.h", "quick_row_canon.h", "video_panel.h", *(f"{name}.c" for name in C_MODULES), "quick_touch_hook.S")
TOOL_NAMES = ("quick_row.py", HOOK_EXTENSION, GUARD_EXTENSION)

SYMBOLS = ("quick_row_step", "quick_row_items", "quick_row_api", "quick_row_state", "quick_line_state", "quick_touch_take", "quick_touch_state", "quick_keys_take",
           "quick_keys_state", "quick_menu_step", "quick_menu_state", "quick_drag_step", "quick_drag_state",
           "quick_tap", "quick_tap_state", "quick_hold_take", "quick_hold_step", "quick_hold_state", "quick_hint_step", "quick_hint_state",
           "video_panel_step", "video_panel_state")
OBJECTS = {"quick_row_state": 3388, "quick_line_state": 16, "quick_touch_state": 72, "quick_keys_state": 112, "quick_menu_state": 96, "quick_drag_state": 28,
           "quick_tap_state": 8, "quick_hold_state": 28, "quick_hint_state": 12, "video_panel_state": 108}  # bytes in our own memory
ROW_BYTES = (3388, 3724, 4060)  # quick_row_state again, by the number of buttons for diagrams that the processor makes (counted.py)
MENU_OBJECTS = {"video_settings_state": 232}  # with the places of both diagrams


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
    return ["-DR5_QUICK_ROW=1"] if enabled(choice) else []


def imports(name: str, usual: set) -> set:
    """What an object of the diagrams or of the menu may take in an image with the row."""
    return (usual | MORE_IMPORTS.get(name, set())) - NOT_IMPORTED.get(name, set())


def marker_imports(name: str, markers: bool) -> set:
    """What an object of the row takes more in an image with the framing lines."""
    return MARKER_IMPORTS.get(name, set()) if markers else set()


def extension(screenshot: bool) -> str:
    """The file with the hook, or only the guard pages when the screenshot owns the window."""
    return GUARD_EXTENSION if screenshot else HOOK_EXTENSION


def asm_modules(screenshot: bool) -> tuple[tuple[str, str], ...]:
    return () if screenshot else (("quick_touch_hook.S", "quick-touch-hook.o"),)


def facts(choice: str, *, screenshot: bool) -> dict:
    """What build.json says about the row."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"facts of the quick row need {FLAG}")
    return {"choice": choice, "opened_by": 'a tap on its symbol, or the button chosen in the menu held for a second', "drawn_by": "Canon's window system",
            "touch_hook": SCREENSHOT_ENTRY if screenshot else HOOK[3], "in_the_recording": False}


def check_hooks(hooks: list[dict], *, selected: bool, screenshot: bool) -> None:
    """The window is ours exactly when the option is selected and the screenshot has not got it."""
    found = [(int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"]) for h in hooks if h["destination"] == HOOK[3]]
    if found != ([HOOK] if selected and not screenshot else []):
        raise ValueError(f"quick row hook inventory disagrees with {FLAG}")


def check_object(name: str, undefined: str, disassembly: str, more: frozenset = frozenset()) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction."""
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {n for n in imports if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    if imports != IMPORTS[name] | more:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(imports ^ (IMPORTS[name] | more))))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def _question(at: int, take: int) -> bytes:
    """Both hooks begin with it: when the event is ours, Canon's function ends here."""
    code = bytes.fromhex("2de90f50")  # push.w {r0-r3,r12,lr}
    code += thumb_branch(at + len(code), take | 1, link=True)
    return code + bytes.fromhex("0028" "bde80f50" "18bf" "7047")  # cmp r0,#0; pop.w {the same}; it ne; bxne lr


def hook_code(at: int, take: int) -> bytes:
    """The machine code of quick_touch_entry linked at `at`, with its two words."""
    code = _question(at, take)
    code += bytes.fromhex("0146" "0248" "08b5" "8368")  # Canon's four instructions, the second one with our own word
    code += bytes.fromhex("dff808f0" "00bf")  # ldr.w pc, the second word; nop, so that the words lie at a multiple of 4
    return code + struct.pack("<2I", canon_names.NAMES["GUI_QUEUE"].number, HOOK[0] + HOOK[1] | 1)


# The rest of combo_gui_dispatch_entry in combo_observe_hook.S: who changes that file changes this too. First what it writes down for the screenshot, up to
# its call of combo_capture_gui(); then all registers back, Canon's four instructions, and the way back to Canon.
SCREENSHOT_RECORD = bytes.fromhex(
    "2de93f50eff3008c354cd4f8005405f10105a5f1010303f03f0304eb03134ff0000e0168002918bf4ef0200e4168b1f5803f28bf4ef0020e89b2294a126841ea"
    "024159608168b1f5803f28bf4ef0040e89b2c268b2f5803f28bf4ef0080e41ea02419960204c2168a268914218bf4ef0010ec9b2d2b241ea02211b4c2268b2f5"
    "807f28bf4ef0100ed2b241ea024141ea0e61d960bff35b8f1d60104cc4f80054bff35b8f1ef0220f0fd14168322903d00f2901d0332908d165466c4624f00701"
    "8d46")
SCREENSHOT_RETURN = bytes.fromhex("a546ac468cf3008cbde83f500146044808b58368dff810f0")


def screenshot_hook_code(at: int, symbols: dict) -> bytes:
    """The machine code of the screenshot's hook linked at `at` in an image with the row, with its five words."""
    names = canon_names.NAMES
    code = _question(at, symbols["quick_touch_take"]) + SCREENSHOT_RECORD
    code += thumb_branch(at + len(code), symbols["combo_capture_gui"] | 1, link=True) + SCREENSHOT_RETURN
    return code + struct.pack("<5I", symbols["combo_hook_ring"], symbols["combo_worker_tick"], names["GUI_QUEUE"].number, names["UIOPE_MODE"].number,
                              HOOK[0] + HOOK[1] | 1)


def _check_hook(data: bytes, symbols: dict, screenshot: bool) -> None:
    load = symbols["_resident_load_offset"] - symbols["_resident_start"]
    entry, take = symbols[SCREENSHOT_ENTRY if screenshot else HOOK[3]], symbols["quick_touch_take"]
    if screenshot:  # its patch record is checked by tools/screenshot.py
        code = screenshot_hook_code(entry, symbols)
    else:
        code = hook_code(entry, take)
        if data.count(struct.pack("<3I", HOOK[0], entry | 1, HOOK[1]) + bytes.fromhex(HOOK[2])) != 1:
            raise ValueError("quick row: the patch record differs")
    if entry % 4 or data[load + entry:load + entry + len(code)] != code:
        raise ValueError("quick row: the linked hook differs from its source")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, *, screenshot: bool,
                  minimum_user_left: int, remaining_user_bytes: int, more_buttons: int = 0) -> dict:
    """Check the finalized image; return the linked record. more_buttons: diagrams of counted.py in it."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("symbols of the quick row missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("quick row: Canon heap floor")
    false_color_key.check_objects(symbols, sizes, {**OBJECTS, "quick_row_state": ROW_BYTES[more_buttons]})
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name not in OBJECTS and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    read, active, log, post, handle = struct.unpack_from("<5I", data, symbols["_resident_load_offset"] + symbols["quick_row_api"] - start)
    if (any(not f & 1 or not start <= f < end for f in (read, log)) or active != symbols.get("root_mod_active", -1) | 1
            or post != canon_names.NAMES["GUI_POST_EVENT"].number or handle != HOOK[0] | 1):
        raise ValueError("linked quick row API table mismatch")
    _check_hook(data, symbols, screenshot)
    return {**t, "state_address": symbols["quick_row_state"], "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
