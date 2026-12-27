#!/usr/bin/env python3
"""Builds without a ROM dump (every profile).

The dump is used for two things: pieces of Canon's ROM that the image holds (the 4 KiB startup block, which it runs from a
changed copy; for the XPan crop also rows of the framing table and the structure around the menu symbol), and the check that
Canon's code is what R Mod expects. Without a dump the camera does both by itself at every start
(src/r5_221/startup_copy.c): it compares the same regions with the checksums in config/region_checksums.json, and
starts Canon's own firmware when one differs. Only then it copies the pieces from its own ROM into their empty places in the
loaded image. The image then holds no copy of anything from Canon's ROM.

Run as a script by whoever changes a code region or its text. It writes config/region_checksums.json complete, so nobody edits that
file by hand: name and purpose of a region come from the two target contracts in config, the names of Canon's functions in it from
config/canon_names.tsv, its checksum from a dump (--rom).
Without --rom the checksums stay as they are. --check writes nothing and says whether the file is up to date."""
from __future__ import annotations

import argparse
import json
import re
import struct
import sys
from pathlib import Path
from typing import NamedTuple

TOOLS_DIR = Path(__file__).resolve().parent
ROOT = TOOLS_DIR.parent
sys.path[:0] = [str(p) for p in (TOOLS_DIR, ROOT / "src" / "experimental" / "xpan" / "tools") if str(p) not in sys.path]

import canon_names
from contracts import (
    MANIFEST, TARGET_CONTRACT, XPAN_TARGET_CONTRACT, admit_xpan_rom_with_provenance, patch_startup,
)
from feature_contract import checksum, load_hooks
import frame_row_profile
import menu_vector
from playback_mask_profile import ROUTE_WORDS
from input_files import read_regular_file

CHECKSUMS_PATH = ROOT / "config" / "region_checksums.json"
SOURCES = tuple(ROOT / "src" / "r5_221" / n for n in ("startup_copy.h", "startup_copy.c"))
INPUTS = (*SOURCES, CHECKSUMS_PATH, Path(__file__).resolve())
IDENTITY = "0" * 64  # stands in the log for the SHA-256 of the dump
DEFINE = ".equ FW_STARTUP_FROM_CAMERA, 1\n"
EXTRAS = ("record_indicator", "screenshot", "shutter_count", "markers", "false_color", "false_color_key", "scopes", "video_menu",
          "quick_row", "scopes_fast_modes", "cie_diagram", "crop_ratio")  # the last one comes with the XPan crop only, the video tools without it
CROP_RESOURCES = ("framing_table", "menu_vector_resource")  # single regions of the XPan contract, compared with the crop
HOOK_FILES = ("record-indicator-hooks.json", "screenshot-hooks.json", "shutter-label-hooks.json", "markers-hooks.json", "scopes-hooks.json",
              "quick-row-hooks.json")
