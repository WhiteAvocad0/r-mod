"""One image for several EOS R5 firmwares (builds without a ROM dump only).

R Mod is written with the numbers of firmware 2.2.1. The sources call each of them by name (tools/canon_names.py), so the image is
compiled once, and only the linker puts the numbers in. Its list says where each one stands. Behind the image come this
list, once, and for each other firmware a table with its numbers. The camera measures its own firmware and boot loader at each
start, takes the table that was made for the two and puts the numbers in (src/r5_221/firmware_table.c), before anything is
copied. The tables are in memory only until Canon starts.

A firmware is one file in config/firmware/r5/, a boot loader one in config/boot_loader/r5/. Nothing else has to change for a new
one: builder and app look into these folders. A number that a firmware's file does not have yet leaves the firmware out of
the builds that need the number, and the build says so. An option that is only a part of others (PARTS) is left out alone: the image still
starts on that firmware and has everything else.

Before the tables go behind the image, the build links it once more for each firmware with that firmware's numbers, and compares
every word with what the camera will make from the tables."""
from __future__ import annotations

import argparse
import json
import re
import struct
import subprocess
import sys
import zlib
from dataclasses import dataclass, field
from pathlib import Path

import canon_names
from contracts import TARGET_CONTRACT, XPAN_TARGET_CONTRACT, validate_layout
from image_format import FOOTER_MAGIC, PLACEHOLDER, finalize_image
import no_dump

ROOT = Path(__file__).resolve().parent.parent
FIRMWARE_DIR = ROOT / "config" / "firmware"
LOADER_DIR = ROOT / "config" / "boot_loader"
CAMERA = "r5"  # its folder in both, as in src/r5_221; the numbers of another camera would go into a folder of their own
CAMERA_DIR = ROOT / "config" / "camera"  # Canon's number of the model, only for the message on the screen
FEATURES_PATH = ROOT / "config" / "features.json"
SOURCES = tuple(ROOT / "src" / "r5_221" / n for n in (
    "firmware_table.h", "firmware_table.c", "start_message.h", "start_message.c"))
C_SOURCES = tuple((path, path.stem + ".o") for path in SOURCES if path.suffix == ".c")
HOME = canon_names.HOME
ALL = "all"
FLAG = "--firmware"
NEEDS_NO_ROM = f"{FLAG}: an image that is built with --rom starts on firmware {HOME} only"

FOR_ASSEMBLER = ("-DCANON_LINKED=1",)
FOR_C = (*FOR_ASSEMBLER, "-mlong-calls", "-include", canon_names.HEADER)

MAGIC, FORMAT, NAME_BITS, MOST_ROWS, MOST_BYTES = 0x58495343, 6, 12, 32, 0x40000  # FIRMWARE_TABLE_... in firmware_table.h
MESSAGE_MEMORY = 0x200000  # start_message.h: START_MESSAGE_MEMORY behind the start of autoexec.bin
HEAD, ROW = struct.Struct("<8I"), struct.Struct("<6I")  # struct firmware_table and struct firmware_row there
RESIDENT_BASE = "canon_resident_base"
IN_FIRMWARE_JSON = {"signature": "FIRMWARE_SUM", "user_start": "FREE_MEMORY_START", "user_length": "FREE_MEMORY_BYTES",
                    "objects_start": "OBJECTS_START", "resident_base": "RESIDENT_BASE"}


@dataclass(frozen=True)
class Part:
    """An option without which the rest of an image still works. On a firmware on which it does not work yet the camera puts another number
    in place of its switch, and then the C code does nothing of the option and uses none of its numbers."""
    switch: str  # its name in canon_names.tsv; the number there says that the option works
    what: str  # for the user, in message()
    files: str  # its sources begin with this
    define: str  # what the other sources have for it stands between #ifdef with this and #else or #endif


PARTS = {"scopes_fast_modes": Part("FAST_MODES_KNOWN", "the diagrams in 8K MP4 and in 4K at 100p and 120p", "single_pass", "R5_SINGLE_PASS")}
# In the linker's list: a word with an address, and jumps whose distance is the same on every firmware
WORD, NEAR = "R_ARM_ABS32", {"R_ARM_THM_CALL", "R_ARM_THM_JUMP24", "R_ARM_THM_JUMP19", "R_ARM_THM_JUMP11", "R_ARM_THM_JUMP8",
                             "R_ARM_CALL", "R_ARM_JUMP24", "R_ARM_REL32", "R_ARM_V4BX", "R_ARM_NONE"}
# Numbers in the sources that only look like an address of Canon. check_numbers() stops the build at any other one without a name.
NO_ADDRESS = frozenset((
    # sizes, limits and masks: 4 KiB, 16 KiB and its mask, 64 KiB, 256 KiB, 1 MiB; low 15 and 16 bits; Q15 1.0 of the tones
    0x1000, 0x4000, 0x3FFF, 0x10000, 0x40000, 0x100000, 0x7FFF, 0xFFFF, 0x8000,
    10_000, 30_000, 99_999, 100_000, 1_000_000,  # powers of ten to write numbers, waiting times, the highest screenshot number
    0x80010,  # minimum_user_left in config/firmware.json
    4832, 38_400, 0x120000,  # hw_jpeg_inject.h: bytes of a row, of a strip and of the memory for the screenshot
    # single_pass_*.c and .h: bytes of a map and of a piece of it, times in microseconds, bits and values of registers of the waveform unit
    81_920, 5120, 5000, 200_000, 0x1FFF, 0x10001, 0xA0000, 0xD0001, 0xE0000,
    0xC8FC, 0x521D,  # tone_gen.c: factors of the sine
    0x157C,  # one_press.c: a value in the block that Canon's Resize gets, seen on a camera
    # instructions of the processor, whole or a part; the last one is also the mark of a finished image
    0x4700, 0x4800, 0x6000, 0xD000, 0xF000, 0xF100, 0xF800, 0xF8DF, 0xE12FFF13,
    0x178780, 0x5FD3A,  # canon_start.c: sums over two functions of the boot loader
    0xE0000000, 0xE1000000,  # Canon's ROM and the end of its first 16 MiB, the same on every firmware
    0x1D406, 0x114406, 0xE005D406,  # multi_plan.c: page table entries, or their attributes
    0xDFFC4800,  # root_profile.c: the root of the page table, a register compared at the start
    0xFF80,  # start_message.c: white
    # Video tools. scopes_plan.c: factors of the colour matrix. quick_drag.c: how a finger's steps become points of the diagram
    0x1932, 0x1DB1, 0x7883, 0x7D01, 11_520, 11_531, 93_116, 93_207,
    0x20000, 0x80000, 0xF0000,  # quick_row.h and quick_touch.c: single bits
    0x1600, 0x2304,  # waveform_open_driver.c and scopes_view.c: places in objects of Canon's, the same on every firmware so far
    0xC0D00, 0xC1300, 0xC2300, 0xC2400, 0xC2700,  # video_page.c and video_number_page.c: properties of Canon's items
    4320,  # video_number_page.c: lines of an 8K movie
    # markers_plan.c: the parts of a safe area, in millionths
    800_000, 880_000, 900_000, 930_000, 950_000, 894_427, 948_683, 961_769, 974_679,
    # The diagrams of the processor. counted_measure.c: microseconds in one step; counted_picture.h: the most of a count; scopes_lines.c: 5000 nit;
    # counted_unit.c: 1.402 and 1.772 of the colour matrix, with 12 bits behind the point
    8_000, 0x7FFE, 5_000, 5_743, 7_258,
    # start_message.h and start_message.c: distances inside the boot loader
    0x1454, 0x2606, 0x284C, 0x284E, 0x2914, 0x2A1C, 0x39A6, 0x3A0C, 0x3BAA, 0x3BBE, 0x3BF6, 0x3DA0, 0x5454, 0x54E0, 0x6B2D8,
))
# Written by the build, and looks like an address in RAM: tones, the length of the user's sounds, the version 2.2.1
MADE_SAMPLES = {"capture-cue-bindings.c", "rec-tone-bindings.c"}
# Sources with nothing but calculation, whose tables come from published formulas: no address of Canon can stand there
CALCULATED = {"counted_cie.c"}
MADE_LINES = re.compile(r"\.equ (?:AUDIO_PCM_BYTES|SHUTTER_PCM_BYTES|FW_HOME_FIRMWARE), ")
# Where a number can be an address of Canon: its ROM (64 MiB), the on-chip memory below it (256 KiB), and RAM from FIRST_RAM on,
# below which most numbers are sizes and bits
PAGE, PROGRAM, SUMMED = 4096, 0x100000, 0x40000  # Canon's program behind the start of the ROM, and how much of it program_crc32 is over
SIZES = ("DIALOG_COUNT",)  # numbers for which the sources set memory aside, as many as on 2.2.1
DIALOGS = ("DIALOG_MENU_PAGE", "DIALOG_NUMBER_PAGE", "DIALOG_LINE_PAGE")  # numbers of dialogs, from 1 to DIALOG_COUNT
ROM, LOADER_RAM, FIRST_RAM = range(0xE0000000, 0xE4000000), range(0xDFFC0000, 0xE0000000), 0x1000


