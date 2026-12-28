#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""What clang-tidy finds in the C files of the video tools and in their tests. It only informs: findings are no error.

    cmake -S src/experimental/video_tools/tests -B BUILD_FOLDER
    python3 src/experimental/video_tools/tests/tidy.py BUILD_FOLDER [--since COMMIT] [FILE ...]

Prints the findings and how often each check found something, also into the summary of a GitHub job. FILE is the name of a file, such as scopes.c;
without one all are read. With --since only what changed after that commit is read, and the files that include it: that is how GitHub does it, where all
files take a quarter of an hour. Nothing has to be built before, only the first command is needed: from it come the options that each file is compiled with.

Each C file is read twice, as the tests compile it for a PC and as the build compiles it for the camera, because the parts under
#ifdef OBSERVER_FIRMWARE are in no test. What is checked stands in ../.clang-tidy for the C files and in .clang-tidy here for the tests.

Ends with 0, also with findings, and with 1 only when clang-tidy could not read a file, because then something is missing in the list.
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys

TESTS = Path(__file__).resolve().parent
VIDEO_TOOLS = TESTS.parent
ROOT = VIDEO_TOOLS.parents[2]
XPAN = ROOT / "src" / "experimental" / "xpan"
# As xpan_build.py compiles for the camera, without what only GCC knows and what changes nothing for a reader of the code
CAMERA = ["--target=arm-none-eabi", "-mcpu=cortex-a9", "-mthumb", "-std=c11", "-Os", "-ffreestanding", "-fno-builtin", "-fno-common",
          "-DOBSERVER_FIRMWARE", "-DOBS_FIRMWARE", "-DR5_CROP_ONLY=1", "-DR5_XPAN_CROP_OFF=1"]
WARNINGS = ["-Wall", "-Wextra"]
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
FINDING = re.compile(r"^(?P<file>.+?):(?P<line>\d+):(?P<column>\d+): (?:warning|error): (?P<text>.*) \[(?P<check>[^\[\]]+)\]$")


def camera_headers(folder):
    """The header that the build makes from config/firmware.json, for the files that write to Canon's log."""
    sys.path.insert(0, str(ROOT / "tools"))
    from build import observer_source_header

    observer = json.loads((ROOT / "config" / "firmware.json").read_text(encoding="utf-8"))["observer"]
    (folder / "observer-source.h").write_text(observer_source_header(observer, "0" * 16), encoding="utf-8")


def options(command, folder):
    """(defines, the other options that clang-tidy needs) of a command that CMake wrote down."""
    defines, others = [], []
    words = iter(shlex.split(command))
    for word in words:
        if word.startswith("-D"):
            defines.append(word)
        elif word.startswith(("-I", "-std=")):
            others.append(word)
        elif word == "-isystem":
            others += [word, next(words)]
        elif word == "-include":
            header = Path(next(words))  # a copy, because clang would take GCC's compiled one that lies beside it
            copy = folder / header.name
            copy.write_text(header.read_text(encoding="utf-8"), encoding="utf-8")
            others += [word, str(copy)]
    return defines, others


def units(build, folder):
    """What is read: {(file, options)}, each once, although many programs compile the same file."""
    found = {}
    for entry in json.loads((build / "compile_commands.json").read_text(encoding="utf-8")):
        file = Path(entry["directory"], entry["file"]).resolve()
        if not file.is_relative_to(VIDEO_TOOLS):
            continue
        defines, others = options(entry["command"], folder)
        same = VIDEO_TOOLS / "src" / file.name  # a file in access/ only includes the one of the same name
        if file.suffix == ".c" and same.is_file():  # no image has the others, which are helpers of the tests
            file = same
            includes = [f"-I{path}" for path in (folder, XPAN / "resident", ROOT / "src" / "r5_221", XPAN, VIDEO_TOOLS / "src", VIDEO_TOOLS / "inc")]
            found[file, (*CAMERA, *WARNINGS, *defines, *includes)] = None
        found[file, (*WARNINGS, *defines, *others)] = None
    return list(found)


def touched(since):
    """The files that can have other findings than at that commit: the changed ones and each one that includes them. None: all of them."""
    names = subprocess.run(["git", "diff", "--name-only", "--no-renames", since], cwd=ROOT, check=True, capture_output=True, text=True).stdout
    found = {(ROOT / name).resolve() for name in names.splitlines()}
    if any(path.is_relative_to(VIDEO_TOOLS) and path.name in (".clang-tidy", "tidy.py", "CMakeLists.txt") for path in found):
        return None  # the rules, or how every file is read
    included = {}
    for file in VIDEO_TOOLS.rglob("*"):
        if file.suffix not in (".c", ".cpp", ".h", ".inc"):
            continue
        # The rules of the tests say nothing about a file outside tests/, so a test need not be read again for one
        test = file.is_relative_to(TESTS) and file.suffix != ".c"
        places = [file.parent, TESTS]
        if not test:
            places += [VIDEO_TOOLS / "src", VIDEO_TOOLS / "inc", XPAN / "resident", ROOT / "src" / "r5_221", XPAN]
        words = INCLUDE.findall(file.read_text(encoding="utf-8"))
        included[file.resolve()] = {(place / word).resolve() for word in words for place in places}
    more = found
    while more:
        more = {file for file, headers in included.items() if file not in found and headers & more}
        found = found | more
    return found