# The lists of the contracts: which build compares one, and why. The texts go into config/region_checksums.json.
GROUPS = {
    "code_fingerprints": (
        "every image", "Canon's functions that R Mod calls in every image, and the startup block that it runs from a changed copy."),
    "boot_tables": (
        "every extras or XPan image: page tables", "Such an image makes a copy of the table by which the processor finds memory, and "
        "exchanges single pages of Canon's code in it. So the entries have to be the expected ones."),
    "extra_code_fingerprints": (
        "every extras or XPan image: code", "Pages that R Mod's hooks and calls depend on, and three single functions that the hooks call. The list of pages was made for the XPan crop. An "
        "extras image has no crop, but compares the whole list, because the extras call Canon's functions in many of these pages too. "
        "The three instructions that the playback of an XPan photo relies on (route_words in playback-mask-hooks.json) lie in "
        "page E0711000 of this list."),
    "record_indicator_code_fingerprints": ("record sounds", "What --record-indicator and --record-stop-indicator need."),
    "screenshot_code_fingerprints": ("screenshot", "What --screenshot needs."),
    "shutter_count_code_fingerprints": (
        "shutter count", "What --shutter-count needs. It asks Canon's firmware for the counters and shows them in place of two menu "
        "texts."),
    "markers_code_fingerprints": (
        "markers", "What --marker-lines and --marker-frame need. They add lines to the layer on which Canon draws the AF frames."),
    "false_color_code_fingerprints": (
        "false color", "What --false-color needs. It gives the display's level unit, which paints the zebra, six more ranges."),
    "false_color_key_code_fingerprints": (
        "false color key", "What --false-color-key needs. It shows six fields with words as a dialog of Canon's window system."),
    "scopes_code_fingerprints": (
        "scopes", "What --scopes needs. It opens Canon's waveform unit with the live view and shows its diagram."),
    "video_menu_code_fingerprints": (
        "video menu", "What --video-menu needs. Canon's own code draws and runs R Mod's page in the Setup menu."),
    "quick_row_code_fingerprints": (
        "quick row", "What --quick-row needs. Its hook sees each finger on the rear screen before Canon does."),
    "scopes_fast_modes_code_fingerprints": (
        "diagrams in 8K MP4 and 4K 100p/120p", "What --scopes-fast-modes needs. It counts single small live pictures with units of the camera that are free then."),
    "cie_diagram_code_fingerprints": (
        "CIE diagram", "What --cie-diagram and --playback-scopes need. Canon's copy unit brings the picture to them, line by line."),
    "crop_resources": (
        "XPan crop: table and symbol", "Two pieces of Canon's data that the XPan crop works with. The image has empty places for "
        "what it needs of them, and the camera copies that from its own ROM after all regions were equal."),
    "crop_ratio_code_fingerprints": ("crop ratio", "What --crop-ratio needs, with the XPan crop."),
}
ABOUT = (
    "What this is for: R Mod calls Canon's functions by their addresses and changes a few of them. That is safe only where Canon's code is "
    "the one that R Mod was written for. This file lists the regions of Canon's code that have to be right, and a checksum of each.",
    "When it is used: an image that is built without a ROM dump holds these numbers, and the camera compares them at each start, before "
    "R Mod changes anything (src/r5_221/startup_copy.c). With a dump the build itself compares the same regions, by SHA-256.",
    "When a region differs: nothing of R Mod runs, and the image attempts a normal start of Canon's firmware.",
    "Groups: an image compares the groups of its options. A region that several groups need stands in the first one only; 'also' says "
    "what the others need it for.",
    "name: one such as screenshot_page_e07e4000 gives the option that needs the region, and its address. The xpan_page regions are "
    "from the list of the XPan crop, which every extras image compares too.",
    "address, bytes: where the region lies in Canon's ROM, and its length. The checksum is over the whole 32-bit words that hold it.",
    "checksum: begin with 0; for each word rotate the value right by one bit, then XOR the word. So a region of one word is its own "
    "checksum. This always finds a change inside one single word. Changes in several words can cancel each other out, so "
    "not every damage is found. It is no protection against somebody who changes the code on purpose.",
    "holds: which names of config/canon_names.tsv, the addresses that R Mod's sources use, lie in the region.",
    "0x00000000 and 0xFFFFFFFF are real results: in the page tables each entry stands 16 times, and such a pattern cancels out.",
    "This file is written by tools/no_dump.py, do not edit it. The texts are the 'purpose' of each region in "
    "config/target_contract.json and config/xpan_target_contract.json. After a change there: python3 tools/no_dump.py, for a new "
    "region with --rom YOUR_DUMP. "
    "To see whether the file is up to date: python3 tools/no_dump.py --check, with --rom YOUR_DUMP also whether the checksums are right.",
)


def lists(
    contract: dict = TARGET_CONTRACT, xpan_contract: dict | None = None, extras: tuple[str, ...] = (), crop: bool = False
) -> dict[str, list[dict]]:
    """The lists of regions that this build compares, by their names in the contracts. crop: with the XPan crop."""
    if xpan_contract is None:
        return {"code_fingerprints": contract["code_fingerprints"]}
    if "crop_ratio" in extras and not crop:
        raise ValueError("the crop ratio needs the XPan crop")
    names = ("boot_tables", "extra_code_fingerprints", *(name + "_code_fingerprints" for name in extras if name != "crop_ratio"))
    return {
        "code_fingerprints": contract["code_fingerprints"], **{name: xpan_contract[name] for name in names},
        **({"crop_resources": [xpan_contract[name] for name in CROP_RESOURCES]} if crop else {}),
        **({"crop_ratio_code_fingerprints": xpan_contract["crop_ratio_code_fingerprints"]} if "crop_ratio" in extras else {}),
    }


