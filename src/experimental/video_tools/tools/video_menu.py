# SPDX-License-Identifier: GPL-2.0-or-later
"""Build-side owner of the two entries in Canon's Setup menu that choose the diagram and the framing lines (part of --scopes).

video_menu_hook.S stands in two of Canon's functions: the one that gives a text of the menu, and the one that looks up what an entry
starts. video_menu.c has the names and the work of SET, video_choice.c keeps the choice in a file on the card. In an image with --video-menu the
hooks serve R Mod's own page instead, and other files stand behind them (tools/video_page.py).

Checks the linked image: both hooks with their patch records, the bindings to Canon's functions, the name of the file, and the
place of the state. tools/scopes.py calls it.
"""
from __future__ import annotations

import struct

import canon_names
from contracts import thumb_branch

C_MODULES = ("video_menu", "video_choice")
ASM_MODULES = (("video_menu_hook.S", "video-menu-hook.o"),)
SOURCE_NAMES = ("video_menu.h", "video_file_canon.h", "video_menu_canon.h", "video_menu.c", "video_choice.c", "video_file.inc", "video_menu_hook.S")

TEXT_ENTRY = "video_menu_text_entry"
START_ENTRY = "video_menu_start_entry"
# Address, length and old bytes of the two windows, and the hook that stands there
HOOKS = ((0xE0B5D22C, 8, "70b5044601210e20", TEXT_ENTRY), (0xE0A31578, 8, "70b50d46594c0146", START_ENTRY))
SYMBOLS = (TEXT_ENTRY, START_ENTRY, "video_menu_text", "video_menu_record", "video_choice", "video_choice_step", "video_file_api",
           "video_choice_state")
ENTRY_SYMBOLS = ("video_menu_next_scope", "video_menu_api")  # not with --video-menu
NEXT_ENTRY = "shutter_label_entry"  # with --video-menu and --shutter-count the text hook goes on to that one
STATE_BYTES = 44  # struct video_choice_state
FILE_PATHS = (b"B:/RMODTOOL.CFG\0", b"B:/RMODCOPY.CFG\0")  # the choice, and the same once more
IMPORTS = {
    "video_menu": {"scopes_state", "video_choice_state"},
    "video_choice": {"root_mod_active"},
}
SCREENSHOT_IMPORTS = {"one_press_state", "inject_guard"}  # of video_choice.o with --screenshot: its files come first


def _calls(*names: str) -> tuple[int, ...]:
    return tuple(canon_names.NAMES[name].number for name in names)


# Canon's functions in the order of struct video_menu_api behind our first word, and of struct video_file_api; None is ours
MENU_CALLS = _calls("MENU_DIALOG_OF_PAGE", "MENU_ROW", "MENU_NAME_ROW", "DIALOG_DRAW")
FILE_CALLS = (None, None, *_calls("FIO_MOUNT_CHECK", "FIO_OPEN"), None, *_calls(
    "FIO_READ", "FIO_CLOSE", "FIO_REMOVE", "FIO_CREATE", "MAP_CPU_BUFFER", "FIO_WRITE_LARGE", "UNMAP_CPU_BUFFER", "FIO_FLUSH"))


def imports(name: str, *, screenshot: bool) -> set[str]:
    """What this object may take from the rest of the image."""
    return IMPORTS[name] | (SCREENSHOT_IMPORTS if screenshot and name == "video_choice" else set())


def text_hook_code(at: int, text: int) -> bytes:
    """The machine code of video_menu_text_entry linked at `at`, up to its last jump."""
    code = bytes.fromhex("2de90f50")  # push.w {r0-r3,r12,lr}
    code += thumb_branch(at + len(code), text | 1, link=True)
    code += bytes.fromhex("08b1" "05b0" "00bd")  # cbz r0 to the pop.w; add sp,#20; pop {pc}
    return code + bytes.fromhex("bde80f50" + HOOKS[0][2])  # pop.w {the same}, then Canon's four instructions


def start_hook_code(at: int, record: int) -> bytes:
    """The same of video_menu_start_entry. Canon's third instruction is left out here: its word lies elsewhere."""
    code = bytes.fromhex("2de90f50")  # push.w {r0-r3,r12,lr}
    code += thumb_branch(at + len(code), record | 1, link=True)
    code += bytes.fromhex("08b1" "05b0" "00bd")  # cbz r0 to the pop.w; add sp,#20; pop {pc}
    return code + bytes.fromhex("bde80f50" + HOOKS[1][2][:8])  # pop.w {the same}; push {r4-r6,lr}; mov r5,r1


