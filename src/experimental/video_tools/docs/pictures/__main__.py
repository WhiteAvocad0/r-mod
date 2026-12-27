# SPDX-License-Identifier: GPL-2.0-or-later
"""Draws the pictures of the guide to the video tools (user-guide.md) into the folder images beside it.

    python3 src/experimental/video_tools/docs/pictures                  all of them, after a change of a menu row, a button or a limit
    python3 src/experimental/video_tools/docs/pictures gain waveform    only these

Scenes and light: scenes.py and frame.c. Rows, buttons, lines, places and limits come from the C files of the video tools, compiled for this computer
(camera.py). It needs Python and a C compiler, nothing else. A picture that shows the same as its file is not written again. More: README.md.
"""
import argparse
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import canvas  # noqa: E402
import pictures  # noqa: E402

IMAGES = HERE.parent / "images"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="pictures", description="Draws the pictures of the guide to the video tools.")
    parser.add_argument("names", nargs="*", help="only these pictures, without .png or .jpg")
    parser.add_argument("--output", type=Path, default=IMAGES, help="folder for the pictures")
    args = parser.parse_args(argv)
    args.output.mkdir(parents=True, exist_ok=True)
    drawn = {}
    for name, picture in pictures.draw_all(args.names):
        kind, data = canvas.encode(picture)
        path = args.output / (name + kind)
        drawn[path.name] = len(data)
        if path.is_file() and canvas.content(path.read_bytes()) == canvas.content(data):
            print(f"{path.name}: as before")
            continue
        path.write_bytes(data)
        print(f"{path.name}: {len(data)} bytes")
    for path in () if args.names else sorted(args.output.iterdir()):
        if path.name not in drawn:
            print(f"{path.name}: no such picture any more, delete the file")
    return 0


if __name__ == "__main__":
    sys.exit(main())
