# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the diagrams in 8K MP4 and in 4K at 100 and 120 pictures a second (--scopes-fast-modes).

In these modes Canon's live view never opens the waveform unit. The files single_pass_*.c count one small live picture about twelve times a second instead, in memory
that Canon lends, with units that are free then. single_pass_door_driver.c, single_pass_read_driver.c and single_pass_units_driver.c work on that hardware;
single_pass_diagram.c says when a picture is counted, single_pass_map.c and single_pass_marks.c make the diagram of it, and scopes.c shows it as every other one.

There is no hook: the worker does all of it. waveform_open_driver.c, which answers the hook of --scopes, only asks here whether nothing of a count is open.

Admits the choice, names the guard pages and checks the linked image: the bindings, the place of the state and what the files import.
"""
from __future__ import annotations

import re
import struct

import canon_names
import false_color_key

OFF = "off"
FLAG = "--scopes-fast-modes"
CHOICES = (OFF, "on")
GUARD_EXTENSION = "scopes-fast-modes-guards.json"  # guard pages only
CALCULATION = ("look", "machine", "plan", "map", "marks")  # these take nothing from the rest of the image
C_MODULES = tuple(f"single_pass_{name}" for name in (*CALCULATION, "area", "fetch", "run", "diagram", "door_driver", "read_driver", "units_driver"))
MORE_IMPORTS = {"single_pass_diagram": {"video_line_number", "video_settings_state"}}  # what a file takes that is not of this option
# and what the files of the diagrams take of this option
SCOPE_IMPORTS = {
    "scopes": {"single_pass_diagram_begin", "single_pass_diagram_longest", "single_pass_diagram_state", "single_pass_diagram_step",
               "single_pass_is_known"},
    "waveform_driver": {"single_pass_diagram_state"},
    "waveform_open_driver": {"single_pass_diagram_stop", "single_pass_receiver_look"},
}
# What the hook of --scopes calls here, on the stack of Canon's display task (scopes.py): one line for each way, with all that is called on it
STACK = ((("single_pass_run", "single_pass_receiver_look"), ("single_pass_door_driver", "single_pass_door_is_own_receiver"),
          ("single_pass_door_driver", "single_pass_door_register_read")),
         (("single_pass_diagram", "single_pass_diagram_stop"),))
SOURCE_NAMES = ("single_pass.h", "single_pass_canon.h", "single_pass_words.h", "single_pass_area.h", "single_pass_diagram.h", "single_pass_door.h", "single_pass_fetch.h",
                "single_pass_look.h", "single_pass_machine.h", "single_pass_map.h", "single_pass_plan.h", "single_pass_read.h", "single_pass_units.h",
                *(f"{name}.c" for name in C_MODULES))
TOOL_NAMES = ("single_pass.py", GUARD_EXTENSION)

SYMBOLS = ("single_pass_api", "single_pass_check", "single_pass_is_known", "single_pass_once", "single_pass_all_is_closed", "single_pass_receiver_look", "single_pass_diagram_step",
           "single_pass_diagram_stop", "single_pass_diagram_state")
OBJECTS = {"single_pass_diagram_state": 68}  # bytes in our own memory
# struct single_pass_api: where our own functions stand in it, and Canon's by name
OWN_CALLS = (0, 1, 2, 4, 5, 34)
CALLS = {3: "TASK_TO_CORE", **{6 + n: name for n, name in enumerate((
    "SLEEP_MS", "SEMAPHORE_CREATE", "SEMAPHORE_TAKE", "SEMAPHORE_GIVE", "AREA_ASK", "AREA_RETURN", "AREA_ADDRESS", "AREA_SIZE", "MEMORY_COPY",
    "MAP_CPU_BUFFER", "UNMAP_CPU_BUFFER", "UNIT_USERS_ADD", "UNIT_USERS_REMOVE", "READER_PREPARE", "READER_ADDRESS", "READER_SIZES", "READER_MODE",
    "READER_FORMAT", "READER_RESET", "READER_START", "READER_AFTER_END", "READER_STOP", "READER_CONTROL_OFF", "READER_END_RECEIVER_SET",
    "READER_RECEIVERS_REMOVE", "WRITER_RECEIVER_SET", "WRITER_RECEIVER_REMOVE", "COUNTER_RECEIVER_SET"))}}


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
    return ["-DR5_SINGLE_PASS=1"] if enabled(choice) else []


def imports(name: str, usual: set) -> set:
    """What an object of the diagrams may take in an image with this option."""
    return usual | SCOPE_IMPORTS.get(name, set())


def facts(choice: str) -> dict:
    """What build.json says about it."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"facts of the fast modes need {FLAG}")
    return {"choice": choice, "movie_modes": ["8K MP4", "4K 100p", "4K 120p"], "counted_by": "single small live pictures, counted beside the live view (Canon hardware)",
            "in_the_recording": False}


def check_object(name: str, undefined: str, disassembly: str) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction."""
    found = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    found = {n for n in found if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    ours = set() if name in {f"single_pass_{n}" for n in CALCULATION} else {n for n in found if n.startswith("single_pass_")}
    allowed = ours | MORE_IMPORTS.get(name, set())
    if found != allowed:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(found ^ allowed)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, *, minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("symbols of the fast modes missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("fast modes: Canon heap floor")
    false_color_key.check_objects(symbols, sizes, OBJECTS)
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name not in OBJECTS and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    table = struct.unpack_from(f"<{len(OWN_CALLS) + len(CALLS)}I", data, symbols["_resident_load_offset"] + symbols["single_pass_api"] - start)
    if (any(not table[n] & 1 or not start <= table[n] < end for n in OWN_CALLS) or len({table[n] for n in OWN_CALLS}) != len(OWN_CALLS)
            or any(table[n] != canon_names.NAMES[name].number for n, name in CALLS.items())):
        raise ValueError("linked single pass API table mismatch")
    return {**t, "state_address": symbols["single_pass_diagram_state"], "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