@dataclass(frozen=True)
class Firmware:
    """A firmware together with one of the boot loaders that a camera with it may have."""
    firmware: str
    boot_loader: str
    started_on_camera: bool
    program_crc32: int
    loader_crc32: int
    numbers: dict[str, str]  # by name, as in config/canon_names.tsv
    code: dict[tuple[int, int], tuple[int, int]]  # region on 2.2.1, address and bytes -> address there, checksum
    not_yet: dict[str, str]  # option of the builder that does not work on this firmware -> reason
    more_code: dict[str, dict[int, int]] = field(default_factory=dict)  # group of regions -> address of one more page, checksum
    keeps_loader: bool = False  # Canon's update to it brings no boot loader: the camera keeps its own, maybe one without a file

    @property
    def title(self) -> str:
        """For messages."""
        return f"{self.firmware} with boot loader {self.boot_loader}"


VERSION = re.compile(r"\d+(?:\.\d+)+")  # the name of a firmware's or boot loader's file, without .json


def order(firmware: str) -> tuple[int, ...]:
    """The version as numbers, so that 1.10.0 comes behind 1.9.0."""
    return tuple(map(int, firmware.split(".")))


def content_crc32(data: dict) -> str:
    """The checksum of a firmware's or boot loader's file: over what it says, not over how it is written."""
    text = json.dumps({key: value for key, value in data.items() if key != "crc32"}, sort_keys=True, separators=(",", ":"))
    return f"0x{zlib.crc32(text.encode()):08X}"


def _load(path: Path) -> dict:
    """The content of a file, unchecked but for doubles."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=no_dump.once)
    except ValueError as exc:
        raise ValueError(f"{path}: damaged, or cut off ({exc})") from exc
    if type(data) is not dict:
        raise ValueError(f"{path}: damaged, it has no fields")
    return data


NEEDED = {  # the fields of each kind of file
    "firmware": ("program_crc32", "boot_loader", "started_on_camera", "not_yet", "numbers", "code"),
    "boot_loader": ("program_crc32", "numbers", "code"),
    "camera": ("model", "model_address"),
}


STATUS = "status"  # a file with this field is only a list of addresses for a port to another camera, and not complete yet
FOLDERS = "config/firmware/CAMERA, config/boot_loader/CAMERA or config/camera"


def _kind(data: dict) -> str | None:
    """What a file is for. A firmware's file names its boot loader too, so its other fields are looked at first."""
    if "started_on_camera" in data or "not_yet" in data:
        return "firmware"
    return next((kind for kind in NEEDED if kind in data), None)


def _complete(path: Path, data: dict, kind: str | None) -> dict:
    """Stops at a field that is missing or has the wrong form, and says which one. All that comes later relies on them."""
    if kind is None:
        raise ValueError(f"{path}: the field firmware, boot_loader or camera is missing")

    def need(row, where: str, *keys: str, form: type = str) -> None:
        """where: what stands in front of the field in the message"""
        for key in keys:
            if type(row) is not dict or key not in row:
                raise ValueError(f"{path}: the field {where}{key} is missing")
            if type(row[key]) is not form:
                raise ValueError(f"{path}: the field {where}{key} has the wrong form")

    forms = {"started_on_camera": bool, "not_yet": dict, "numbers": dict, "code": dict, "more_code": dict}
    for key in (kind, *NEEDED[kind], *(k for k in forms if k in data)):
        need(data, "", key, form=forms.get(key, str))
    for name, row in data.get("numbers", {}).items():
        need(row, f"numbers: {name}: ", "number")
    for group in data.get("code", {}):
        need(data["code"], "code: ", group, form=dict)
        for name, row in data["code"][group].items():
            need(row, f"code: {group}: {name}: ", "address", "checksum")
    for group in data.get("more_code", {}):
        need(data["more_code"], "more_code: ", group, form=dict)
        for address, row in data["more_code"][group].items():
            need(row, f"more_code: {group}: {address}: ", "beside", "checksum")
    return data


ABOUT = {
    "firmware": "What this file is for: the numbers of one EOS R5 firmware, so that an image that is made for several firmwares starts "
                "on it too (docs/usage.md). The fields are explained in docs/porting.md.",
    "boot_loader": "What this file is for: the numbers of one boot loader of the EOS R5. A camera can keep its boot loader when its "
                   "firmware is updated, so the two have files of their own (docs/porting.md).",
    "camera": "What this file is for: when R Mod does not start, the message on the screen can tell another camera from another firmware. "
              "Nothing else uses it, the checksums alone decide. model: Canon's number of this camera model. model_address: where Canon's "
              "ROM holds that number.",
}
ABOUT_NUMBERS = "numbers: where Canon's functions and data lie here, and how big some of them are. 'what' is from config/canon_names.tsv."
ABOUT_CODE = ("code: the regions of Canon's code that the camera compares at each start before R Mod changes anything: where each one lies "
              "here, and its checksum. Lengths and the way the checksum is made: config/region_checksums.json. A name such as "
              f"screenshot_page_e07e4000 gives the option that needs the region and its address in {HOME}; the address in this firmware or "
              f"boot loader stands in the address field. Addresses inside a purpose are those of {HOME} too.")
ABOUT_MORE = (f"more_code: whole pages of 4096 bytes that are compared too. What stands in one page of {HOME} can lie in several pages here. "
              "beside: the region of 'code' with the rest of it. The groups are those of config/region_checksums.json: an image compares "
              "those of its options.")
