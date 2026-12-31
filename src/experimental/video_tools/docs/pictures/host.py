# SPDX-License-Identifier: GPL-2.0-or-later
"""C files compiled for this computer, and where the video tools have theirs."""
import ctypes as C
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
MODULE = HERE.parents[1]  # src/experimental/video_tools
VIDEO_SRC = MODULE / "src"  # its C files, and the folders of their headers: the one place that says where they are
VIDEO_INCLUDES = (HERE, VIDEO_SRC, MODULE / "inc")
_CC = MODULE.parent / "xpan" / "tools"
if str(_CC) not in sys.path:
    sys.path.insert(0, str(_CC))
from host_cc import find_host_cc  # noqa: E402


def compiled(name, files, options=(), done={}, folder=tempfile.TemporaryDirectory(prefix="r5-guide-")):
    """These C files as a library, compiled at the first call. -ffp-contract=off: the same results with each compiler and processor."""
    if name not in done:
        out = Path(folder.name) / f"{name}.so"
        subprocess.run([find_host_cc(), "-shared", "-fPIC", "-std=c11", "-O2", "-ffp-contract=off", "-Wall", "-Wextra", "-Werror",
                        *(f"-D{option}" for option in options), *(f"-I{include}" for include in VIDEO_INCLUDES), *map(str, files), "-o", str(out)], check=True)
        done[name] = C.CDLL(str(out))
    return done[name]


def frame():
    """frame.c: stills, tone curves, counting, and files."""
    library = compiled("frame", [HERE / "frame.c"])
    library.curve_at.restype = C.c_double
    library.curve_at.argtypes = C.c_uint32, C.c_double
    return library
