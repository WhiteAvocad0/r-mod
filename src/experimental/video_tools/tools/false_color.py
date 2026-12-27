# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the false color over the live picture (--false-color).

Six colours show the exposure of a movie picture. The level unit of the display does the work, the same unit that paints
Canon's zebra; false_color.c decides when its six free ranges get their levels (false_color_levels.c) and colours, and
level_ranges_driver.c, the one file that works on the unit, writes them. On which displays is fixed
when the image is built; in the camera Canon's menu item Zebra switches it.

Admits the choice, names the guard pages and checks the linked image: the bindings and the place of the state. There is no
hook: the worker does all of it.
"""
from __future__ import annotations

import re
import struct

OFF = "off"
FLAG = "--false-color"
DISPLAYS = {OFF: 0, "lcd": 1, "vf": 2, "both": 3}  # R5_FALSE_COLOR: FALSE_COLOR_REAR, FALSE_COLOR_FINDER in false_color.h
CHOICES = tuple(DISPLAYS)
GUARD_EXTENSION = "false-color-guards.json"  # guard pages only
C_MODULES = ("false_color", "false_color_levels", "level_ranges_driver")
SOURCE_NAMES = ("false_color.h", "false_color_canon.h", "level_ranges_driver.h", "this_core.h", *(f"{name}.c" for name in C_MODULES))
TOOL_NAMES = ("false_color.py", GUARD_EXTENSION)

SYMBOLS = ("false_color_step", "false_color_levels", "false_color_api", "false_color_state")
STATE_BYTES = 56  # struct false_color_state
IMPORTS = {  # what each object may take from the rest of the image
    "false_color": {"false_color_api", "false_color_levels", "level_range_off", "level_range_paint", "level_ranges_first", "level_ranges_lit",
                    "level_ranges_run"},
    "false_color_levels": set(),
    "level_ranges_driver": {"root_mod_active"},
}
PAGE_IMPORTS = {**IMPORTS, "false_color": IMPORTS["false_color"] - {"false_color_levels"} | {"false_color_levels_chosen", "video_setting_is",
                                                                                                "video_setting_used"}}  # with --video-menu
# Canon's functions of the unit, in the order of struct false_color_api: levels, colour and "on" of one range
CALLS = (0xE01F4A2B, 0xE01F4B13, 0xE01F4AC3)


def admit(choice: str | None) -> str:
    """The choice of a build; None is off."""
    choice = OFF if choice is None else choice
    if choice not in DISPLAYS:
        raise ValueError(f"unknown {FLAG} {choice!r}; choose one of {', '.join(CHOICES)}")
    return choice


def enabled(choice: str) -> bool:
    return choice != OFF


def defines(choice: str) -> list[str]:
    """For the compiler. Without the option nothing of this is in the image."""
    return [f"-DR5_FALSE_COLOR={DISPLAYS[choice]}"] if enabled(choice) else []


def facts(choice: str) -> dict:
    """What build.json says about the false color."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"false color facts need {FLAG}")
    return {"displays": choice, "painted_by": "the level unit of the display (Canon hardware, the unit of the zebra)",
            "switched_by": "Canon's menu item Zebra", "in_the_recording": False}


def check_object(name: str, undefined: str, disassembly: str, *, page: bool = False) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction.

    page: the image has --video-menu, where the displays and the levels are chosen."""
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {n for n in imports if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    allowed = (PAGE_IMPORTS if page else IMPORTS)[name]
    if imports != allowed:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(imports ^ allowed)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, *,
                  minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("false color symbols missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("false color: Canon heap floor")
    state = symbols["false_color_state"]
    if state % 4 or sizes.get("false_color_state") != STATE_BYTES or not (
            symbols["_bss_start"] <= state <= state + STATE_BYTES <= symbols["_bss_objects_end"]):
        raise ValueError("false_color_state outside owned BSS")
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name != "false_color_state" and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    # The bindings: our own four, the question whether the boot checks passed, and Canon's three functions
    at = symbols["_resident_load_offset"] + symbols["false_color_api"] - start
    *own, active = struct.unpack_from("<5I", data, at)
    calls = struct.unpack_from("<3I", data, at + 20)
    if (any(not f & 1 or not start <= f < end for f in own) or len(set(own)) != len(own) or active != symbols.get("root_mod_active", -1) | 1
            or calls != CALLS):
        raise ValueError("linked false color API table mismatch")
    return {**t, "state_address": state, "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