ABOUT_TOOL = ("The numbers are entered, all texts and the checksum of this file (crc32) are written by tools/firmware_tables.py: "
              "python3 tools/firmware_tables.py FILE after a change, --check to see whether the texts are up to date.")


def _regions(data: dict) -> dict[str, dict]:
    """The compared regions of a file by name, without their groups."""
    return no_dump.once([row for group in data["code"].values() for row in group.items()])


def explained(data: dict) -> dict:
    """The content of a file with the texts that say what each number is. What the tool does not know stays, and known() refuses it."""
    kind = _kind(data)
    out = {key: value for key, value in data.items() if key not in ("about", "crc32")}
    if "numbers" in data:
        order_of = list(canon_names.NAMES)
        given = sorted(data["numbers"].items(), key=lambda n: order_of.index(n[0]) if n[0] in order_of else -1)
        out["numbers"] = {n: {"number": v["number"], **({"what": canon_names.NAMES[n].what} if n in order_of else {})} for n, v in given}
    if "code" in data:
        given = _regions(data)
        out["code"] = {}
        for group, regions in no_dump.described().items():
            here = [(r["name"], given.pop(r["name"]), r["purpose"]) for r in regions.values() if r["name"] in given]
            if here:
                out["code"][group] = {n: {"address": r["address"], "checksum": r["checksum"], "purpose": why} for n, r, why in here}
        if given:
            out["code"]["unknown"] = given
    if "more_code" in data:
        purposes = {r["name"]: r["purpose"] for regions in no_dump.described().values() for r in regions.values()}
        out["more_code"] = {group: {address: {"checksum": r["checksum"], "beside": r["beside"],
                                              **({"purpose": purposes[r["beside"]]} if r["beside"] in purposes else {})}
                                    for address, r in sorted(pages.items())} for group, pages in data["more_code"].items()}
    about = [ABOUT[kind]] if kind else []
    about += [text for key, text in (("numbers", ABOUT_NUMBERS), ("code", ABOUT_CODE), ("more_code", ABOUT_MORE)) if key in data]
    return {"about": [*about, ABOUT_TOOL], **out}


def file_text(data: dict) -> str:
    """How a file is written: a line for each number, the checksum last. It shows damage and slips of the hand, not who made a change."""
    data = explained(data)
    return no_dump.readable({**data, "crc32": content_crc32(data)}) + "\n"


def write_file(path: Path, data: dict | None = None) -> None:
    """After a wanted change. data: what stands in the file, if it was read already."""
    path.write_text(file_text(data or _load(path)), encoding="utf-8", newline="\n")


def files() -> list[Path]:
    """All files that this tool writes. Not those of another camera that are only a list of addresses yet."""
    every = [p for folder in (FIRMWARE_DIR, LOADER_DIR) for p in sorted(folder.glob("*/*.json"))] + sorted(CAMERA_DIR.glob("*.json"))
    return [p for p in every if CAMERA in (p.parent.name, p.stem) or STATUS not in _load(p)]


def _whole(path: Path, kind: str | None = None, new: dict[Path, dict] | None = None) -> dict:
    """The content of a file whose checksum is right, with all its fields. new: contents that are to be written and get their
    checksum only then; they count in place of what the files hold now."""
    data = new[path.resolve()] if new and path.resolve() in new else _load(path)
    if STATUS in data:
        raise ValueError(f"{path}: this file has the field {STATUS}, so it is only a list of addresses for a port to another camera. "
                         "No image can be built with it")
    if new and path.resolve() in new:
        return _complete(path, data, kind or _kind(data))
    if data.get("crc32") != content_crc32(data):
        raise ValueError(f"{path}: the content does not fit its checksum, so a number in it may be wrong. Take the file from the "
                         "repository again. If you changed it on purpose: python3 tools/firmware_tables.py FILE")
    return _complete(path, data, kind or _kind(data))


def camera_model(camera: str = CAMERA) -> tuple[int, int]:
    """Canon's number of this camera model, and where in Canon's ROM the camera holds it."""
    return _model(CAMERA_DIR / f"{camera}.json")


def _model(path: Path, new: dict[Path, dict] | None = None) -> tuple[int, int]:
    """The same from this file. new: as in _whole"""
    if not path.is_file():
        raise ValueError(f"{path}: the file with the number of this camera model is missing")
    data = _whole(path, "camera", new)
    model, address = (no_dump.word(data[key], f"{path.name}: {key}") for key in ("model", "model_address"))
    if model in (0, 0xFFFFFFFF) or address not in ROM or address % 4:
        raise ValueError(f"{path.name}: no number of a model, or no word of Canon's ROM")
    return model, address


def _read(path: Path, name: str, names: dict[str, canon_names.Name], new: dict[Path, dict] | None = None) -> dict:
    """A firmware's or boot loader's file with everything checked that a wrong number could break later. Its names and regions
    have to be among those of 2.2.1, and each region must lie in the ROM. new: as in _whole"""
    data = _whole(path, name, new)
    if not VERSION.fullmatch(path.stem) or data[name] != path.stem:
        raise ValueError(f"{path.name}: the file is named after what it is for")
    if max(order(path.stem)) > 99:  # the message on the screen has two digits for each part, the table one byte
        raise ValueError(f"{path.name}: a part of a version is 99 at most")
    if unknown := set(data["numbers"]) - set(names):
        raise ValueError(f"{path.name}: not in {canon_names.TABLE.name}: {', '.join(sorted(unknown))}")
    numbers = {key: row["number"] for key, row in data["numbers"].items()}
    for key, text in numbers.items():
        names[key].check(text, path.name)
    by_name = {r["name"]: region for group in no_dump.described().values() for region, r in group.items()}
    code: dict[tuple[int, int], tuple[int, int]] = {}
    for here, row in _regions(data).items():
        if here not in by_name:
            raise ValueError(f"{path.name}: {here} is no region of {no_dump.CHECKSUMS_PATH.name}")
        (start, size), address = by_name[here], no_dump.word(row["address"], f"{path.name}: {here}")
        if address not in ROM or address + size > ROM.stop:
            raise ValueError(f"{path.name}: {here}: {row['address']} is not in Canon's ROM, the camera could not read it")
        if len({no_dump.whole_words({"address": a, "bytes": size})[1] for a in (start, address)}) != 1:
            raise ValueError(f"{path.name}: {here} needs another number of words there than on {HOME}")
        code[start, size] = address, no_dump.word(row["checksum"], f"{path.name}: {here}")
    more: dict[str, dict[int, int]] = {}
    for group, pages in data.get("more_code", {}).items():
        if group not in no_dump.described():
            raise ValueError(f"{path.name}: more_code: {group} is no group of {no_dump.CHECKSUMS_PATH.name}")
        for text, row in pages.items():
            address = no_dump.word(text, f"{path.name}: more_code")
            if address not in ROM or address % PAGE:
                raise ValueError(f"{path.name}: more_code: {text} is no page of Canon's ROM")
            if row["beside"] not in by_name:
                raise ValueError(f"{path.name}: more_code: {text}: {row['beside']} is no region of {no_dump.CHECKSUMS_PATH.name}")
            more.setdefault(group, {})[address] = no_dump.word(row["checksum"], f"{path.name}: {text}")
    return {**data, "numbers": numbers, "code": code, "more_code": more, "program_crc32": no_dump.word(data["program_crc32"], path.name)}


