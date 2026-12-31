# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the waveform, RGB parade and vectorscope over the live picture (--scopes).

The waveform unit of the camera does the work: it counts the live picture into a diagram, and a layer of the display shows it.
The files whose names end in _driver work on that hardware: waveform_open_driver.c lets Canon open the unit with the live view,
memory_right_driver.c lets it write into memory, waveform_driver.c runs it, waveform_layer_driver.c shows its diagrams. scopes_plan.c has
the words for them, scopes_lines.c draws the lines and letters by which a diagram is read, scopes_view.c says when it belongs on the
screen, scopes.c says what comes next. An image has all three diagrams; which one is shown is chosen in Canon's menu
(tools/video_menu.py), and Canon's INFO button takes it away and brings it back.

Admits the choice, names the hooks and checks the linked image: the hook, the two patch records, the bindings, the memory lists
and the place of the state.
"""
from __future__ import annotations

import re
import struct

import canon_names
from contracts import thumb_branch
import counted
import quick_row
import single_pass
import video_menu
import video_page

OFF = "off"
FLAG = "--scopes"
CHOICES = (OFF, "on")
DIAGRAMS = ("waveform", "parade", "vectorscope")  # SCOPES_WAVEFORM ... in scopes.h, 1 to 3
HOOK_EXTENSION = "scopes-hooks.json"
DRIVERS = ("memory_right_driver", "waveform_driver", "waveform_layer_driver", "waveform_open_driver")  # what works on the hardware
UNIT_MODULES = (*DRIVERS, "scopes", "scopes_lines", "scopes_plan", "scopes_view")
C_MODULES = (*UNIT_MODULES, *video_menu.C_MODULES)
ASM_MODULES = (("waveform_open_hook.S", "waveform-open-hook.o"), ("memory_right_hook.S", "memory-right-hook.o"), *video_menu.ASM_MODULES)
SOURCE_NAMES = ("scopes.h", "scopes_canon.h", "waveform_driver.h", "this_core.h", "scopes_marks.h", "scopes_marks_canon.h", "scopes_trace.h", *(f"{name}.c" for name in (*UNIT_MODULES, "scopes_look", "scopes_marks", "scopes_trace")),
                "waveform_open_hook.S", "memory_right_hook.S",
                *video_menu.SOURCE_NAMES)
TOOL_NAMES = ("scopes.py", "video_menu.py", HOOK_EXTENSION)

HOOK_ENTRY = "scopes_open_entry"
LISTS = "scopes_lists"
LOAD_ENTRY = "scopes_lists_load_entry"
# Address, length and old bytes of the three windows: Canon's four stores, the address of Canon's memory lists, and the place where Canon loads them
OPENING = (0xE09B6258, 8, "4464c4648465c465")
LISTS_WORD = (0xE08DEE70, 4, "4ce2d4e0")
LISTS_LOAD = (0xE08DED30, 8, "8a460521862059a2")
LISTS_TEXT = LISTS_LOAD[0] + 0x16C  # what the last of these instructions puts into r2
SYMBOLS = (HOOK_ENTRY, LISTS, LOAD_ENTRY, "scopes_list_of_window_2", "scopes_canons_list", "scopes_may_open", "scopes_lists_prepare", "scopes_step", "scopes_view", "scopes_plan_make", "scopes_matrix",
           "scopes_lines_draw",
           "scopes_api", "scopes_state", "scopes_opening", *video_menu.SYMBOLS, *video_menu.ENTRY_SYMBOLS)
STATE_BYTES = 376   # struct scopes_state
PAGE_STATE_BYTES = 428  # with --video-menu
OPENING_BYTES = 28  # struct scopes_opening
LISTS_BYTES = 844
# The hook runs on Canon's display task, whose stack is not ours: with all that it calls it may take so many bytes of it
STACK_MOST = 128
HOOK_STACK = 32  # push.w of eight registers in waveform_open_hook.S
# What each object may take from the rest of the image: no function of a C library, and nothing of Canon's by the back door
IMPORTS = {
    "scopes": {"scopes_api", "scopes_lines_draw", "scopes_opening", "scopes_plan_make", "scopes_signal", "scopes_view", "video_choice", "waveform_last_opening",
               "waveform_layer_hide", "waveform_layer_show", "waveform_leave", "waveform_look", "waveform_ours", "waveform_report", "waveform_set_up",
               "waveform_stop", "waveform_write_next"},
    "scopes_lines": set(),
    "scopes_plan": set(),
    "scopes_view": {"scopes_api", "scopes_state"},
    "memory_right_driver": {"scopes_api", "scopes_chosen"},
    "waveform_driver": {"observer_api", "root_mod_active", "scopes_matrix", "scopes_opening", "scopes_pointer_ok", "scopes_state"},
    "waveform_layer_driver": {"scopes_api", "scopes_state", "waveform_same_picture"},
    "waveform_open_driver": {"scopes_api", "scopes_pointer_ok", "video_choice_state"},
}
PAGE_MODULES = ("scopes_look", "scopes_marks", "scopes_trace")  # only with --video-menu: how the diagram looks is chosen there
PAGE_IMPORTS = {  # what more each object takes then
    "scopes": {"scopes_look", "scopes_look_signal", "scopes_lines_zebra", "scopes_trace_run", "video_setting_is", "video_setting_used", "video_settings_state", "scopes_zebra"},
    "scopes_look": {"video_line_number", "video_setting_used", "video_settings_state"},
    "scopes_marks": {"scopes_api", "scopes_pointer_ok", "scopes_state", "video_settings_state"},
    "scopes_trace": {"scopes_api"},
    "scopes_view": {"video_setting_is"},
}
# Canon's functions in the order of struct scopes_api, behind our eight
CALLS = tuple(canon_names.NAMES[name].number for name in (
    "TASK_TO_CORE", "WAVEFORM_ON_DONE", "WAVEFORM_AREA", "WAVEFORM_LEVELS", "COUNTER_MATRIX", "WAVEFORM_SPOT", "WAVEFORM_LINE", "WAVEFORM_START",
    "WAVEFORM_LAYER_COLOUR", "WAVEFORM_LAYER_OPACITY", "WAVEFORM_LAYER_SHOW", "DISPLAY_LAYER_ON", "DISPLAY_LAYER_OFF"))
PAGE_CALLS = tuple(canon_names.NAMES[name].number for name in ("FINDER_LAYER_ON", "FINDER_LAYER_OFF"))  # and behind them with --video-menu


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
    return ["-DR5_SCOPES=1"] if enabled(choice) else []


def c_modules(page: bool) -> tuple[str, ...]:
    """page: the image has --video-menu, whose files take the place of the two entries."""
    return (*UNIT_MODULES, *((*PAGE_MODULES, *video_page.C_MODULES) if page else video_menu.C_MODULES))


def facts(choice: str, *, page: bool = False) -> dict:
    """What build.json says about the diagrams."""
    choice = admit(choice)
    if not enabled(choice):
        raise ValueError(f"scope facts need {FLAG}")
    return {"choice": choice, "diagrams": list(DIAGRAMS), "display": "rear screen, viewfinder" if page else "rear screen",
            "counted_by": "the waveform unit of the camera (Canon hardware)",
            "chosen_by": "R Mod's pages in Canon's Setup menu (video_menu)" if page else 'the entry "Manual/software URL" of Canon\'s Setup menu, and kept in RMODTOOL.CFG and RMODCOPY.CFG on the SD card',
            "hidden_by": "Canon's INFO button: away on the page without displays", "in_the_recording": False}


def check_hooks(hooks: list[dict], *, selected: bool) -> None:
    """The five windows are in the list exactly when the option is selected, and they are those that the two files know."""
    known = ((*OPENING, HOOK_ENTRY), (*LISTS_WORD, LISTS), (*LISTS_LOAD, LOAD_ENTRY), *video_menu.HOOKS)
    # The window of the menu's texts has another owner without this option: --shutter-count, or the crop
    places, names = {OPENING[0], LISTS_WORD[0], LISTS_LOAD[0], video_menu.HOOKS[1][0]}, {row[3] for row in known}
    found = sorted((int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"]) for h in hooks
                   if h["destination"] in names or int(h["va"], 16) in places)
    if found != (sorted(known) if selected else []):
        raise ValueError(f"scope hook inventory disagrees with {FLAG}")


def check_object(name: str, undefined: str, disassembly: str, *, screenshot: bool = False, page: bool = False, row: bool = False,
                 processor: bool = False, playback: bool = False, markers: bool = False, fast: bool = False) -> None:
    """One object alone: its imports, and no movt, so that each address in it is a loaded word."""
    if page and name in video_page.C_MODULES:
        video_page.check_object(name, undefined, disassembly, screenshot=screenshot, row=row, playback=playback, markers=markers)
        return
    imports = {line.split()[-1] for line in undefined.splitlines() if line.strip()}
    imports = {n for n in imports if not n.startswith("canon_")}  # canon_names.h: the linker puts the numbers in
    more = PAGE_IMPORTS.get(name, set()) if page else set()
    allowed = more | (IMPORTS[name] if name in IMPORTS else set() if name in PAGE_MODULES else video_menu.imports(name, screenshot=screenshot))
    allowed = quick_row.imports(name, allowed) if row else allowed
    allowed = single_pass.imports(name, allowed) if fast else allowed
    allowed = counted.imports(name, allowed) if processor else allowed
    if imports != allowed:
        raise ValueError(f"{name}: unexpected imports: " + ", ".join(sorted(imports ^ allowed)))
    if re.search(r"\bmovt\b", disassembly):
        raise ValueError(f"{name}: a movt constant in {name}.o")


def check_stack(usage: dict[str, str]) -> int:
    """From GCC's .su files, by object: the bytes of stack that the hook takes at the most. An error when that is too much.

    The functions of the question all count together, as if each one called the next, and with them the largest function that they
    call in another object. So the real number is never higher, whatever the compiler puts into one function."""
    frames = {}
    for name, text in usage.items():
        for line in text.splitlines():
            place, size, kind = line.split("\t")
            if kind != "static":
                raise ValueError(f"scopes: the stack of {place.rsplit(':', 1)[-1]} in {name} has no fixed size")
            frames[name, place.rsplit(":", 1)[-1]] = int(size)
    question = [size for (name, _), size in frames.items() if name == "waveform_open_driver"]
    called = [frames[key] for key in (("waveform_driver", "native_read"), ("waveform_driver", "native_core"), ("scopes_view", "scopes_pointer_ok"),
                                      ("root_native", "root_mod_active"))]
    if "single_pass_run" in usage:  # with --scopes-fast-modes
        called += [sum(frames[key] for key in way) for way in single_pass.STACK]
    if ("waveform_open_driver", "scopes_may_open") not in frames:
        raise ValueError("scopes: no stack size of the question")
    total = HOOK_STACK + sum(question) + max(called)
    if total > STACK_MOST:
        raise ValueError(f"scopes: the hook takes {total} bytes of the stack of Canon's display task, more than {STACK_MOST}")
    return total


def hook_code(at: int, question: int) -> bytes:
    """The machine code of waveform_open_hook.S linked at `at`, with its loaded word."""
    code = bytes.fromhex("2de93f50" "2146" "2a46" "eff30084")  # push.w {r0-r5,r12,lr}; mov r1,r4; mov r2,r5; mrs r4,apsr
    code += thumb_branch(at + len(code), question | 1, link=True)
    code += bytes.fromhex("84f30088" "8646" "0098" "049c")  # msr apsr_nzcvq,r4; mov lr,r0; ldr r0,[sp]; ldr r4,[sp,#16]
    code += bytes.fromhex("4464" "c464" "8465" "c0f85ce0")  # three of Canon's stores, and the answer in place of the fourth
    code += bytes.fromhex("bde83f50" "dff80000")[:4]  # pop.w {the same}
    code += bytes.fromhex("dff800f0" if (at + len(code)) % 4 == 0 else "dff804f0")  # ldr.w pc,[pc,#..]
    code += b"" if len(code) % 4 == 0 else bytes(2)
    return code + struct.pack("<I", OPENING[0] + OPENING[1] | 1)


def load_hook_code(at: int, question: int) -> bytes:
    """The machine code of memory_right_hook.S linked at `at`, with its two loaded words."""
    code = bytes.fromhex("08b5" "8a46" "2046" "3146")  # push {r3,lr}; mov r10,r1; mov r0,r4; mov r1,r6
    code += thumb_branch(at + len(code), question | 1, link=True)
    code += bytes.fromhex("0646" "bde80840" "0521" "8620")  # mov r6,r0; pop.w {r3,lr}; movs r1,#5; movs r0,#0x86
    end = len(code) + 8 + 3 & ~3  # the words behind the two loads
    for register, word in ((2, end), (15, end + 4)):
        code += struct.pack("<2H", 0xF8DF, register << 12 | word - (len(code) + 4 & ~3))  # ldr.w
    return code + bytes(end - len(code)) + struct.pack("<2I", LISTS_TEXT, LISTS_LOAD[0] + LISTS_LOAD[1] | 1)


def check_hook_code(data: bytes, symbols: dict) -> None:
    """The two linked hooks with Canon's instructions in them, and the three patch records, byte for byte."""
    entry, load = symbols[HOOK_ENTRY], symbols[LOAD_ENTRY]
    for place, code in ((entry, hook_code(entry, symbols["scopes_may_open"])), (load, load_hook_code(load, symbols["scopes_list_of_window_2"]))):
        at = symbols["_resident_load_offset"] + place - symbols["_resident_start"]
        if place % 4 or data[at:at + len(code)] != code:
            raise ValueError("scopes: the linked hook differs from its source")
    for (va, length, before), destination in ((OPENING, entry | 1), (LISTS_WORD, symbols[LISTS]), (LISTS_LOAD, load | 1)):
        patch = struct.pack("<3I", va, destination, length) + bytes.fromhex(before)
        if data.count(patch) != 1:
            raise ValueError(f"scopes: the patch record of {va:#x} differs")


