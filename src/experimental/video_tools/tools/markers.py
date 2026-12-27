# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the framing lines over the live picture (--marker-lines, --marker-frame).

Yellow lines help with framing: a cross on the middle, the thirds, and the edges of another aspect ratio. Which ones an
image has is fixed when it is built. markers.c finds the live picture on the display, markers_plan.c says where the lines
go, and markers_hook.S hands them to the task that draws Canon's AF frames.

Admits the two choices, names the hook extension and checks the linked image: the hook, its patch record, the bindings and
the place of the state.
"""
from __future__ import annotations

import re
import struct

from contracts import thumb_branch

OFF = "off"
FLAGS = {"lines": "--marker-lines", "frame": "--marker-frame"}
LINES = {OFF: 0, "center": 1, "grid": 2, "both": 3}  # R5_MARKER_LINES: MARKERS_CENTER, MARKERS_GRID in markers.h
# R5_MARKER_FRAME: width : height in thousandths
RATIOS = {OFF: 0, "2.39": 2390, "1.85": 1850, "1:1": 1000, "4:5": 800, "9:16": 562}
CHOICES = tuple(LINES)
FRAME_CHOICES = tuple(RATIOS)
HOOK_EXTENSION = "markers-hooks.json"
C_MODULES = ("markers", "markers_plan")
ASM_MODULES = (("markers_hook.S", "markers-hook.o"),)
SOURCE_NAMES = ("markers.h", "markers_canon.h", "markers.c", "markers_plan.c", "markers_hook.S")
TOOL_NAMES = ("markers.py", HOOK_EXTENSION)

HOOK = (0xE0493116, 10, "002211460ef03bfc0024")
HOOK_ENTRY = "markers_draw_entry"
CLEAR = 0xE04A1995  # Canon's function that the replaced bytes call
SYMBOLS = (HOOK_ENTRY, "markers_draw", "markers_step", "markers_plan", "markers_api", "markers_state")
STATE_BYTES = 632  # struct markers_state
IMPORTS = {"root_mod_active", "markers_plan"}  # what markers.o may take from the rest of the image


def _admit(choice: str | None, choices: dict[str, int], flag: str) -> str:
    choice = OFF if choice is None else choice
    if choice not in choices:
        raise ValueError(f"unknown {flag} {choice!r}; choose one of {', '.join(choices)}")
    return choice


def admit(lines: str | None, frame: str | None) -> tuple[str, str]:
    """Both choices of a build; None is off."""
    return _admit(lines, LINES, FLAGS["lines"]), _admit(frame, RATIOS, FLAGS["frame"])


def enabled(lines: str, frame: str) -> bool:
    """Whether the hook and the code are linked (either choice selected)."""
    return lines != OFF or frame != OFF


def defines(lines: str, frame: str) -> list[str]:
    """For the compiler. Without a choice none of them is set, and nothing of this is in the image."""
    if not enabled(lines, frame):
        return []
    return ["-DR5_MARKERS=1", f"-DR5_MARKER_LINES={LINES[lines]}", f"-DR5_MARKER_FRAME={RATIOS[frame]}"]


def facts(lines: str, frame: str) -> dict:
    """What build.json says about the lines."""
    lines, frame = admit(lines, frame)
    if not enabled(lines, frame):
        raise ValueError("marker facts need --marker-lines or --marker-frame")
    return {"lines": lines, "frame": frame, "colour": "yellow", "drawn_by": "Canon's AF frame layer, from a list made by R Mod",
            "in_the_recording": False}


def check_hooks(hooks: list[dict], *, selected: bool) -> None:
    """The hook is in the list exactly when one of the options is selected, and it is the one that this file knows."""
    found = [(int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"]) for h in hooks
             if h["destination"] == HOOK_ENTRY or int(h["va"], 16) == HOOK[0]]
    if found != ([(*HOOK, HOOK_ENTRY)] if selected else []):
        raise ValueError(f"marker hook inventory disagrees with {' and '.join(FLAGS.values())}")


def check_object(undefined: str, disassembly: str, *, menu: bool = False) -> None:
    """markers.o alone: its imports (no function of a C library), and no movt, so that each address in it is a loaded word.

    menu: the image has the switch in Canon's menu (tools/video_menu.py), which the lines ask."""
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {name for name in imports if not name.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    if imports != IMPORTS | ({"video_choice"} if menu else set()):
        raise ValueError("markers: unexpected imports: " + ", ".join(sorted(imports)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError("markers: a movt constant in markers.o")


def hook_code(at: int, draw: int) -> bytes:
    """The machine code of markers_hook.S linked at `at`, with its two loaded words."""
    code = bytes.fromhex("2de96f50" "04a8")  # push.w {r0-r3,r5,r6,r12,lr}; add r0,sp,#16
    code += thumb_branch(at + len(code), draw | 1, link=True)
    code += bytes.fromhex("bde86f50" "0022" "1146")  # pop.w {the same}; movs r2,#0; mov r1,r2
    code += bytes.fromhex("dff80cc0" "e047" "0024")  # ldr.w r12,[pc,#12]; blx r12; movs r4,#0
    code += bytes.fromhex("dff808f0" "0000")  # ldr.w pc,[pc,#8]; two bytes to the next whole word
    return code + struct.pack("<2I", CLEAR, HOOK[0] + HOOK[1] | 1)


def check_hook_code(data: bytes, symbols: dict) -> None:
    """The linked hook with Canon's instructions in it, and its patch record, byte for byte."""
    entry = symbols[HOOK_ENTRY]
    at = symbols["_resident_load_offset"] + entry - symbols["_resident_start"]
    code = hook_code(entry, symbols["markers_draw"])
    if entry % 4 or data[at:at + len(code)] != code:
        raise ValueError("markers: the linked hook differs from its source")
    patch = struct.pack("<3I", HOOK[0], entry | 1, HOOK[1]) + bytes.fromhex(HOOK[2])
    if data.count(patch) != 1 or data.count(struct.pack("<I", HOOK[0])) != 1:
        raise ValueError("markers: the patch record differs")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, hooks: list[dict], *,
                  minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("marker symbols missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("markers: Canon heap floor")
    check_hooks(hooks, selected=True)
    state = symbols["markers_state"]
    if state % 4 or sizes.get("markers_state") != STATE_BYTES or not (
            symbols["_bss_start"] <= state <= state + STATE_BYTES <= symbols["_bss_objects_end"]):
        raise ValueError("markers_state outside owned BSS")
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name != "markers_state" and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    # The three bindings: our read and write of one word, and the question whether the boot checks passed
    at = symbols["_resident_load_offset"] + symbols["markers_api"] - start
    read, write, active = struct.unpack_from("<3I", data, at)
    if active != symbols.get("root_mod_active", -1) | 1 or any(not f & 1 or not start <= f < end for f in (read, write)):
        raise ValueError("linked marker API table mismatch")
    check_hook_code(data, symbols)
    return {**t, "hook": hex(HOOK[0]), "state_address": state, "remaining_user_bytes": remaining_user_bytes,
            "hardware_verified": False}
