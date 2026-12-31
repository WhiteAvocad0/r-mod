"""Build-side owner of the opt-in calmer edges in movies (--calm-edges).

A fourth choice of Canon's [Digital IS] beside Off, On and Enhanced. While it is chosen, R Mod works out by itself how far each
movie picture is bent, so that its edges wobble less when the camera turns with a wide lens. Canon's Enhanced stays Canon's. Two
hooks on Canon's task EIS, twelve in its menu, Quick Control, overview page and dial functions, and a step of the resident worker (../src/calm_edges_camera.h).
"log" also writes a text file of each clip, and the clips made with Calm Edges take turns with Canon's own picture.

Admits the choice, names the hook extension and checks the linked image: the hooks, what the sources call, and that the
part on Canon's task keeps within the stack that is free there.
"""
from __future__ import annotations

from pathlib import Path
import re
import struct
from typing import Callable

OFF = "off"
ON = "on"
LOG = "log"
CHOICES = (OFF, ON, LOG)
FLAG = "--calm-edges"
VALUES = {ON: 1, LOG: 2}  # R5_CALM_EDGES
MODULE = Path(__file__).resolve().parents[1]
HOOK_EXTENSION = "../../is_calm_edges/tools/calm-edges-hooks.json"  # seen from the folder of feature_contract.py, which reads it
C_MODULES = ("calm_edges", "calm_edges_angle", "calm_edges_limit", "calm_edges_hook", "calm_edges_worker", "calm_edges_screen",
             "calm_edges_choice", "calm_edges_list", "calm_edges_quick", "calm_edges_overview", "calm_edges_dials", "calm_edges_symbol",
             "calm_edges_keep")
LOG_C_MODULES = ("calm_edges_log",)
ASM_MODULES = ((MODULE / "src" / "calm_edges_hooks.S", "calm-edges-hooks.o"),)
INPUTS = tuple(MODULE / name for name in (  # every file from which an image is made
    *(f"inc/calm_edges_{name}.h" for name in ("entry", "canon", "screen_canon", "log_canon", "choice_canon")),
    "src/calm_edges.h", "src/calm_edges_part.h", "src/calm_edges_camera.h", "src/calm_edges_choice.h",
    *(f"src/{name}.c" for name in (*C_MODULES, *LOG_C_MODULES)), "src/calm_edges_hooks.S",
    "tools/calm_edges.py", "tools/calm-edges-hooks.json",
))

# window, bytes, Canon's instructions, entry
HOOKS = (
    (0xE0483130, 8, "f8b51d46264cb14e", "calm_edges_angle_entry"),
    (0xE04809AE, 10, "f8b50646ad480c46a04d", "calm_edges_words_entry"),
)
# The same in Canon's menu, Quick Control and overview page. Canon jumps into a C function there, but for the two in GOES_ON
CHOICE_HOOKS = (
    (0xE0C67B48, 8, "70b50d46fb490446", "ce_list_lines_entry"),
    (0xE0BD010C, 8, "70b50024c64d6968", "ce_list_row_entry"),
    (0xE061AEF0, 8, "2de9f14f182088b0", "ce_quick_buttons_entry"),
    (0xE061A89E, 10, "f0b50d4604461c2195b0", "ce_quick_symbol_entry"),
    (0xE061622C, 8, "70b50c4609b20025", "ce_quick_pick_entry"),
    (0xE0B0F7A0, 8, "10b50446c8f485fe", "ce_choices_entry"),
    (0xE07A3514, 8, "684633f0cffe90e7", "ce_value_entry"),
    (0xE07A3A9A, 10, "684633f00cfc68460094", "ce_value_set_entry"),
    (0xE0B9B13A, 10, "28b1012805d0022805d0", "ce_name_entry"),
    (0xE0B77FB0, 8, "2de9f0410446f94d", "ce_submenu_mark_entry"),
    (0xE0B7827A, 10, "2de9f8438146464c8846", "ce_submenu_tap_entry"),
    (0xE0C531BE, 10, "002220b1012805d00228", "ce_dials_picture_entry"),
)
# In the middle of a function of Canon: our part goes on there by itself
GOES_ON = {"ce_value_entry": 0xE07A343F, "ce_value_set_entry": 0xE07A3AA5}
WHOLE = ("ce_name_entry", "ce_dials_picture_entry")  # the whole of a small function of Canon: there is no way back
SYMBOLS = ("calm_edges_step", "calm_edges_angle_receive", "calm_edges_words_receive", "ce_screen_step", "ce_screen_api", "ce_shared",
           "ce_choice_read", "ce_choice_api", "ce_symbol_step", "ce_keep_step", "ce_keep_api", "ce_own", "ce_overview_api")
HOOK_SYMBOLS = ("calm_edges_angle_entry", "calm_edges_angle_original", "calm_edges_words_entry", "calm_edges_words_original",
                *(entry for *_, entry in CHOICE_HOOKS),
                *(entry.replace("_entry", "_original") for *_, entry in CHOICE_HOOKS if entry not in (*GOES_ON, *WHOLE)))
