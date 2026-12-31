#!/usr/bin/env python3
"""The names of Canon's addresses (config/canon_names.tsv) for the C and assembler sources and for the files that a build makes.

A source never holds the number itself. It includes src/r5_221/canon_names.h and writes CANON_FIO_OPEN. What that is depends on the build:
  one firmware        the number of firmware 2.2.1, as if it stood there; compiler and assembler can use it as before
  several firmwares   (with -DCANON_LINKED) a symbol, canon_fio_open, whose value only the linker knows, so that the compiled code is the
                      same for every firmware and the linker's list says where each number stands (tools/firmware_tables.py)
A name of the kind "fixed" is the same on every firmware and stays a number in both.

Run as a script after a change of the table: writes src/r5_221/canon_names.h again, or compares it (--check)."""
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / "config" / "canon_names.tsv"
HEADER = ROOT / "src" / "r5_221" / "canon_names.h"
INPUTS = (TABLE, HEADER, Path(__file__).resolve())
HOME = "2.2.1"  # the firmware that R Mod is written and tested with
KINDS = ("fixed", "number", "ram", "place", "code", "text", "bytes")
NUMBER = re.compile(r"0x[0-9A-F]{8}")


@dataclass(frozen=True)
class Name:
    """One line of the table."""
    name: str
    kind: str
    home: str  # the number on firmware 2.2.1, as the table has it
    what: str

    @property
    def symbol(self) -> str:
        """The name that the linker knows it by."""
        return "canon_" + self.name.lower()

    @property
    def number(self) -> int:
        """The number on 2.2.1. Not for the kind bytes, which is a row of bytes."""
        return int(self.home, 16)

    def check(self, text: str, where: str) -> None:
        """What the sources rely on, on every firmware."""
        where = f"{where}: {self.name}"
        if self.kind == "bytes":
            if not re.fullmatch(r"(?:[0-9a-f]{4})+", text) or len(text) != len(self.home):
                raise ValueError(f"{where}: no bytes, or another count than on {HOME}")
            return
        if not NUMBER.fullmatch(text):
            raise ValueError(f"{where}: write the number as 0x and 8 capital hex digits")
        value = int(text, 16)
        if self.kind == "fixed" and text != self.home:
            raise ValueError(f"{where}: another number than on {HOME}, so it cannot be of the kind fixed")
        if self.kind == "code" and not value & 1 or self.kind == "place" and value & 1:
            raise ValueError(f"{where}: the Thumb bit belongs to code, and only to code")
        if self.kind == "ram" and value & 3:
            raise ValueError(f"{where}: no whole word")


def load(path: Path = TABLE) -> dict[str, Name]:
    """The table as names. Refuses two names for one number, or the builder could not tell which one a number of 2.2.1 means."""
    lines = [line.split("\t") for line in path.read_text(encoding="utf-8").splitlines() if line and line[0] != "#"]
    names: dict[str, Name] = {}
    numbers: dict[int, str] = {}
    if lines[0] != ["name", "kind", HOME, "what it is"]:
        raise ValueError(f"{path.name}: other columns")
    for line in lines[1:]:
        if len(line) != 4 or not re.fullmatch(r"[A-Z][A-Z0-9_]*", line[0]) or line[0] in names or line[1] not in KINDS or not line[3]:
            raise ValueError(f"{path.name}: {line[0]}: name twice or badly written, unknown kind, or a column missing")
        name = Name(*line)
        name.check(name.home, path.name)
        if name.kind != "bytes" and numbers.setdefault(name.number, name.name) != name.name:
            raise ValueError(f"{path.name}: {name.name} and {numbers[name.number]} are the same number")
        names[name.name] = name
    return names


NAMES = load()
_BY_NUMBER = {n.number: n for n in NAMES.values() if n.kind != "bytes"}


def named(value: int) -> Name | None:
    """The name of this number of 2.2.1, or None."""
    return _BY_NUMBER.get(value)