def groups(extras: tuple[str, ...] | None = None, crop: bool = False) -> list[str]:
    """The names of these lists in config/region_checksums.json. None: an image without extras."""
    found = lists() if extras is None else lists(xpan_contract=XPAN_TARGET_CONTRACT, extras=extras, crop=crop)
    return [GROUPS[name][0] for name in found]


def all_hooks() -> list[dict]:
    """Every hook that an image without the crop can have."""
    return load_hooks(optional_extensions=HOOK_FILES, crop=False)[1]


def regions(
    contract: dict = TARGET_CONTRACT, xpan_contract: dict | None = None, extras: tuple[str, ...] = (), crop: bool = False
) -> list[dict]:
    """The regions that the admission of a dump verifies for this build, in its order."""
    out: dict[tuple[int, int], dict] = {}
    for entry in (e for entries in lists(contract, xpan_contract, extras, crop).values() for e in entries):
        out.setdefault(key(entry), entry)  # an extra may name a page that another list has too
    return list(out.values())


def key(entry: dict) -> tuple[int, int]:
    """What tells a region from the others: two of them can begin at the same address."""
    return entry["address"], entry["bytes"]


def whole_words(entry: dict) -> tuple[int, int]:
    """First address and number of the 32-bit words that hold a region."""
    start = entry["address"] & ~3
    return start, (entry["address"] + entry["bytes"] + 3 - start) // 4


def once(pairs: list) -> dict:
    """For JSON and for lists of names: a dict would keep the last of two values without a word."""
    if len(dict(pairs)) != len(pairs):
        raise ValueError("a name stands there twice")
    return dict(pairs)


def word(text: str, what: str) -> int:
    """A number as the files have it. Only one way to write it is allowed, so that a changed digit is seen in a comparison."""
    if type(text) is not str or not re.fullmatch(r"0x[0-9A-F]{8}", text):
        raise ValueError(f"{what}: {text}: write the number as 0x and 8 capital hex digits")
    return int(text, 16)


def load_checksums(path: Path | None = None) -> dict[tuple[int, int], int]:
    """The checksum of each region, by address and length."""
    path = path or CHECKSUMS_PATH
    rows = [r for group in json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=once)["groups"] for r in group["regions"]]
    checksums = [((word(r["address"], r["name"]), r["bytes"]), word(r["checksum"], r["name"])) for r in rows]
    if len(dict(checksums)) != len(rows):
        raise ValueError(f"{path.name}: a region stands there twice")
    return dict(checksums)


def described(contracts: tuple[dict, dict] = (TARGET_CONTRACT, XPAN_TARGET_CONTRACT)) -> dict[str, dict[tuple[int, int], dict]]:
    """Every region with its texts, each one once: group, region, and what the file says about it."""
    out: dict[str, dict[tuple[int, int], dict]] = {}
    first: dict[tuple[int, int], dict] = {}
    names: set[str] = set()
    for name, entries in lists(*contracts, EXTRAS, True).items():
        group = out[GROUPS[name][0]] = {}
        for entry in entries:
            if not entry.get("purpose", "").strip():
                raise ValueError(f"{entry['name']} in {name}: no purpose. Say in config what this region is and why R Mod compares it")
            if key(entry) in first:
                first[key(entry)].setdefault("also", {})[GROUPS[name][0]] = entry["purpose"]
                continue
            if entry["name"] in names:
                raise ValueError(f"{entry['name']}: two regions with this name")
            names.add(entry["name"])
            group[key(entry)] = first[key(entry)] = {"name": entry["name"], "purpose": entry["purpose"]}
            if names_in := [n.name for n in canon_names.NAMES.values() if n.kind in ("fixed", "place", "code", "text")
                            and entry["address"] <= n.number < entry["address"] + entry["bytes"]]:
                first[key(entry)]["holds"] = names_in
    return out


def readable(value, indent: str = "") -> str:
    """JSON with a line of its own for each region, and for each number of a firmware's file."""
    if not isinstance(value, (dict, list)) or not value or "checksum" in value or "number" in value:
        return json.dumps(value, ensure_ascii=False)
    inner = indent + "  "
    if isinstance(value, dict):
        rows, ends = [f"{json.dumps(k)}: {readable(v, inner)}" for k, v in value.items()], "{}"
    else:
        rows, ends = [readable(v, inner) for v in value], "[]"
    return ends[0] + "\n" + ",\n".join(inner + row for row in rows) + "\n" + indent + ends[1]