def read(tool, unit):
    """(findings, why the file could not be read or None) of one file with one set of options."""
    file, words = unit
    home = VIDEO_TOOLS if file.suffix == ".c" else TESTS  # whose rules count, and only for the files in it
    run = subprocess.run([tool, "--quiet", f"--config-file={home / '.clang-tidy'}", str(file), "--", *words], capture_output=True, text=True, errors="replace")
    findings, fault = {}, None
    for hit in filter(None, map(FINDING.match, run.stdout.splitlines())):
        path = Path(hit["file"]).resolve()
        check = hit["check"].split(",")[0]  # the others are further names of the same check
        if check == "clang-diagnostic-error":
            fault = fault or f"{path.name}:{hit['line']}: {hit['text']}"
        elif path.is_relative_to(home):
            findings[path.relative_to(VIDEO_TOOLS).as_posix(), int(hit["line"]), int(hit["column"]), check] = hit["text"]
    if run.returncode and not fault:
        fault = (run.stderr.strip() or run.stdout.strip() or f"clang-tidy ended with {run.returncode}").splitlines()[-1]
    return findings, fault and f"{file.name}{' for the camera' if CAMERA[0] in words else ''}: {fault}"


def report(findings, faults, version, part=""):
    """The text in Markdown: counts, list, and what could not be read. "part" says what was read when it was not everything."""
    counts = Counter((check, "Tests" if file.startswith("tests/") else "C files") for file, _, _, check in findings)
    text = ["### clang-tidy of the video tools", "", f"{len(findings)} findings, for information only ({version}).{part}", ""]
    if findings:
        text += ["| Check | C files | Tests |", "| --- | --: | --: |"]
        checks = Counter(check for *_, check in findings)
        often = sorted(checks, key=lambda check: (-checks[check], check))
        text += [f"| {check} | {counts[check, 'C files']} | {counts[check, 'Tests']} |" for check in often]
        text += ["", "| Check | File | Line | Text |", "| --- | --- | --: | --- |"]
        rows = [(check, file, line, words) for (file, line, _, check), words in findings.items()]
        text += [f"| {check} | {file} | {line} | {words.replace('|', chr(92) + '|')} |" for check, file, line, words in sorted(rows)]
    if faults:
        text += [*([""] if findings else []), "Not read, so findings can be missing:", "", *(f"- {fault}" for fault in sorted(set(faults)))]
    return text


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("build", type=Path, help="the build folder of the tests, made by cmake")
    parser.add_argument("files", nargs="*", metavar="FILE", help="read only the files with these names")
    parser.add_argument("--since", metavar="COMMIT", help="read only what changed after this commit, and the files that include it")
    parser.add_argument("--jobs", type=int, default=2, help="how many files are read at the same time (default 2)")
    parser.add_argument("--tool", default="clang-tidy", help="the clang-tidy to use, for example clang-tidy-18")
    args = parser.parse_intermixed_args(argv)
    folder = args.build.resolve() / "tidy"
    folder.mkdir(parents=True, exist_ok=True)
    camera_headers(folder)
    if not shutil.which(args.tool):
        parser.error(f"{args.tool} is not installed (on Ubuntu the package clang-tidy)")
    work = [unit for unit in units(args.build.resolve(), folder) if not args.files or unit[0].name in args.files]
    if not work:
        parser.error("no such file in the tests")
    part = ""
    if args.since:
        every, changed = len({file for file, _ in work}), touched(args.since)
        if changed is not None:
            work = [unit for unit in work if unit[0] in changed]
            part = f" Read: {len({file for file, _ in work})} of {every} files, those that changed after {args.since[:7]} and those that include them."
    said = subprocess.run([args.tool, "--version"], check=True, capture_output=True, text=True).stdout
    version = re.search(r"version \S+", said)
    findings, faults, times = {}, [], Counter()
    with ThreadPoolExecutor(args.jobs) as pool:
        for found, fault in pool.map(lambda unit: read(args.tool, unit), work):
            findings.update(found)
            times.update(found.keys())
            faults += [fault] if fault else []
    # What only some images use is not unused: such a finding counts when it is there with each set of options
    sets = Counter(file.relative_to(VIDEO_TOOLS).as_posix() for file, _ in work)
    findings = {key: text for key, text in findings.items() if "unused" not in key[3] or times[key] >= sets[key[0]]}
    text = report(findings, faults, version[0] if version else "unknown version", part)
    print("\n".join(text))
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as out:
            out.write("\n".join(text) + "\n")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