def known(camera: str = CAMERA, new: dict[Path, dict] | None = None, *, only: str | None = None) -> list[Firmware]:
    """Every firmware in the folder of a camera with every boot loader that it may meet, the newest first. new: as in _whole
    only: just this one. The files of the others are not read then, so damage in one of them does not matter."""
    firmware_dir, loader_dir = FIRMWARE_DIR / camera, LOADER_DIR / camera
    names = canon_names.NAMES
    options = {o["id"] for o in json.loads(FEATURES_PATH.read_text(encoding="utf-8"))["options"]}
    loaders = {p.stem: _read(p, "boot_loader", names, new) for p in loader_dir.glob("*.json")}
    found = []
    seen: dict[tuple[int, int], str] = {}
    paths = list(firmware_dir.glob(f"{only or '*'}.json"))
    if other := sorted(p.name for p in paths if not VERSION.fullmatch(p.stem)):
        raise ValueError(f"{firmware_dir}: {', '.join(other)}: a file here is named after its firmware, such as 2.2.0.json. "
                         "Rename it, or take it out of the folder")
    for path in sorted(paths, key=lambda p: order(p.stem), reverse=True):
        data = _read(path, "firmware", names, new)
        if type(data["started_on_camera"]) is not bool or data["boot_loader"] not in (*loaders, "any"):
            raise ValueError(f"{path.name}: started_on_camera is no true or false, or the boot loader has no file")
        if not loaders:
            raise ValueError(f"{path.name}: there is no file of a boot loader for this camera, so no image could start on it")
        if missing := set(IN_FIRMWARE_JSON.values()) - set(data["numbers"]):
            raise ValueError(f"{path.name}: every firmware needs {', '.join(sorted(missing))}")
        free, size, base, objects = (int(data["numbers"][n], 16) for n in (
            "FREE_MEMORY_START", "FREE_MEMORY_BYTES", "RESIDENT_BASE", "OBJECTS_START"))
        if not free + 8 <= base < objects or free + size != objects or (base - names["RESIDENT_BASE"].number) % 0x4000:
            raise ValueError(f"{path.name}: R Mod would not lie in the memory that Canon's firmware leaves free, or not as on {HOME}")
        if data["numbers"]["FIRMWARE_SUM"] == names["FIRMWARE_SUM"].home:
            raise ValueError(f"{path.name}: the sum of {HOME}, for which the camera takes no table")
        if unknown := set(data["not_yet"]) - options:
            raise ValueError(f"{path.name}: not_yet names no option of the builder: {', '.join(sorted(unknown))}")
        for name, loader in sorted(loaders.items(), reverse=True):
            if data["boot_loader"] in (name, "any"):
                if set(data["numbers"]) & set(loader["numbers"]) or set(data["code"]) & set(loader["code"]):
                    raise ValueError(f"{path.name}: also in the file of boot loader {name}")
                title = f"{path.name} with boot loader {name}"
                # The camera knows a firmware by these two checksums only. It could not tell the two files apart.
                if (other := seen.setdefault((data["program_crc32"], loader["program_crc32"]), title)) != title:
                    raise ValueError(f"{other} and {title}: the same checksums of Canon's program and boot loader, so one is a copy")
                found.append(Firmware(
                    path.stem, name, data["started_on_camera"], data["program_crc32"], loader["program_crc32"],
                    {**data["numbers"], **loader["numbers"]}, {**data["code"], **loader["code"]}, data["not_yet"], data["more_code"], data["boot_loader"] == "any"))
    return found


def firmwares() -> list[str]:
    """What the user can choose: the newest first. A file with another name than a version is none of them; known() refuses it."""
    names = (p.stem for p in (FIRMWARE_DIR / CAMERA).glob("*.json"))
    return sorted({HOME, *filter(VERSION.fullmatch, names)}, key=order, reverse=True)


def part_symbols(option: str) -> tuple[set[str], set[str]]:
    """What only this one of PARTS needs of a firmware, as the linker knows it: its numbers, and its compared pages. What another source or
    another option needs too is not among them: without that the firmware cannot be in the image at all."""
    part = PARTS[option]
    used, block = re.compile(r"\bCANON_([A-Z0-9_]+)"), re.compile(rf"^#ifdef {part.define}\n(.*?)^#(?=else\b|endif\b)", re.M | re.S)
    own: set[str] = set()
    others: set[str] = set()
    for path in sorted((ROOT / "src").rglob("*.[chS]")):
        if path == canon_names.HEADER or "tests" in path.relative_to(ROOT).parts:
            continue
        text = path.read_text(encoding="utf-8")
        whole = path.name.startswith(part.files)
        own.update(used.findall(text if whole else "".join(block.findall(text))))
        others.update(used.findall("" if whole else block.sub("#", text)))
    names = [canon_names.NAMES[n] for n in (own - others) & set(canon_names.NAMES)]
    mine = f"{option}_code_fingerprints"
    lists = {**{"": TARGET_CONTRACT["code_fingerprints"]}, **{n: v for n, v in XPAN_TARGET_CONTRACT.items() if n.endswith("code_fingerprints")}}
    pages = {no_dump.key(r) for r in lists[mine]} - {no_dump.key(r) for n, v in lists.items() if n != mine for r in v}
    return ({s for n in names if n.kind != "fixed" for s in (byte_symbols(n) if n.kind == "bytes" else [n.symbol])},
            {code_symbol(address, size) for address, size in pages if size == 4096})