def checksums_file(checksums: dict[tuple[int, int], int], contracts: tuple[dict, dict] = (TARGET_CONTRACT, XPAN_TARGET_CONTRACT)) -> str:
    """The text of config/region_checksums.json."""
    why = dict(GROUPS.values())
    groups = []
    for group, found in described(contracts).items():
        rows = []
        for (address, size), texts in found.items():
            if (address, size) not in checksums:
                raise ValueError(f"no checksum for {texts['name']}; run tools/no_dump.py with --rom YOUR_DUMP")
            rows.append({"name": texts["name"], "address": f"0x{address:08X}", "bytes": size,
                         "checksum": f"0x{checksums[address, size]:08X}", **texts})
        groups.append({"needed_by": group, "why": why[group], "regions": rows})
    return readable({"schema_version": 2, "target": contracts[0]["target"], "about": list(ABOUT), "groups": groups}) + "\n"


def page_checksums(checksums: dict[tuple[int, int], int]) -> dict[int, int]:
    """Those of whole 4 KiB pages, by address."""
    return {address: value for (address, size), value in checksums.items() if size == 4096}


def stand_in(manifest: dict = MANIFEST) -> bytes:
    """A startup block without Canon's code: zeros, and at each branch the instruction that firmware.json names."""
    block = bytearray(manifest["startup_bytes"])
    for p in manifest["patches"]:
        block[p["offset"] : p["offset"] + 4] = bytes.fromhex(p["expected"])
    return bytes(block)


def admission(contract: dict, entries: list[dict]) -> dict:
    """What build.json says in place of the admission of a dump."""
    return {
        "target": contract["target"], "admission_mode": "checked by the camera at each start", "bytes": None,
        "sha256": None, "word_sum": None, "camera_checked_regions": len(entries),
    }


class Piece(NamedTuple):
    """Bytes of Canon's ROM that the camera copies into an empty place of the image: from address, to address, length."""
    rom: int
    to: int
    size: int


def pieces_inside(pieces: list[Piece], entries: list[dict]) -> list[dict]:
    """The compared region for each piece. Prefer the startup page to the signature window that contains it."""
    sources = []
    for piece in pieces:
        if piece.rom % 4 or piece.to % 4 or piece.size % 4 or piece.size <= 0:
            raise ValueError(f"a piece at {piece.rom:#x} is not made of whole words")
        found = [e for e in entries if e["address"] <= piece.rom and piece.rom + piece.size <= e["address"] + e["bytes"]]
        if not found:
            raise ValueError(f"the piece at {piece.rom:#x} lies in no region that the camera compares")
        sources.append(min(found, key=lambda e: e["bytes"]))
    return sources


