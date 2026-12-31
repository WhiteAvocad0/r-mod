#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""How much of each file of the video tools the unit tests have run, measured by gcov.

    python3 src/experimental/video_tools/tests/coverage.py BUILD_FOLDER

Prints a table, also into the summary of a GitHub job, and ends with 1 when a file is below its goal. A C file that no test program compiles
counts as not tested at all, so a new file cannot be forgotten.

The same file is compiled several times, with the options of different images. A line, a function or a way out of a condition counts as run when
one of these programs has run it. gcov does not name the condition: when a line has another condition in another image, with as many ways out, their
ways count as the same.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

SOURCES = Path(__file__).resolve().parents[1] / "src"  # the C files
GOALS = {"functions": 100.0, "lines": 100.0, "branches": 90.0}


class Count:
    """What one source file has, and what of it was run: a set of keys and the part of it that ran."""

    def __init__(self):
        self.all = {kind: set() for kind in GOALS}
        self.run = {kind: set() for kind in GOALS}

    def add(self, kind, key, count):
        self.all[kind].add(key)
        if count:
            self.run[kind].add(key)

    def percent(self, kind):
        return 100.0 * len(self.run[kind]) / len(self.all[kind]) if self.all[kind] else 100.0

    def missing_lines(self):
        return sorted(self.all["lines"] - self.run["lines"])

    def missing_branches(self):
        return sorted({key[0] for key in self.all["branches"] - self.run["branches"]})


def gcov(build):
    """The reports of gcov for all C objects of the build folder."""
    tool = os.environ.get("GCOV", "gcov")
    build = Path(build).resolve()
    # Only the programs that CMakeLists.txt has now: an old build folder can still hold the counts of others
    targets = [Path(line) for line in (build / "CMakeFiles" / "TargetDirectories.txt").read_text(encoding="utf-8").splitlines() if line]
    for notes in sorted(notes for target in targets for notes in target.rglob("*.c.gcno")):
        data = notes.with_suffix(".gcda")
        out = subprocess.run([tool, "--json-format", "--stdout", "--branch-probabilities", str(data if data.exists() else notes)],
                             check=True, capture_output=True, text=True, cwd=build).stdout
        for line in out.splitlines():
            if line.strip():
                yield json.loads(line)


def collect(reports, sources):
    """Adds up the reports: {file name: Count} for the files in this folder."""
    counts = {}
    for report in reports:
        for entry in report["files"]:
            path = Path(report.get("current_working_directory", "."), entry["file"]).resolve()
            if path.parent != sources:
                continue
            count = counts.setdefault(path.name, Count())
            for function in entry["functions"]:
                count.add("functions", (function["name"], function["start_line"]), function["execution_count"])  # a name can stand in #if and #else
            for line in entry["lines"]:
                count.add("lines", line["line_number"], line["count"])
                ways = line["branches"]
                for n, way in enumerate(ways):  # with other options a line can have another number of ways
                    count.add("branches", (line["line_number"], len(ways), n), way["count"])
    return counts


def table(counts, files):
    """The table in Markdown, the lowest branches first, and the list of what is below its goal."""
    faults = [f"{name}: no test program compiles it" for name in files if name not in counts]
    rows = ["| File | Functions | Lines | Branches |", "| --- | --: | --: | --: |"]
    for name, count in sorted(counts.items(), key=lambda item: (item[1].percent("branches"), item[1].percent("lines"), item[0])):
        cells = [f"{count.percent(kind):.1f} % ({len(count.run[kind])}/{len(count.all[kind])})" for kind in GOALS]
        rows.append(f"| `{name}` | {' | '.join(cells)} |")
        below = [f"{kind} {count.percent(kind):.1f} % of {goal:.0f} %" for kind, goal in GOALS.items() if count.percent(kind) < goal]
        if below:
            faults.append(f"{name}: {', '.join(below)}. Lines not run: {count.missing_lines()}; with a way not taken: {count.missing_branches()}")
    return rows, faults


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("build", type=Path, help="the build folder, after the tests have run")
    parser.add_argument("--sources", type=Path, default=SOURCES, help=argparse.SUPPRESS)
    parser.add_argument("--missing", action="store_true", help="name also the lines with a way not taken in files that have reached their goal")
    args = parser.parse_args(argv)
    sources = args.sources.resolve()
    files = sorted(path.name for path in sources.glob("*") if path.suffix in (".c", ".inc"))  # none before the first tool
    counts = collect(gcov(args.build), sources)
    rows, faults = table(counts, files)
    text = ["### Coverage of the video tools", "", *rows, ""]
    text += ["Below the goal:", "", *(f"- {fault}" for fault in faults)] if faults else ["Every file has reached its goal."]
    print("\n".join(text))
    if args.missing:
        for name, count in sorted(counts.items()):
            print(f"{name}: ways not taken in lines {count.missing_branches()}")
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as out:
            out.write("\n".join(text) + "\n")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
