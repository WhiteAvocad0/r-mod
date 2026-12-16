"""Build-side owner of the opt-in crop ratio set in the camera (--crop-ratio, with the XPan crop only).

crop_ratio.c holds every number the crop's hooks need for one height and switches all of them
at once, only while Canon has no photo in work. This module admits the choice, names the hook
extension and checks the linked image.
"""
from __future__ import annotations

import struct

OFF = "off"
CAMERA = "camera"
CHOICES = (OFF, CAMERA)
FLAG = "--crop-ratio"
DEFINE = "-DR5_CROP_RATIO=1"
HOOK_EXTENSION = "crop-ratio-hooks.json"
C_MODULES = ("crop_ratio",)
ASM_MODULES = (("crop_ratio_hook.S", "crop-ratio-hook.o"),)
SOURCE_NAMES = ("crop_ratio.h", "crop_ratio.c", "crop_ratio_hook.S")
TOOL_NAMES = ("crop_ratio.py", HOOK_EXTENSION)

HOOK = (0xE0B44620, 8, "2de9fc478146454e")
HOOK_ENTRY = "crop_ratio_entry"
REFRESH = 0xE0B451F7
SYMBOLS = (HOOK_ENTRY, "crop_ratio_key", "crop_ratio_set", "crop_ratio_active", "crop_ratio_row",
           "crop_ratio_height_ok", "crop_ratio_mark_shot", "crop_ratio_shot_height", "crop_ratio_stops")
MIN_HEIGHT, MAX_HEIGHT, STEP, XPAN_HEIGHT = 2048, 4592, 16, 3024
STOPS = (3024, 2736, 2048, 4096, 3424)


def admit_choice(choice: str | None) -> str:
    choice = OFF if choice is None else choice
    if choice not in CHOICES:
        raise ValueError(f"unknown {FLAG} {choice!r}; choose one of {', '.join(CHOICES)}")
    return choice


def enabled(choice: str) -> bool:
    return choice != OFF


def facts(choice: str) -> dict:
    if not enabled(admit_choice(choice)):
        raise ValueError(f"crop ratio facts need {FLAG} {CAMERA}")
    return {"choice": choice, "start": "8192x3024", "width": 8192, "heights": list(STOPS),
            "control": "INFO on the aspect item of the Quick Control screen", "kept_after_power_off": False}


def check_hooks(hooks: list[dict], *, selected: bool) -> None:
    window = [(int(h["va"], 16), h["length"], h["original_hex"].lower(), h["destination"]) for h in hooks
              if h["destination"] == HOOK_ENTRY or int(h["va"], 16) == HOOK[0]]
    if window != ([(*HOOK, HOOK_ENTRY)] if selected else []):
        raise ValueError(f"crop ratio hook inventory disagrees with {FLAG}")


def hook_code(entry: int, key: int) -> bytes:
    """The linked hook up to its literals: only r2 == INFO calls C, then Canon's 8 bytes are replayed."""
    from contracts import thumb_branch

    code = bytes.fromhex("2de90f50" "dff81cc0" "6245" "02d1" "1046")  # push; ldr r12; cmp r2,r12; bne; mov r0,r2
    code += thumb_branch(entry + len(code), key | 1, link=True)
    return code + bytes.fromhex("bde80f50" "2de9fc47" "8146" "024e" "dff80cf0")


def verify_linked(data: bytes, symbols: dict, t: dict, hooks: list[dict], *, minimum_user_left: int,
                  remaining_user_bytes: int) -> dict:
    """Check the finalized image; return the linked record."""
    missing = [n for n in SYMBOLS if n not in symbols]
    if missing:
        raise ValueError("crop ratio symbols missing from opt-in build: " + ", ".join(missing))
    if remaining_user_bytes < minimum_user_left:
        raise ValueError("crop ratio Canon heap floor")
    check_hooks(hooks, selected=True)
    for name in SYMBOLS:
        if not symbols["_resident_start"] <= symbols[name] < symbols["_resident_data_end"]:
            raise ValueError(name + " outside resident initialized section")
    load = symbols["_resident_load_offset"] - symbols["_resident_start"]
    at = load + symbols["crop_ratio_stops"]
    if struct.unpack_from(f"<{len(STOPS)}H", data, at) != STOPS:
        raise ValueError("crop ratio: the linked heights differ")
    entry = symbols[HOOK_ENTRY]
    code = hook_code(entry, symbols["crop_ratio_key"])
    literals = struct.pack("<3I", 0x1000000E, 0x000359B8, HOOK[0] + HOOK[1] | 1)
    if entry % 4 or data[load + entry:load + entry + len(code)] != code:
        raise ValueError("crop ratio: the linked hook differs from its source")
    if literals not in data[load + entry:load + entry + len(code) + 16]:
        raise ValueError("crop ratio: the linked hook's literals differ")
    patch = struct.pack("<3I", HOOK[0], entry | 1, HOOK[1]) + bytes.fromhex(HOOK[2])
    if data.count(patch) != 1 or data.count(struct.pack("<I", REFRESH)) != 1:
        raise ValueError("crop ratio: the patch record or the refresh call differs")
    return {**t, "remaining_user_bytes": remaining_user_bytes, "hardware_verified": False}