class Choice:
    """The firmwares of one build. A firmware that the user named has to work, of all firmwares those come in that do."""

    def __init__(self, wanted: str | None, options: dict[str, str | None], available: list[Firmware] | None = None,
                 *, crop: bool = False):
        """wanted: a version, or None or ALL for all that work. options: those of the build, to leave out where they do not work yet.
        available: in place of the files. Only the files that this build needs are read: none for 2.2.1 and for XPan."""
        self.wanted = wanted or ALL
        self.left_out: dict[str, str] = {}
        self.chosen: list[Firmware] = []
        self.parts = [option for option in PARTS if options.get(option) not in (None, "off")]
        self.without: dict[str, dict[str, str]] = {option: {} for option in self.parts}  # firmware: why, for each of these options
        self.first_page: tuple[int, int] | None = None  # a region that every firmware compares, see compares()
        self.more_code: dict[str, list[tuple[int, int]]] = {}  # by title
        others = [f for f in (firmwares() if available is None else dict.fromkeys(f.firmware for f in available)) if f != HOME]
        if self.wanted not in (ALL, HOME, *others):
            raise ValueError(f"{FLAG}: no numbers for {self.wanted}; there are numbers for {', '.join([HOME, *others])}")
        if self.wanted == HOME:
            return
        if crop:
            for firmware in others:
                if self.wanted in (ALL, firmware):
                    self.leave_out(firmware, "XPan needs Canon's framing table, menu symbol and crop pages. "
                                   f"These are only known for {HOME}. Choose {HOME} for XPan or build without the crop.")
            return
        if available is None:
            available = known(only=None if self.wanted == ALL else self.wanted)
        self.chosen = [f for f in available if self.wanted in (ALL, f.firmware)]
        for f in self.chosen:
            for option, why in f.not_yet.items():
                if option in self.parts:
                    self.without[option][f.firmware] = why
                elif options.get(option) not in (None, "off"):
                    self.leave_out(f.firmware, f"{option}: {why}")

    def leave_out(self, firmware: str, why: str) -> None:
        """This firmware does not come into the image. An error when the user asked for just this one."""
        if self.wanted == firmware:
            raise ValueError(f"these options do not work on firmware {firmware} yet: {why}")
        self.left_out.setdefault(firmware, why)
        self.chosen = [f for f in self.chosen if f.firmware != firmware]

    def part_numbers(self, firmware: Firmware, values: dict[str, int], used: list[str]) -> dict[str, int]:
        """For the options of PARTS: their switches. One that does not work on this firmware also gets a number for each name in used that has
        none in values: 0 for a number that nothing uses then, and in place of a page that cannot be compared one that is right there."""
        out = {}
        for option in self.parts:
            switch = canon_names.NAMES[PARTS[option].switch]
            numbers_, pages = part_symbols(option)
            pages |= {s.replace("canon_code_", "canon_sum_") for s in pages}
            if lacking := sorted(s for s in used if s not in values and s in numbers_ | pages and s != switch.symbol):
                self.without[option].setdefault(firmware.firmware, f"no number yet for {', '.join(lacking)}")
            if firmware.firmware not in self.without[option]:
                out[switch.symbol] = switch.number
                continue
            page = min((place for (_, size), place in firmware.code.items() if size == 4096), default=None)
            out[switch.symbol] = 0
            out.update({s: 0 for s in lacking if s in numbers_})
            if page:
                out.update({s: page[s.startswith("canon_sum_")] for s in lacking if s in pages})
        return out

    def __bool__(self) -> bool:
        """Is there any firmware beside 2.2.1? Without one the image gets no tables."""
        return bool(self.chosen)

    def compares(self, regions: list[dict], groups: list[str]) -> None:
        """What this build compares: its regions, and the names of their groups. A firmware can need more pages for them than 2.2.1."""
        self.first_page = next(no_dump.key(r) for r in regions if r["bytes"] == PAGE)
        keys = {no_dump.key(r) for r in regions if r["bytes"] == PAGE}
        for f in self.chosen:
            already = {f.code[key][0] for key in keys if key in f.code}
            pages = {a: checksum for group in groups for a, checksum in f.more_code.get(group, {}).items() if a not in already}
            self.more_code[f.title] = sorted(pages.items())

    @property
    def more_pages(self) -> int:
        """So many regions more has the list in the image, enough for each firmware."""
        return max(map(len, self.more_code.values()), default=0)

    def more_numbers(self, code: dict[tuple[int, int], tuple[int, int]], title: str | None = None) -> dict[str, int]:
        """The places and checksums of these regions. Where a firmware has fewer of them, one page is compared again."""
        if not self.more_pages or self.first_page not in code:
            return {}
        pages = self.more_code.get(title, [])
        pages = [*pages, *[code[self.first_page]] * (self.more_pages - len(pages))]
        return {more_symbol(i, what): value for i, page in enumerate(pages) for what, value in zip(("code", "sum"), page)}

    def home_numbers(self) -> dict[str, int]:
        """The numbers of 2.2.1, with which the image is linked."""
        return {**home_numbers(), **self.more_numbers({key: (key[0], checksum) for key, checksum in no_dump.load_checksums().items()})}

    def record(self) -> dict:
        """For build.json and for what the build prints."""
        starts = dict.fromkeys([HOME, *(f.firmware for f in self.chosen)])
        ran = [HOME, *dict.fromkeys(f.firmware for f in self.chosen if f.started_on_camera)]
        without = {option: {f: why for f, why in reasons.items() if f in starts} for option, reasons in self.without.items()}
        keeps = [f for f in self.chosen if f.keeps_loader]
        return {"wanted": self.wanted, "starts_on": list(starts), "has_run_on_a_camera": ran, "left_out": self.left_out,
                **({"without": without} if any(without.values()) else {}),
                "keeps_boot_loader": list(dict.fromkeys(f.firmware for f in keeps)),
                "known_boot_loaders": list(dict.fromkeys(f.boot_loader for f in keeps))}


ONLY_HOME = {"wanted": HOME, "starts_on": [HOME], "has_run_on_a_camera": [HOME], "left_out": {}, "keeps_boot_loader": [],
             "known_boot_loaders": []}


def message(record: dict) -> str:
    """The same in words."""
    never = [f for f in record["starts_on"] if f not in record["has_run_on_a_camera"]]
    lines = [f"This image starts on firmware {', '.join(record['starts_on'])}. On any other R Mod does not start: the camera "
             "starts as usual, or stops if its boot loader is unknown."]
    if never:
        lines.append(f"Only {', '.join(record['has_run_on_a_camera'])} has ever run on a camera. Nobody has tried {', '.join(never)} yet: "
                     "the numbers were compared with Canon's code on a PC only.")
    for option, reasons in record.get("without", {}).items():
        for why in dict.fromkeys(reasons.values()):
            lines.append(f"On firmware {', '.join(f for f in reasons if reasons[f] == why)} it works without {PARTS[option].what} ({why}). "
                         "Everything else of it is there too.")
    if keeps := record.get("keeps_boot_loader"):  # not in the record of an older build
        lines.append(f"Canon's update to {', '.join(keeps)} brings no boot loader (the program that starts the camera), so the camera "
                     f"keeps the one it has. R Mod knows {', '.join(record['known_boot_loaders'])}. Which one a camera has from the "
                     "factory is not known: with another one R Mod does not start (message S3 on the screen, if it can be shown).")
    lines += [f"Left out: {firmware} ({why})" for firmware, why in record["left_out"].items()]
    return "\n".join(lines)


def version_word(version: str) -> int:
    """2.2.1 as 0x00020201, 0.32 as 0x00000020."""
    word = 0
    for part in order(version):
        word = word << 8 | part
    return word


def assembler_lines(manifest: dict) -> str:
    """For firmware.inc: the image is for several firmwares, which one the numbers in it belong to, and the camera model."""
    model, address = camera_model()
    return (f".equ FW_CAMERA_MODEL, {model:#x}\n.equ FW_CAMERA_MODEL_PLACE, {address - ROM.start:#x}\n"
            f".equ FW_FIRMWARE_TABLES, 1\n.equ FW_HOME_FIRMWARE, {version_word(HOME):#x}\n"
            f".equ FW_HOME_SUM, {manifest['signature']:#x}\n")


def inputs(choice: Choice) -> list[Path]:
    """The files that this build depends on, for its record."""
    files = [FIRMWARE_DIR / CAMERA / f"{f.firmware}.json" for f in choice.chosen]
    files += [LOADER_DIR / CAMERA / f"{f.boot_loader}.json" for f in choice.chosen]
    return [*SOURCES, Path(__file__).resolve(), CAMERA_DIR / f"{CAMERA}.json", *dict.fromkeys(files)]


# --- a dump of the firmware that a file is for