def _check_places(symbols: dict, sizes: dict, page: bool) -> None:
    """The state lies in the cleared memory of R Mod, all else, the memory lists too, in its initialized part."""
    for name, size in (("scopes_state", PAGE_STATE_BYTES if page else STATE_BYTES), ("scopes_opening", OPENING_BYTES)):
        start = symbols[name]
        if start % 4 or sizes.get(name) != size or not symbols["_bss_start"] <= start <= start + size <= symbols["_bss_objects_end"]:
            raise ValueError(f"{name} outside owned BSS")
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    for name in SYMBOLS:
        if name.startswith("scopes_") and name not in ("scopes_state", "scopes_opening") and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    if symbols[LISTS] % 4 or sizes.get(LISTS) != LISTS_BYTES or symbols[LISTS] + LISTS_BYTES > end:
        raise ValueError("scopes: the memory lists have another place or size")


def verify_linked(data: bytes, symbols: dict, sizes: dict, t: dict, hooks: list[dict], *, page: bool = False, row: bool = False,
                  minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols and not (page and n in video_menu.ENTRY_SYMBOLS)]
    if missing:
        raise ValueError("scope symbols missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("scopes: Canon heap floor")
    check_hooks(hooks, selected=True)
    _check_places(symbols, sizes, page)
    # The bindings: our own seven, the question whether the boot checks passed, and Canon's functions
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    at = symbols["_resident_load_offset"] + symbols["scopes_api"] - start
    *own, active = struct.unpack_from("<8I", data, at)
    known = (*CALLS, *PAGE_CALLS) if page else CALLS
    calls = struct.unpack_from(f"<{len(known)}I", data, at + 32)
    if (any(not f & 1 or not start <= f < end for f in own) or len(set(own)) != len(own)
            or active != symbols.get("root_mod_active", -1) | 1 or calls != known):
        raise ValueError("linked scope API table mismatch")
    check_hook_code(data, symbols)
    video_menu.verify_linked(data, symbols, sizes, page=page)
    return {**t, "hooks": [hex(OPENING[0]), hex(LISTS_WORD[0]), hex(LISTS_LOAD[0]), *(hex(row[0]) for row in video_menu.HOOKS)], "state_address": symbols["scopes_state"],
            "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