LOG_SYMBOLS = ("ce_log_step", "ce_log_api", "ce_clip")
# Canon's task EIS has 1 KB of stack, and at the deeper hook 752 bytes of it were still free in a movie.
ENTRY_PUSHES = 32  # calm_edges_hooks.S
STACK_MOST = {"calm_edges_angle_receive": 160, "calm_edges_words_receive": 280}
# Canon's task CtrlSrv has more. The code asks for 0x800 free bytes before it does anything there (CE_CTRL_STACK).
CHOICE_ENTRIES = (*(entry for *_, entry in CHOICE_HOOKS if entry not in GOES_ON), "ce_value_show", "ce_value_take", "ce_list_get_entry", "ce_list_set_entry", "ce_list_help_entry", "ce_images_entry")
CHOICE_STACK_MOST = 300
# What no part of this option may ever call: Canon's functions that write to the controller of the motion sensors.
FORBIDDEN = {0xE04881F4: "SetGyroHPFINOffsetYaw", 0xE04DD9F6: "write of a gyro offset", 0xE04DDA0E: "write of a gyro offset"}


def admit_choice(choice: str | None, *, crop: bool = False) -> str:
    """The choice of a build; None is off. crop: a build with the XPan crop."""
    choice = OFF if choice is None else choice
    if choice not in CHOICES:
        raise ValueError(f"unknown {FLAG} {choice!r}; choose one of {', '.join(CHOICES)}")
    if crop and enabled(choice):
        raise ValueError(f"{FLAG} needs a build without the XPan crop (--profile extras)")
    return choice


def enabled(choice: str) -> bool:
    return choice != OFF


def define(choice: str) -> str:
    return f"-DR5_CALM_EDGES={VALUES[choice]}"


def c_modules(choice: str) -> tuple[str, ...]:
    return (*C_MODULES, *(LOG_C_MODULES if choice == LOG else ())) if enabled(choice) else ()


def c_sources(choice: str) -> list[tuple[Path, str]]:
    """Each C file of this choice, and the name of its object."""
    return [(MODULE / "src" / f"{name}.c", f"{name}.o") for name in c_modules(choice)]


def facts(choice: str) -> dict:
    choice = admit_choice(choice)
    if not enabled(choice):
        raise ValueError(f"calm edges facts need {FLAG} on or log")
    return {
        "choice": choice, "works_with": "a choice of its own, Calm Edges, beside Canon's Off, On and Enhanced of Digital IS",
        "changes_canon_settings": False, "keeps_the_choice": "CALMEDGE.CFG on the SD card", "orders_to_lens_or_sensor": False,
        "writes_files": "CEDGE001.CSV to CEDGE999.CSV, one for each clip" if choice == LOG else None,
        "clips_take_turns": choice == LOG,
    }


