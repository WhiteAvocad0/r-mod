# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the key to the colours of --false-color (--false-color-key).

Six small fields at the upper left of the live picture say which colour stands for which exposure. Canon's window system draws them as a dialog
of its own kind: live_dialog.c makes and removes it, live_dialog_items.c writes it, false_color_key.c says what stands in it.

Admits the choice, names the guard pages and checks the linked image: Canon's functions, the place of the state and what the files import.
There is no hook: the worker and one of Canon's timers do all of it.
"""
from __future__ import annotations

import re
import struct

OFF = "off"
FLAG = "--false-color-key"
CHOICES = (OFF, "on")
GUARD_EXTENSION = "false-color-key-guards.json"  # guard pages only
IMPORTS = {  # what each object may take from the rest of the image
    "live_dialog": {"live_table_ready", "live_table_in_use", "live_table_number", "live_table_put", "observer_api"},
    "live_dialog_items": {"live_dialog_api"},
    "live_table": {"live_dialog_api", "live_dialog_model_ok"},
    "false_color_key": {"false_color_api", "false_color_state", "live_dialog_api", "live_dialog_apply", "live_dialog_cancelled",
                        "live_dialog_event", "live_dialog_picture", "live_dialog_step", "live_dialog_write"},
}
C_MODULES = tuple(IMPORTS)
SOURCE_NAMES = ("live_dialog.h", "live_dialog_canon.h", "false_color_key.h", *(f"{name}.c" for name in C_MODULES))
TOOL_NAMES = ("false_color_key.py", GUARD_EXTENSION)

SYMBOLS = ("false_color_key_step", "false_color_key_state", "live_dialog_api", "live_dialog_step", "live_dialog_write",
           "live_table", "live_table_ready")
STATE_BYTES = 1140  # struct false_color_key_state
TABLE_BYTES = 4 * (1 + 621 + 1)  # live_table: a count, Canon's dialogs and the key
OBJECTS = {"false_color_key_state": STATE_BYTES, "live_table": TABLE_BYTES}  # in our own memory
OWN_CALLS = 3  # the first entries of struct live_dialog_api: read, write and log
# Canon's functions behind them, in their order there
CALLS = (0xE07E6D65, 0xE0A0D775, 0xE07C9911, 0xE07CACE1, 0xE07923DD, 0xE07C993D, 0xE07C8329, 0xE07C8BB1)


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
    return ["-DR5_FALSE_COLOR_KEY=1"] if enabled(choice) else []


def facts(choice: str) -> dict:
    """What build.json says about the key."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"facts of the colour key need {FLAG}")
    return {"choice": choice, "drawn_by": "Canon's window system", "shown_with": "the colours of --false-color",
            "in_the_recording": False}


def check_object(name: str, undefined: str, disassembly: str) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction."""
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {n for n in imports if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    if imports != IMPORTS[name]:
        raise ValueError(f"colour key: unexpected imports of {name}: " + ", ".join(sorted(imports ^ IMPORTS[name])))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"colour key: a movt constant in {name}.o")


def _check_objects(symbols: dict, sizes: dict) -> None:
    """Both objects lie whole in our own memory."""
    for name, size in OBJECTS.items():
        at = symbols[name]
        if at % 4 or sizes.get(name) != size or not symbols["_bss_start"] <= at <= at + size <= symbols["_bss_objects_end"]:
            raise ValueError(name + " outside owned BSS")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, *,
                  minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("colour key symbols missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("colour key: Canon heap floor")
    _check_objects(symbols, sizes)
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name not in OBJECTS and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    # The bindings: three functions of our own, then Canon's
    at = symbols["_resident_load_offset"] + symbols["live_dialog_api"] - start
    table = struct.unpack_from(f"<{OWN_CALLS + len(CALLS)}I", data, at)
    if any(not f & 1 or not start <= f < end for f in table[:OWN_CALLS]) or table[OWN_CALLS:] != CALLS:
        raise ValueError("linked live dialog API table mismatch")
    return {**t, "state_address": symbols["false_color_key_state"], "table_address": symbols["live_table"], "remaining_user_bytes": remaining_user_bytes,
            "hardware_verified": False}