def from_rom(path: Path, data: dict, rom: bytes) -> dict:
    """The content of a firmware's or boot loader's file with the checksums of its regions made from a dump of the same firmware. Stops when
    the dump is of another one, and when Canon's bytes at a hook are not those that the file, or 2.2.1, has."""
    kind, first = _kind(data), ROM.start
    start, end = {"firmware": (PROGRAM, PROGRAM + SUMMED), "boot_loader": (0, PROGRAM)}.get(kind, (0, 0))
    if not end or f"0x{zlib.crc32(rom[start:end]):08X}" != data["program_crc32"]:
        raise ValueError(f"{path.name}: this is no dump of it, the checksum of Canon's program is another one")
    sizes = {r["name"]: key for regions in no_dump.described().values() for key, r in regions.items()}
    if unknown := set(_regions(data)) - set(sizes):
        raise ValueError(f"{path.name}: no region of {no_dump.CHECKSUMS_PATH.name}: {', '.join(sorted(unknown))}")

    # The files of some updates bring no boot loader. Then its place in the dump is empty and says nothing about the camera.
    no_loader = len(set(rom[:PROGRAM])) == 1

    def checksum(address: str, size: int, given_before: str) -> str:
        """Of the whole words that hold this region. given_before: stays when the dump does not hold the boot loader and this is in it."""
        at, words = no_dump.whole_words({"address": no_dump.word(address, path.name), "bytes": size})
        if not first <= at <= first + len(rom) - 4 * words:
            raise ValueError(f"{path.name}: {address} is not in the dump")
        if no_loader and at < first + PROGRAM:
            return given_before
        return f"0x{no_dump.checksum(rom[at - first : at - first + 4 * words]):08X}"

    code = {group: {name: {**r, "checksum": checksum(r["address"], sizes[name][1], r["checksum"])} for name, r in regions.items()}
            for group, regions in data["code"].items()}
    more = {group: {a: {**r, "checksum": checksum(a, PAGE, r["checksum"])} for a, r in pages.items()} for group, pages in data.get("more_code", {}).items()}
    given = {name: row["number"] for name, row in data["numbers"].items()}
    for hook in no_dump.all_hooks():
        name = canon_names.named(int(hook["va"], 16))
        if not name or name.name not in given:
            continue
        before = hook["original_hex"].lower()
        if other := next((n.name for n in canon_names.NAMES.values() if n.kind == "bytes" and n.home == before), None):
            before = given.get(other, "missing")
        at = int(given[name.name], 16) - first
        if rom[at : at + hook["length"]].hex() != before:
            raise ValueError(f"{path.name}: {name.name}: Canon's bytes there are not those that the hook replaces. " + (
                f"They belong into {other}" if other else f"If the hook fits there, its bytes need a name of the kind bytes in {canon_names.TABLE.name}"))
    return {**data, "code": code, **({"more_code": more} if more else {})}


# --- names for the linker

def code_symbol(address: int, size: int, what: str = "code") -> str:
    """The name of a compared region of Canon's code (what: code), or of its checksum (sum)."""
    return f"canon_{what}_{address:08x}" + (f"_{size}" if size != 4096 else "")


def more_symbol(n: int, what: str = "code") -> str:
    """The same for one of the regions that only some firmwares have (Choice.compares)."""
    return f"canon_{what}_more_{n}"


def in_words(symbols: list[str]) -> str:
    """What a firmware's file lacks, for its reader: the names with what they are, and the regions with why they are compared."""
    by_symbol = {n.symbol: f"no number for {n.name} ({n.what})" for n in canon_names.NAMES.values() if n.kind != "bytes"}
    by_symbol.update({s: f"no number for {n.name} ({n.what})" for n in canon_names.NAMES.values() if n.kind == "bytes" for s in byte_symbols(n)})
    for regions in no_dump.described().values():
        for key, r in regions.items():
            by_symbol.update({code_symbol(*key, what): f"Canon's code {r['name']} was not compared there ({r['purpose']})" for what in ("code", "sum")})
    texts = list(dict.fromkeys(by_symbol.get(s, f"no number for {s}") for s in symbols))
    return "; ".join(texts[:3]) + (f"; and {len(texts) - 3} more" if len(texts) > 3 else "")


