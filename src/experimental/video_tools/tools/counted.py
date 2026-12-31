# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the diagrams that the processor makes: the histogram (--histogram), the CIE diagram (--cie-diagram), and each diagram over an image
in playback (--playback-scopes).

Canon's waveform unit does not know the first two, and in playback Canon has it closed. counted.c decides when one of them has the maps and the layer of
the unit, and does a part of the work in each tick of the worker. counted_histogram.c reads the numbers that Canon counts for its own histogram. The CIE diagram and all in playback look at the picture
itself: Canon's copy unit brings it line by line (picture_lines_driver.c). They are chosen on R Mod's page in Canon's menu, so each option needs --video-menu.

No hook and no guard page: they read words in Canon's memory and write into the maps of --scopes. This file admits the choices and checks the linked
image: the bindings, the places of the states, what each file imports.
"""
from __future__ import annotations

import re
import struct

import canon_names
import false_color_key

OFF = "off"
CHOICES = (OFF, "on")
FLAGS = {"histogram": "--histogram", "cie_diagram": "--cie-diagram", "playback_scopes": "--playback-scopes"}  # option id: flag
NEEDS = "--video-menu"
DEFINES = {"histogram": "-DR5_HISTOGRAM=1", "cie_diagram": "-DR5_CIE=1", "playback_scopes": "-DR5_PLAYBACK=1"}
DIAGRAMS = {"histogram": "Histogram", "cie_diagram": "CIE Diagram",  # as the row WFM Function names them
            "playback_scopes": "the chosen one, over a photo or a clip that stands"}
COUNTED_BY = {"histogram": "the processor, from the numbers of Canon's own histogram",
              "cie_diagram": "the processor, from the points of the live picture, one measurement at a time",
              "playback_scopes": "the processor, from the points of the image, once for each image"}
BUTTONS = ("histogram", "cie_diagram")  # those that have a button in the quick row (tools/quick_row.py ROW_BYTES)
POINTS = ("counted_measure", "picture_lines_driver")  # what looks at the points of a picture
COPY_UNIT = ("cie_diagram", "playback_scopes")  # those need Canon's copy unit, whose code the build compares
MODULES = {"histogram": ("counted_histogram",), "cie_diagram": ("counted_cie", *POINTS, "live_picture"),
           "playback_scopes": ("counted_unit", *POINTS, "playback_picture")}
IMPORTS = {  # what each object may take from the rest of the image
    "counted": {"observer_api", "scopes_api", "scopes_state", "scopes_view", "video_settings_state", "waveform_layer_hide",
                "waveform_layer_show"},
    "counted_histogram": {"scopes_api", "scopes_look", "scopes_plan_make", "scopes_pointer_ok", "scopes_state"},
    "counted_cie": {"scopes_look", "scopes_look_place", "scopes_plan_make", "scopes_state", "video_setting_used"},
    "counted_measure": {"picture_lines_copy", "picture_lines_ready", "scopes_api"},
    "counted_unit": {"scopes_lines_draw", "scopes_lines_zebra", "scopes_look", "scopes_look_signal", "scopes_plan_make", "scopes_state", "scopes_trace_run",
                     "scopes_zebra", "video_choice", "video_setting_is", "video_setting_used"},
    "live_picture": {"scopes_api", "scopes_pointer_ok"},
    "playback_picture": {"scopes_api", "scopes_pointer_ok", "video_setting_is"},
    "picture_lines_driver": {"scopes_api"},
}
MORE_WITH = {  # and with each option, or with two of them together
    ("histogram",): {"counted": {"counted_histogram_line", "counted_histogram_plan", "counted_histogram_rgb", "counted_histogram_take", "video_setting_is"}},
    ("cie_diagram",): {"counted": {"counted_cie_plan", "counted_measure_reset", "counted_measure_state", "counted_measure_step", "video_setting_is"},
                       "counted_measure": {"counted_cie_begin", "counted_cie_lines", "counted_cie_points", "counted_cie_row", "live_picture"}},
    ("playback_scopes",): {"counted": {"counted_measure_reset", "counted_measure_state", "counted_measure_step", "counted_unit_plan", "playback_view",
                                       "video_choice"},
                           "counted_measure": {"counted_unit_begin", "counted_unit_finish", "counted_unit_points",
                                               "counted_unit_row", "playback_picture"}},
    ("histogram", "playback_scopes"): {"counted_histogram": {"counted_unit_rgb"},
                                       "counted_measure": {"counted_histogram_bars", "counted_histogram_line", "counted_histogram_points",
                                                           "video_setting_is"}},
}
MORE_IMPORTS = {name: {"counted_state"} for name in ("scopes", "waveform_layer_driver")}  # what files of the other diagrams take more
BINDINGS = {  # Canon's functions, by their names in config/canon_names.tsv
    "picture_lines_api": ("MEMORY_COPY", "MEMORY_COPY_CHANNEL", "MAP_CPU_BUFFER", "UNMAP_CPU_BUFFER"),
}
SOURCE_NAMES = ("counted.h", "counted_canon.h", "counted_picture.h", "picture_lines_canon.h", *(f"{name}.c" for name in IMPORTS))
TOOL_NAMES = ("counted.py",)

OBJECTS = {"counted_state": 48}  # bytes in our own memory
OBJECTS_OF_POINTS = {"counted_measure_state": 136, "picture_lines_state": 4064}
OBJECTS_OF = {"histogram": {"counted_histogram_state": 524}, "cie_diagram": {"counted_cie_state": 28, **OBJECTS_OF_POINTS},
              "playback_scopes": {"counted_unit_state": 36, **OBJECTS_OF_POINTS}}
CODE_OF_POINTS = ("counted_measure_step", "picture_lines_copy", "picture_lines_api")
CODE_OF = {"histogram": ("counted_histogram_take",), "cie_diagram": (*CODE_OF_POINTS, "live_picture"),
           "playback_scopes": (*CODE_OF_POINTS, "counted_unit_points", "playback_picture")}
SYMBOLS = tuple(dict.fromkeys(("counted_step", "counted_api", *OBJECTS, *(n for part in (CODE_OF, OBJECTS_OF) for names in part.values() for n in names))))


def admit(option: str, choice: str | None) -> str:
    """The choice of a build for one of the options; None is off."""
    choice = OFF if choice is None else choice
    if choice not in CHOICES:
        raise ValueError(f"unknown {FLAGS[option]} {choice!r}; choose one of {', '.join(CHOICES)}")
    return choice


def selected(**choices: str | None) -> tuple[str, ...]:
    """The options that are on, in a fixed order."""
    return tuple(option for option in FLAGS if admit(option, choices.get(option)) != OFF)


def defines(options: tuple[str, ...]) -> list[str]:
    """For the compiler. Without the options nothing of this is in the image."""
    return ["-DR5_COUNTED=1", *(DEFINES[option] for option in options)] if options else []


def c_modules(options: tuple[str, ...]) -> tuple[str, ...]:
    return tuple(dict.fromkeys(("counted", *(name for option in options for name in MODULES[option])))) if options else ()


def uses_copy_unit(options: tuple[str, ...]) -> bool:
    return any(option in COPY_UNIT for option in options)


def buttons(options: tuple[str, ...]) -> int:
    """How many buttons the quick row has more."""
    return sum(option in BUTTONS for option in options)


def imports(name: str, usual: set) -> set:
    """What an object of the other diagrams may take in an image with one of these."""
    return usual | MORE_IMPORTS.get(name, set())


def quick_row_imports(name: str, options: tuple[str, ...]) -> frozenset:
    """What an object of the quick row takes more: its button CIE measures again, and says whether a measurement is at work."""
    return frozenset({"counted_measure_again", "counted_measure_says", "counted_state"} if name == "quick_row" and "cie_diagram" in options else ())


def facts(option: str) -> dict:
    """What build.json says about one of them."""
    return {"choice": "on", "diagram": DIAGRAMS[option], "counted_by": COUNTED_BY[option],
            "chosen_by": "R Mod's page in Canon's Setup menu (video_menu)", "in_the_recording": False}


def objects(options: tuple[str, ...]) -> dict[str, int]:
    """The states that these options need, with their sizes."""
    return {**OBJECTS, **{name: size for option in options for name, size in OBJECTS_OF[option].items()}}


def check_object(name: str, undefined: str, disassembly: str, options: tuple[str, ...]) -> None:
    """One object alone: its imports (no function of a C library), and no address of Canon's inside an instruction."""
    found = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    found = {n for n in found if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    expected = IMPORTS[name].union(*(more.get(name, set()) for needed, more in MORE_WITH.items() if set(needed) <= set(options)))
    if name == "counted" and "scopes_look_place" in found:  # with the quick row a finger moves the diagram
        expected = expected | {"scopes_look_place"} | ({"video_place"} if uses_copy_unit(options) else set())
    if found != expected:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(found ^ expected)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def verify_linked(data: bytes, symbols: dict, sizes: dict, options: tuple[str, ...], *, minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked records, one for each option."""
    states, code = objects(options), ("counted_step", "counted_api", *(n for option in options for n in CODE_OF[option]))
    missing = [n for n in (*states, *code) if n not in symbols]
    if missing:
        raise ValueError("symbols of the counted diagrams missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("counted diagrams: Canon heap floor")
    false_color_key.check_objects(symbols, sizes, states)
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in code:
        if not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    log, = struct.unpack_from("<I", data, symbols["_resident_load_offset"] + symbols["counted_api"] - start)
    if not log & 1 or not start <= log < end:
        raise ValueError("linked API table of the counted diagrams mismatch")
    for table, names in BINDINGS.items():
        expected = [canon_names.NAMES[name].number for name in names]
        if table in code and list(struct.unpack_from(f"<{len(names)}I", data, symbols["_resident_load_offset"] + symbols[table] - start)) != expected:
            raise ValueError(table + ": linked functions of Canon's differ from config/canon_names.tsv")
    return {option: {**facts(option), "state_address": symbols["counted_state"], "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
            for option in options}