def loaded_word(data: bytes, load: int, at: int, register: int) -> tuple[int, int]:
    """What the instruction at address `at` loads into this register from a word near by, and the length of the instruction.

    `load` is what has to be added to an address to find it in `data`. Another instruction is an error."""
    first, second = struct.unpack_from("<2H", data, load + at)
    if register < 8 and first >> 8 == 0x48 | register:  # ldr rN,[pc,#n]; only r0 to r7
        length, place = 2, 4 * (first & 0xFF)
    elif first == 0xF8DF and second >> 12 == register:  # ldr.w rN,[pc,#n]
        length, place = 4, second & 0xFFF
    else:
        raise ValueError(f"no load of r{register} at {at:#x}")
    place += (at + 4) & ~3
    if not 0 <= load + place <= len(data) - 4:
        raise ValueError(f"the load of r{register} at {at:#x} leads out of the image")
    return struct.unpack_from("<I", data, load + place)[0], length


def symbols_of(page: bool) -> tuple[str, ...]:
    """page: the image has --video-menu."""
    return SYMBOLS if page else (*SYMBOLS, *ENTRY_SYMBOLS)


def _check_rest(data: bytes, load: int, at: int, back: int, entry: str) -> None:
    """The end of a hook, from `at` on: what it loads, and the jump back into Canon's code."""
    try:
        if entry == START_ENTRY:  # ldr r4 with the address of Canon's table, then Canon's mov r1,r0
            word, length = loaded_word(data, load, at, 4)
            at += length
            if word != canon_names.NAMES["MENU_STARTS"].number or data[load + at:load + at + 2] != bytes.fromhex(HOOKS[1][2][12:]):
                raise ValueError("another table, or another instruction behind it")
            at += 2
        if loaded_word(data, load, at, 15)[0] != back:  # ldr.w pc
            raise ValueError("it goes back to another place")
    except (ValueError, struct.error) as error:
        raise ValueError(f"{entry}: the end of the linked hook differs: {error}") from error


def _check_hooks(data: bytes, symbols: dict, chained: bool) -> None:
    """Both hooks, the words that they load, and the two patch records, byte for byte. chained: the text hook goes on to the shutter count's."""
    load = symbols["_resident_load_offset"] - symbols["_resident_start"]
    codes = (text_hook_code(symbols[TEXT_ENTRY], symbols["video_menu_text"]),
             start_hook_code(symbols[START_ENTRY], symbols["video_menu_record"]))
    for (va, length, before, entry), code in zip(HOOKS, codes):
        at = load + symbols[entry]
        goes_on = chained and entry == TEXT_ENTRY
        if goes_on:  # in place of Canon's instructions, which stand at the end of the next hook
            code = code[:-length]
            code += thumb_branch(symbols[entry] + len(code), symbols[NEXT_ENTRY] | 1, link=False)
        if symbols[entry] % 4 or data[at:at + len(code)] != code:
            raise ValueError(f"{entry}: the linked hook differs from its source")
        if not goes_on:
            _check_rest(data, load, symbols[entry] + len(code), va + length | 1, entry)
        if data.count(struct.pack("<3I", va, symbols[entry] | 1, length) + bytes.fromhex(before)) != 1:
            raise ValueError(f"{entry}: the patch record differs")


def verify_linked(data: bytes, symbols: dict, sizes: dict, *, page: bool = False) -> None:
    """Check the finalized image; an error says what is wrong. page: the image has --video-menu."""
    start, end = symbols["_resident_start"], symbols["_resident_data_end"]
    state = symbols["video_choice_state"]
    if state % 4 or sizes.get("video_choice_state") != STATE_BYTES or not (
            symbols["_bss_start"] <= state <= state + STATE_BYTES <= symbols["_bss_objects_end"]):
        raise ValueError("video_choice_state outside owned BSS")
    for name in symbols_of(page):
        if name != "video_choice_state" and not start <= symbols[name] < end:
            raise ValueError(name + " outside resident initialized section")
    for table, calls in (("video_file_api", FILE_CALLS), *(() if page else (("video_menu_api", (None, *MENU_CALLS)),))):
        found = struct.unpack_from(f"<{len(calls)}I", data, symbols["_resident_load_offset"] + symbols[table] - start)
        if any(got != want if want else not (got & 1 and start <= got < end) for got, want in zip(found, calls)):
            raise ValueError(f"linked {table} table mismatch")
    if not page and any(data.count(path) != 1 for path in FILE_PATHS):  # tools/video_page.py has its own two
        raise ValueError("the name of a file with the choice differs")
    _check_hooks(data, symbols, chained=page and NEXT_ENTRY in symbols)