def byte_symbols(name: canon_names.Name) -> list[str]:
    """A row of bytes is several 32-bit words, and each needs a name of its own."""
    return [f"{name.symbol}_{i}" for i in range((len(name.home) + 7) // 8)]


def words_of(text: str) -> list[int]:
    """Bytes in hex as 32-bit words, with 0 at the end."""
    raw = bytes.fromhex(text)
    raw += bytes(-len(raw) % 4)
    return list(struct.unpack(f"<{len(raw) // 4}I", raw))


def named_bytes(home: str) -> list[str] | None:
    """The names of these bytes of 2.2.1, word by word, when they are others on another firmware."""
    for name in canon_names.NAMES.values():
        if name.kind == "bytes" and name.home == home:
            return byte_symbols(name)
    return None


def numbers(texts: dict[str, str], code: dict[tuple[int, int], tuple[int, int]]) -> dict[str, int]:
    """What the linker gets for each name."""
    out: dict[str, int] = {}
    for key, text in texts.items():
        name = canon_names.NAMES[key]
        if name.kind == "bytes":
            out.update(zip(byte_symbols(name), words_of(text)))
        elif name.kind != "fixed":
            out[name.symbol] = int(text, 16)
    for (address, size), (there, checksum) in code.items():
        out[code_symbol(address, size)] = there & ~3  # compared by whole words
        out[code_symbol(address, size, "sum")] = checksum
    return out


def home_numbers() -> dict[str, int]:
    """The numbers of 2.2.1, with which the image is linked."""
    return numbers({n.name: n.home for n in canon_names.NAMES.values()},
                   {(a, n): (a, checksum) for (a, n), checksum in no_dump.load_checksums().items()})


def write_numbers(path: Path, values: dict[str, int]) -> Path:
    """A file for the linker."""
    path.write_text("".join(f"{symbol} = {value:#x};\n" for symbol, value in values.items()))
    return path


def link_script(template: str, manifest: dict) -> str:
    """handoff.ld with the numbers of a firmware in place of its @NAMES@."""
    for key, value in {
        "AUTOEXEC_BASE": manifest["autoexec_base"],
        "RESIDENT_BASE": manifest["resident_base"],
        "STACK_BYTES": manifest["private_stack_bytes"],
        "OBJECTS_START": manifest["objects_start"],
    }.items():
        template = template.replace("@" + key + "@", hex(value))
    return template


# --- places and tables

def places(relocations: str, symbols: dict[str, int], values: dict[str, int]) -> dict[int, str]:
    """From the linker's list (readelf -rW): each word of the image that holds a number of Canon or an address of R Mod's own
    resident part, which lies elsewhere on some firmwares."""
    start, end = symbols["_resident_start"], symbols["_reserved_end"]
    base, load = symbols["_start"], symbols["_resident_load_offset"]
    found: dict[int, str] = {}
    for line in relocations.splitlines():
        row = line.split()
        if len(row) < 3 or not row[2].startswith("R_ARM_"):
            continue
        at, kind = int(row[0], 16), row[2]
        symbol, value = (row[4], int(row[3], 16)) if len(row) > 4 else ("", 0)
        own = start <= value <= end
        if symbol in values:
            if kind != WORD:
                raise ValueError(f"{symbol} at {at:#x} stands inside an instruction ({kind}), only a whole word can be changed")
        elif symbol.startswith("canon_") and symbol not in symbols:
            raise ValueError(f"{symbol} has no number")
        elif kind in NEAR or kind != WORD and not own:
            continue
        elif not own:
            continue
        elif kind != WORD:
            raise ValueError(f"{symbol} at {at:#x}: an address of R Mod inside an instruction ({kind})")
        else:
            symbol = RESIDENT_BASE
        place = at - start + load if start <= at < symbols["_resident_data_end"] else at - base
        if place % 4 or not 0 <= place < symbols["_image_bytes"] - 8 or found.setdefault(place, symbol) != symbol:
            raise ValueError(f"{symbol} at {at:#x}: no whole word of the image, or two names for one word")
    return dict(sorted(found.items()))


def add(image: bytes, where: dict[int, str], differences: dict[str, int]) -> bytes:
    """What the camera does with a table."""
    out = bytearray(image)
    for place, symbol in where.items():
        old, = struct.unpack_from("<I", out, place)
        struct.pack_into("<I", out, place, (old + differences.get(symbol, 0)) & 0xFFFFFFFF)
    return bytes(out)


def with_checksums(raw: bytes, start_bytes: int) -> bytes:
    """The linked image with the two checksums at the end of its start part (struct firmware_image), and its check word."""
    rest = struct.pack("<I", zlib.crc32(raw[start_bytes:-4]))
    start = raw[: start_bytes - 8] + rest
    return finalize_image(start + struct.pack("<I", zlib.crc32(start)) + raw[start_bytes:])


def pack(image: bytes, start_bytes: int, where: dict[int, str], rows: list[tuple[Firmware, dict[str, int]]]) -> bytes:
    """The list and the tables for this image as firmware_table.h describes them, with a footer of their own, so that the whole
    file still passes the check in image_format.py."""
    symbols = [s for s in dict.fromkeys(where.values()) if any(differences[s] for _, differences in rows)]
    number = {s: i for i, s in enumerate(symbols)}
    list_of_places = [place // 4 << NAME_BITS | number[s] for place, s in where.items() if s in number]
    tables = [struct.pack(f"<{len(symbols)}I", *(differences[s] & 0xFFFFFFFF for s in symbols)) for _, differences in rows]
    body = b"".join(ROW.pack(version_word(f.firmware), version_word(f.boot_loader), int(f.numbers["FIRMWARE_SUM"], 16),
                             f.program_crc32, f.loader_crc32, zlib.crc32(table)) for (f, _), table in zip(rows, tables))
    body += struct.pack(f"<{len(list_of_places)}I", *list_of_places)
    size = HEAD.size + len(body) + sum(map(len, tables))
    if not 0 < len(rows) <= MOST_ROWS or size > MOST_BYTES or len(symbols) > 1 << NAME_BITS or len(image) > 4 << 32 - NAME_BITS:
        raise ValueError("too many or too large tables")
    if len({(f.numbers["FIRMWARE_SUM"], f.program_crc32, f.loader_crc32) for f, _ in rows}) != len(rows):
        raise ValueError("two tables for the same firmware and boot loader")
    # The checksum of the list counts its own field as 0, so the header is made twice.
    image_crc32, = struct.unpack_from("<I", image, start_bytes - 4)
    head = lambda crc: HEAD.pack(MAGIC, FORMAT, len(rows), len(list_of_places), len(symbols), size, crc, image_crc32)
    block = b"".join([head(zlib.crc32(head(0) + body)), body, *tables])
    block += bytes(-(len(block) + 8) % 32) + struct.pack("<2I", FOOTER_MAGIC, PLACEHOLDER)
    return finalize_image(block)


# --- checks

def check_hooks(hooks: list[dict], values: dict[str, int], capacity: dict[str, int]) -> str | None:
    """Why the hooks of this build do not fit on this firmware, or None. feature_contract.generate checks the same for 2.2.1."""
    end, tables, pages = 0, set(), {}
    for va, length, page in sorted((values[canon_names.named(int(h["va"], 16)).symbol], h["length"], int(h["va"], 16) & ~4095) for h in hooks):
        there = values.get(code_symbol(page, 4096))
        if there != va & ~4095 or (va & 4095) + length > 4096 or va < end:
            return f"the jump at {va:#x} lies in another page than on {HOME}, or over the end of it, or over another jump"
        if pages.setdefault(there, page) != page:
            return f"two pages of {HOME} with a jump are one page there, {there:#x}"
        if length == 4 and va & 3:
            return f"the word of data at {va:#x} is not at a multiple of 4 there"
        if length != 4 and va & 2 and length < 10:  # its address has to stand at a multiple of 4, so 2 bytes go before it
            return f"the jump at {va:#x} needs 10 bytes there"
        end = va + length
        tables.add(va >> 20)
    return "the jumps need more page tables there" if hooks and len(tables) > capacity["tables"] else None


def check_sizes(values: dict[str, int], home: dict[str, int], used: list[str]) -> str | None:
    """Why a table of Canon's does not fit into the memory that the image has for it, or has no such dialog, or None."""
    for name in SIZES:
        symbol = canon_names.NAMES[name].symbol
        if symbol in used and values[symbol] > home[symbol]:
            return f"{name} is {values[symbol]} there, and R Mod has memory for {home[symbol]}, as on {HOME}"
    count = canon_names.NAMES["DIALOG_COUNT"].symbol
    for name in DIALOGS:
        symbol = canon_names.NAMES[name].symbol
        if symbol in used and not 1 <= values[symbol] <= values.get(count, home[count]):
            return f"{name} is {values[symbol]} there, and Canon has no dialog with this number"
    return None


def check_numbers(commands: list[dict], out: Path, manifest: dict, hooks: list[dict],
                  piece_offsets: tuple[int, ...] = ()) -> None:
    """Stops at a number that can be an address of Canon and has no name: on another firmware it would be wrong, and nobody
    would see it. Names are no numbers here, because the image is compiled with them."""
    allowed = NO_ADDRESS | {n.number for n in canon_names.NAMES.values() if n.kind == "fixed"}
    unknown: dict[int, str] = {}

    def look(value: int, where: str, more=()) -> None:
        """Remembers a value that could be an address and has no name."""
        if (value in ROM or value in LOADER_RAM or FIRST_RAM <= value < manifest["user_start"]) and value not in allowed and value not in more:
            unknown.setdefault(value, where)

    def walk(value) -> None:
        """All numbers in firmware.json, at any depth."""
        if type(value) is int:
            look(value, "firmware.json", {n.number for n in canon_names.NAMES.values() if n.kind != "bytes"})
        elif isinstance(value, (dict, list)):
            for v in value.values() if isinstance(value, dict) else value:
                walk(v)

    walk({k: v for k, v in manifest.items() if k not in ("rom_base", "dump_bytes", "signature_words")})
    for hook in hooks:
        if not canon_names.named(int(hook["va"], 16)):
            unknown.setdefault(int(hook["va"], 16), "hook " + hook["destination"])
    sources = [(path.read_text(), path) for path in sorted(out.glob("*.inc"))]  # .include is done by the assembler
    for argv in (c["argv"] for c in commands if "-c" in c["argv"]):
        i, o = argv.index("-c"), argv.index("-o")
        proc = subprocess.run([*argv[:i], "-E", *argv[i + 1 : o], *argv[o + 2 :]], capture_output=True, text=True, cwd=out)
        if proc.returncode or not any(line.strip() and line[0] != "#" for line in proc.stdout.splitlines()):
            raise RuntimeError("no source to check: " + " ".join(map(str, argv)) + "\n" + proc.stderr)
        text = proc.stdout
        if "assembler-with-cpp" in argv or str(argv[o - 1]).endswith(".S"):
            text = re.sub(r"@.*", "", text)  # remarks
        sources.append((text, Path()))
    for text, where in sources:
        lines = text.splitlines()
        if where == out / "startup-facts.inc" and piece_offsets:
            # The last rows describe the pieces. Only their second word is a distance in our image, checked against the link.
            for i, offset in enumerate(piece_offsets, -len(piece_offsets)):
                source, to, words = lines[i].split(", ")
                if to != hex(offset):
                    raise ValueError("the place for a piece of Canon's ROM differs from the linked image")
                lines[i] = f"{source}, {words}"
        for line in lines:
            if marker := re.match(r'# \d+ "(.*?)"', line):
                where = Path(marker[1].replace("\\\\", "/"))
                continue
            if where.suffix == ".inc" and out in where.parents and MADE_LINES.match(line):
                continue
            made = where.name in CALCULATED or (where.name in MADE_SAMPLES and out in where.parents)
            for token in re.findall(r"(?<![\w.])(?:0[xX][0-9a-fA-F]+|\d{4,})(?=[uUlL]*\b)", line):
                value = int(token, 16) if token[:2].lower() == "0x" else int(token)
                if not made or value >= LOADER_RAM.start:
                    look(value, where.name)
    if unknown:
        raise ValueError(f"numbers without a name in {canon_names.TABLE.name}: "
                         + ", ".join(f"{v:#x} ({w})" for v, w in sorted(unknown.items())))


def attach(run, out: Path, objects: list[Path], script: str, raw: bytes, symbols: dict, choice: Choice, manifest: dict,
           hooks: list[dict], capacity: dict[str, int]) -> bytes:
    """The finished image with the tables of the chosen firmwares behind it. raw: the linked image for 2.2.1; script: handoff.ld
    before its numbers are put in; run: the builder's own call of a tool."""
    start_bytes = symbols["_resident_load_offset"]
    image = with_checksums(raw, start_bytes)
    for name in ("firmware_start", "start_message"):
        if symbols[name] - symbols["_start"] not in range(start_bytes):
            raise ValueError(f"{name} outside the start part")
    home = choice.home_numbers()

    def link(name: str, text: str, values: dict[str, int], *more: str) -> Path:
        """Links the same objects again, with these numbers."""
        (out / f"{name}.ld").write_text(text)
        names = write_numbers(out / f"{name}-names.ld", values)
        run("ld", "--no-undefined", "--no-warn-rwx-segments", *more, "-T", out / f"{name}.ld", "-o", out / name, *objects, names)
        return out / name

    # Where the numbers stand: linked once more with the linker's list, which the finished image does not keep.
    where = places(run("readelf", "-rW", link("places.elf", link_script(script, manifest), home, "--emit-relocs")), symbols, home)
    used = list(dict.fromkeys(where.values()))
    folder = out / "firmware"
    folder.mkdir()
    rows = []
    for f in list(choice.chosen):
        values = {**numbers(f.numbers, f.code), **choice.more_numbers(f.code, f.title)}
        values.update(choice.part_numbers(f, values, used))
        missing = sorted(s for s in used if s not in values)
        why = in_words(missing) if missing else check_sizes(values, home, used) or check_hooks(hooks, values, capacity)
        if why:
            choice.leave_out(f.firmware, why)
            continue
        # R Mod's resident part can lie elsewhere there. The same limits as on 2.2.1 have to hold at the new place.
        moved = values[RESIDENT_BASE] - home[RESIDENT_BASE]
        there = {**manifest, **{key: int(f.numbers[name], 16) for key, name in IN_FIRMWARE_JSON.items()}}
        validate_layout({n: v + moved if symbols["_resident_start"] <= v <= symbols["_reserved_end"] else v
                         for n, v in symbols.items()}, manifest=there)
        # The proof: the image for this firmware is linked directly and must be the same, byte for byte, as what the camera will make
        # with the table. A place that was missed, or changed by mistake, stops the build here.
        differences = {s: values[s] - home[s] for s in used}
        linked = link(f"firmware/{f.firmware}-{f.boot_loader}.elf", link_script(script, there), values)
        run("objcopy", "-O", "binary", linked, linked.with_suffix(".bin"))
        if linked.with_suffix(".bin").read_bytes() != add(raw, where, differences):
            raise ValueError(f"{f.title}: the tables do not give the image that the linker makes for it")
        rows.append((f, differences))
    rows = [(f, d) for f, d in rows if f in choice.chosen]
    if not rows:  # its start code looks for tables
        raise ValueError(f"these options work on firmware {HOME} only: build with {FLAG} {HOME}. " + "; ".join(
            f"{firmware}: {why}" for firmware, why in choice.left_out.items()))
    data = image + pack(image, start_bytes, where, rows)
    if len(data) > MESSAGE_MEMORY:
        raise ValueError("the file reaches into the memory of the start message")
    return data


def main(argv: list[str] | None = None) -> int:
    """The command line."""
    ap = argparse.ArgumentParser(description="Writes the texts and the checksum of files in config/firmware, config/boot_loader and "
                                             "config/camera again, and checks all of them.")
    ap.add_argument("files", nargs="*", type=Path, metavar="FILE",
                    help="a file that was made or changed on purpose; without one all files get new texts, and a damaged one stops the tool")
    ap.add_argument("--rom", type=Path, help="a dump of the firmware of the one FILE: the checksums of its regions are made from it, and "
                                             "Canon's bytes at each hook are compared. The dump is only read")
    ap.add_argument("--check", action="store_true", help="only compare, write nothing")
    args = ap.parse_args(argv)
    if args.rom and len(args.files) != 1:
        ap.error("--rom needs one FILE, the one of the firmware in the dump")
    # Without FILE, a number that somebody changed by mistake must not get a new checksum, so the old one has to fit.
    read = _whole if args.check or not args.files else _load
    every = files()
    for path in args.files:
        if path.resolve() not in [p.resolve() for p in every]:
            raise ValueError(f"{path}: not in {FOLDERS}, or still with the field {STATUS}, so it cannot be checked together with the others")
    new = {path.resolve(): read(path) for path in args.files or every}
    if args.rom:
        path, = new
        _complete(path, new[path], _kind(new[path]))
        new[path] = from_rom(path, new[path], args.rom.read_bytes())
    # Everything is checked before the first file is written, so a mistake in one of them leaves all as they are.
    cameras = sorted({p.parent.name for p in every if p.parent != CAMERA_DIR})
    found = [f for camera in cameras for f in known(camera, new)]
    for path in sorted({*(p for p in every if p.parent == CAMERA_DIR), *(CAMERA_DIR / f"{camera}.json" for camera in cameras)}):
        _model(path, new)  # a build needs the file of its camera, so it must not be missing either
    texts = {path: file_text(data) for path, data in new.items()}
    for path, text in texts.items():
        if not args.check:
            write_file(path, new[path])
        elif path.read_text(encoding="utf-8") != text:
            print(f"{path.name} is NOT up to date: run python3 tools/firmware_tables.py")
            return 1
    for f in found:
        print(f"{f.title}: {len(f.numbers)} numbers, {len(f.code)} compared parts of Canon's code")
    return 0


if __name__ == "__main__":
    sys.exit(main())