def check_hooks(hooks: list[dict], *, selected: bool) -> None:
    entries = {entry for *_, entry in (*HOOKS, *CHOICE_HOOKS)}
    found = sorted((int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"]) for h in hooks if h["destination"] in entries)
    if found != (sorted((*HOOKS, *CHOICE_HOOKS)) if selected else []):
        raise ValueError(f"calm edges hook inventory disagrees with {FLAG}")


def frames(usage: str) -> dict[str, int]:
    """Function -> bytes of its stack frame, from the .su files of the compiler."""
    found = {}
    for line in usage.splitlines():
        place, size, kind = line.split("\t")
        if kind != "static":
            raise ValueError(f"calm edges: {place} has no fixed size on the stack")
        name = place.rsplit(":", 1)[1].split(".")[0]  # calls() too
        found[name] = max(found.get(name, 0), int(size))  # two files can have a static function of the same name
    return found


def calls(disassembly: str) -> dict[str, set[str]]:
    """Function -> functions that it calls or jumps to, from objdump -dr of the objects."""
    found: dict[str, set[str]] = {}
    inside = ""
    for line in disassembly.splitlines():
        if start := re.match(r"[0-9a-f]+ <(\w+)[\w.]*>:", line):  # the compiler's own copy of a function has something behind a point
            inside = start[1]
            found.setdefault(inside, set())
        elif target := re.search(r"R_ARM_THM_(?:CALL|JUMP\d+)\s+(\w+)", line) or re.search(
                r"\tb(?:lx?|[a-z]{2})?(?:\.[nw])?\s+[0-9a-f]+ <(\w+)[\w.]*>", line):  # also a short or a conditional jump into another function
            if target[1] != inside:
                found[inside].add(target[1])
        elif re.search(r"\tblx\s+r", line):
            found[inside].add("?")
    return found


def stack_of(function: str, frame: dict[str, int], call: dict[str, set[str]], above: tuple[str, ...] = ()) -> int:
    if function in above or function not in frame:
        raise ValueError(f"calm edges: the stack of {function} is not known")
    return frame[function] + max((stack_of(f, frame, call, (*above, function)) for f in call.get(function, ())), default=0)


def check_stack(usage: str, disassembly: str) -> dict[str, int]:
    """The most that each hook takes from the stack of Canon's task, over all calls below it."""
    frame, call = frames(usage), calls(disassembly)
    found = {name: ENTRY_PUSHES + stack_of(name, frame, call) for name in STACK_MOST}
    for name, most in STACK_MOST.items():
        if found[name] > most:
            raise ValueError(f"calm edges: {name} takes {found[name]} bytes of Canon's stack, at most {most} are allowed")
    return found


def check_choice_stack(usage: str, disassembly: str) -> int:
    """The most that a function of ours takes from the stack of Canon's task CtrlSrv. What Canon's own functions take, it always took."""
    frame, call = frames(usage), calls(disassembly)
    canons = {"?", *(entry.replace("_entry", "_original") for *_, entry in CHOICE_HOOKS)}
    found = max(stack_of(name, frame | dict.fromkeys(canons, 0), call) for name in CHOICE_ENTRIES)
    if found > CHOICE_STACK_MOST:
        raise ValueError(f"calm edges: {found} bytes of the stack of Canon's menu, at most {CHOICE_STACK_MOST} are allowed")
    return found


def verify_linked(data: bytes, symbols: dict, t: dict, hooks: list[dict], *, minimum_user_left: int, remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    expected = (*SYMBOLS, *HOOK_SYMBOLS, *(LOG_SYMBOLS if t["choice"] == LOG else ()))
    missing = [n for n in expected if n not in symbols]
    if missing:
        raise ValueError("calm edges symbols missing from opt-in build: " + ", ".join(missing))
    if t["choice"] != LOG and any(n in symbols for n in LOG_SYMBOLS):
        raise ValueError(f"calm edges: the log is in an image of {FLAG} {t['choice']}")
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("calm edges Canon heap floor")
    check_hooks(hooks, selected=True)
    load = symbols["_resident_load_offset"] - symbols["_resident_start"]
    for va, length, original, entry in (*HOOKS, *CHOICE_HOOKS):
        if data.count(struct.pack("<3I", va, symbols[entry] | 1, length) + bytes.fromhex(original)) != 1:
            raise ValueError(f"calm edges: the patch record of {entry} differs")
        if entry in WHOLE:
            continue
        at = load + symbols[entry if entry in GOES_ON else entry.replace("_entry", "_original")]
        if struct.pack("<I", GOES_ON.get(entry, va + length | 1)) not in data[at:at + 48]:
            raise ValueError(f"calm edges: {entry} does not go back to Canon's function")
    for _va, _length, _original, entry in HOOKS:
        at = load + symbols[entry]
        # push.w {r0-r5,ip,lr}; bl; pop.w {r0-r5,ip,lr}, and right behind it Canon's own first instructions
        if data[at:at + 4] != bytes.fromhex("2de93f50") or data[at + 8:at + 12] != bytes.fromhex("bde83f50") or (
                symbols[entry.replace("_entry", "_original")] != symbols[entry] + 12):
            raise ValueError(f"calm edges: {entry} differs from its source")
    hits = [name for va, name in FORBIDDEN.items() if struct.pack("<I", va | 1) in data]
    if hits:
        raise ValueError("calm edges: a function that writes to the motion sensors is in the image: " + ", ".join(hits))
    return {**t, "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}


def check_build(choice: str, out: Path, run: Callable[..., str], data: bytes, symbols: dict, hooks: list[dict], *,
                minimum_user_left: int, remaining_user_bytes: int) -> dict | None:
    """Everything about a build that is ready, for its record. Without the option nothing of it may be in the image."""
    if not enabled(choice):
        retained = [n for n in (*SYMBOLS, *HOOK_SYMBOLS, *LOG_SYMBOLS) if n in symbols]
        if retained:
            raise ValueError("calm edges retained without opt-in: " + ", ".join(retained))
        return None
    on_canon_task = [out / f"{name}.o" for name in C_MODULES[:5]]  # the worker's for ce_lens_state
    usage = "\n".join(o.with_suffix(".su").read_text().strip() for o in on_canon_task)
    stack = check_stack(usage, run("objdump", "-dr", *on_canon_task))
    linked = verify_linked(data, symbols, facts(choice), hooks, minimum_user_left=minimum_user_left, remaining_user_bytes=remaining_user_bytes)
    in_menu = [out / f"{name}.o" for name in C_MODULES if name.rsplit("_", 1)[1] in ("choice", "list", "quick", "overview", "dials", "symbol")]
    usage = "\n".join([*(o.with_suffix(".su").read_text().strip() for o in in_menu), "root_native.c:1:1:root_mod_active\t0\tstatic"])
    return linked | {"stack_of_canon_task": stack, "stack_of_canon_menu": check_choice_stack(usage, run("objdump", "-dr", *in_menu))}