def spelled(value: int) -> str:
    """How a C file that the build makes writes this number of 2.2.1: by name if it has one."""
    name = named(value)
    return f"CANON_{name.name}" if name else f"{value:#x}u"


def with_numbers(source: str) -> str:
    """A source with the numbers of 2.2.1 in place of the names, for a test or tool that reads a number out of it."""
    number = lambda m: f"{NAMES[m[1] or m[3]].number + int(m[2] or 0):#x}u" if (m[1] or m[3]) in NAMES else m[0]
    return re.sub(r"\(CANON_([A-Z0-9_]+) \+ (\d+)\)|\bCANON_([A-Z0-9_]+)\b", number, source)


def equate(symbol: str, value: int, linked: bool) -> str:
    """The same for a line of firmware.inc, which the assembler reads without the header."""
    name = named(value)
    return f".equ {symbol}, {name.symbol if linked and name and name.kind != 'fixed' else hex(value)}\n"


def header(names: dict[str, Name] = NAMES) -> str:
    """The text of canon_names.h: every name twice, as a number and as a symbol for the linker."""
    linked = [n for n in names.values() if n.kind not in ("fixed", "bytes")]
    lines = [
        "/* Canon's addresses and numbers by name. Written by tools/canon_names.py from config/canon_names.tsv: change them there. */",
        "#ifndef R5_CANON_NAMES_H",
        "#define R5_CANON_NAMES_H",
        "#ifdef __ASSEMBLER__",
        "#define CANON_FIXED(number) number /* the same on every firmware */",
        "#else",
        "#define CANON_FIXED(number) number##u",
        "#endif",
        "#ifndef CANON_LINKED /* an image for one firmware: the numbers of EOS R5 firmware 2.2.1 */",
        "#define CANON_NUMBER(symbol, number) CANON_FIXED(number)",
        "#define CANON_ASSERT(condition, text) _Static_assert(condition, text)",
        "#elif defined(__ASSEMBLER__) /* an image for several firmwares: the linker knows the numbers */",
        "#define CANON_NUMBER(symbol, number) symbol",
        "#else",
        "#define CANON_NUMBER(symbol, number) ((unsigned)symbol)",
        "#define CANON_ASSERT(condition, text) _Static_assert(1, text) /* the build for one firmware has compared it */",
        "/* The compiler may believe only what is true of Canon's memory: it changes, and only words are aligned. */",
        *(f"extern unsigned char {n.symbol}[]" + (" __attribute__((aligned(4)));" if n.kind == "ram" else ";") for n in linked),
        "/* The build compiles this with -mlong-calls, because Canon's functions are far away. Ours are near. */",
        "#pragma no_long_calls",
        "#endif",
        "",
    ]
    for n in names.values():
        if n.kind != "bytes":
            value = f"CANON_FIXED({n.home})" if n.kind == "fixed" else f"CANON_NUMBER({n.symbol}, {n.home})"
            lines.append(f"#define CANON_{n.name} {value} /* {n.what} */")
    return "\n".join([*lines, "#endif", ""])


def check_header() -> None:
    """Stops a build when a number was changed, or damaged, in one of the two files."""
    if HEADER.read_text(encoding="utf-8") != header():
        raise ValueError(f"{HEADER.name} does not fit {TABLE.name}: take both from the repository again, or run tools/canon_names.py "
                         "after a change that you made on purpose")


def main(argv: list[str] | None = None) -> int:
    """The command line."""
    ap = argparse.ArgumentParser(description="Write src/r5_221/canon_names.h from config/canon_names.tsv.")
    ap.add_argument("--check", action="store_true", help="only compare, write nothing")
    if not ap.parse_args(argv).check:
        HEADER.write_text(header(), encoding="utf-8", newline="\n")
        return 0
    check_header()
    return 0


if __name__ == "__main__":
    sys.exit(main())