def facts(
    entries: list[dict], checksums: dict[tuple[int, int], int], startup: bytes, manifest: dict = MANIFEST,
    pieces: list[Piece] = (), startup_address: int = 0, linked: bool = False, more: int = 0,
) -> str:
    """startup-facts.inc, the table that startup_from_camera reads; startup is the patched stand-in.

    pieces are counted from startup_address, where the startup block is linked.
    linked: by name what differs on another firmware (tools/firmware_tables.py).
    more: so many pages more to compare, which only some firmwares have."""
    import firmware_tables  # it needs this module too

    base = manifest["rom_base"]
    sources = pieces_inside(list(pieces), entries)
    rows = [(len(entries) + more, len(manifest["patches"]), manifest["main_start"] - base, len(pieces))]
    for entry in entries:
        if key(entry) not in checksums:
            raise ValueError(f"no checksum for {entry['name']}; run tools/no_dump.py with a dump")
        start, words = whole_words(entry)
        if linked:
            place, checksum = (firmware_tables.code_symbol(*key(entry), what) for what in ("code", "sum"))
            rows.append((f"{place} - {base:#x}", words, checksum))
        else:
            rows.append((start - base, words, checksums[key(entry)]))
    for n in range(more):
        rows.append((f"{firmware_tables.more_symbol(n)} - {base:#x}", 1024, firmware_tables.more_symbol(n, "sum")))
    for p in manifest["patches"]:
        off = p["offset"]
        expected = firmware_tables.named_bytes(p["expected"]) if linked else None
        rows.append((off, *(expected or struct.unpack("<I", bytes.fromhex(p["expected"]))), *struct.unpack("<I", startup[off : off + 4])))
    for piece, region in zip(pieces, sources, strict=True):
        source = piece.rom - base
        if linked:
            offset = piece.rom - whole_words(region)[0]
            source = f"{firmware_tables.code_symbol(*key(region))} - {base:#x} + {offset:#x}"
        rows.append((source, (piece.to - startup_address) & 0xFFFFFFFF, piece.size // 4))
    return "".join(".word " + ", ".join(v if isinstance(v, str) else hex(v) for v in row) + "\n" for row in rows)


def check_linked(symbols: dict, manifest: dict = MANIFEST) -> None:
    """The copy has to run from the loaded file, because nothing else is in memory yet."""
    base = manifest["autoexec_base"]
    if not base <= symbols["startup_from_camera"] < base + symbols["_resident_load_offset"]:
        raise ValueError("startup_from_camera outside the start part")


def filled_equals_dump(rom: bytes, manifest: dict = MANIFEST) -> None:
    """R Mod's own part of the framing rows and of the menu symbol, with the camera's pieces copied in, has to be what a build
    with this dump makes. A build without a dump relies on it."""
    base = manifest["rom_base"]

    def filled(own: bytes, pieces: list[tuple[int, int, int]]) -> bytes:
        out = bytearray(own)
        for address, offset, size in pieces:
            if any(out[offset : offset + size]):
                raise ValueError("a place for Canon's bytes is not empty")
            out[offset : offset + size] = rom[address - base : address - base + size]
        return bytes(out)

    rows = frame_row_profile.build_profile_from_rom(rom, rom_sha256=IDENTITY)
    own_rows = frame_row_profile.case_bytes(frame_row_profile.build_profile_without_rom(identity=IDENTITY))
    if filled(own_rows, frame_row_profile.camera_pieces()) != frame_row_profile.case_bytes(rows):
        raise ValueError("the framing rows of a build without a dump would differ from those of this dump")
    vector, _facts, _proof = menu_vector.build_from_rom(rom)
    if filled(menu_vector.build_without_rom()[0], menu_vector.camera_pieces()) != vector:
        raise ValueError("the menu symbol of a build without a dump would differ from that of this dump")


def from_rom(rom: bytes, manifest: dict = MANIFEST) -> dict[tuple[int, int], int]:
    """The checksums of every region, from a dump that passes the admission of an XPan build with all extras."""
    admit_xpan_rom_with_provenance(rom, **{name: True for name in EXTRAS})
    for role, address, raw in ROUTE_WORDS:  # as admit_xpan_rom does: they are compared as a part of their page
        offset = address - manifest["rom_base"]
        if rom[offset : offset + len(raw) // 2].hex() != raw:
            raise ValueError(f"playback fit route word {role} at {hex(address)} differs from its pin")
    filled_equals_dump(rom, manifest)
    out = {}
    for entry in regions(TARGET_CONTRACT, XPAN_TARGET_CONTRACT, EXTRAS, True):
        start, words = whole_words(entry)
        offset = start - manifest["rom_base"]
        out[key(entry)] = checksum(rom[offset : offset + 4 * words])
    return out


def main(argv: list[str] | None = None) -> int:
    """The command line."""
    ap = argparse.ArgumentParser(description="Write config/region_checksums.json again, or compare it.")
    ap.add_argument("--rom", type=Path, help="your 64 MiB Canon EOS R5 2.2.1 ROM dump; without it the checksums stay as they are")
    ap.add_argument("--check", action="store_true", help="only compare, write nothing")
    args = ap.parse_args(argv)
    if args.rom:
        found = from_rom(read_regular_file(args.rom.resolve(strict=True), exact_bytes=MANIFEST["dump_bytes"]))
    else:
        found = load_checksums()
    text = checksums_file(found)
    if args.check:
        known = load_checksums()
        wrong = [texts["name"] for group in described().values() for region, texts in group.items() if known.get(region) != found[region]]
        same = text == CHECKSUMS_PATH.read_text(encoding="utf-8")
        print(f"{CHECKSUMS_PATH.name} is " + ("up to date" if same else "NOT up to date")
              + (f"; wrong checksum: {', '.join(wrong)}" if wrong else "")
              + ("" if args.rom else ". The checksums were not compared, that needs --rom"))
        return 0 if same else 1
    CHECKSUMS_PATH.write_text(text, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())