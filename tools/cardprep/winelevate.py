"""Start the elevated card helper (winraw.py) for one operation and collect its result.

The app is never elevated. For each raw step it writes a request file into a new
private folder, creates the empty result file next to it, and asks Windows to start
``<helper command> FOLDER SHA256`` elevated (ShellExecuteExW, verb ``runas``): that is
the UAC prompt. Declining it raises Cancelled before anything was started.

Why a file and a hash: no handle or pipe can be inherited across the UAC prompt, and
the request (up to four sectors) is too long to rely on as a command line. The hash of
the request's exact bytes is on the command line instead. Windows fixes the command
line when it creates the elevated process, so a program that replaces the request file
afterwards only makes the helper refuse (``request_tampered``). The result is read
through the handle this process opened when it created the file, and must name the
same request hash and nonce, so a stale or foreign result is not mistaken for this one.

This does not, and cannot, protect against a program already running as the same
person: it could change the app itself. The helper's own rules (see winraw.py) are
what bound an elevated run, whatever asks for it. **Untested on real Windows.**
"""
from __future__ import annotations

import json
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import tempfile
from typing import Callable, Sequence

from . import winraw
from .rawio import Cancelled, DeviceError

ERROR_CANCELLED = 1223  # "The operation was canceled by the user": the UAC prompt was declined
READ_TIMEOUT = 300
WRITE_TIMEOUT = winraw.CHKDSK_TIMEOUT + 300  # the write is followed by chkdsk in the same run


class NotStarted(DeviceError):
    """Windows did not start the helper at all, so nothing ran."""


def launch_elevated(argv: Sequence[str], timeout: float) -> int:
    """Run ``argv`` elevated, wait for it, and return its exit status (Windows only).

    Raises Cancelled when the person declines the UAC prompt, NotStarted when Windows could not
    start it, and DeviceError when it started but its end was not seen."""
    import ctypes
    from ctypes import wintypes

    class SHELLEXECUTEINFOW(ctypes.Structure):
        _fields_ = [("cbSize", wintypes.DWORD), ("fMask", wintypes.ULONG), ("hwnd", wintypes.HWND),
                    ("lpVerb", wintypes.LPCWSTR), ("lpFile", wintypes.LPCWSTR), ("lpParameters", wintypes.LPCWSTR),
                    ("lpDirectory", wintypes.LPCWSTR), ("nShow", ctypes.c_int), ("hInstApp", wintypes.HINSTANCE),
                    ("lpIDList", ctypes.c_void_p), ("lpClass", wintypes.LPCWSTR), ("hkeyClass", wintypes.HKEY),
                    ("dwHotKey", wintypes.DWORD), ("hIconOrMonitor", wintypes.HANDLE),
                    ("hProcess", wintypes.HANDLE)]

    shell32 = ctypes.WinDLL("shell32", use_last_error=True)
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    ole32 = ctypes.WinDLL("ole32")
    shell32.ShellExecuteExW.argtypes = [ctypes.POINTER(SHELLEXECUTEINFOW)]
    shell32.ShellExecuteExW.restype = wintypes.BOOL
    kernel32.WaitForSingleObject.argtypes = [wintypes.HANDLE, wintypes.DWORD]
    kernel32.WaitForSingleObject.restype = wintypes.DWORD
    kernel32.GetExitCodeProcess.argtypes = [wintypes.HANDLE, ctypes.POINTER(wintypes.DWORD)]
    kernel32.GetExitCodeProcess.restype = wintypes.BOOL
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    ole32.CoInitializeEx.argtypes = [ctypes.c_void_p, wintypes.DWORD]
    ole32.CoInitializeEx.restype = ctypes.c_long

    info = SHELLEXECUTEINFOW()
    info.cbSize = ctypes.sizeof(info)
    info.fMask = 0x40 | 0x100 | 0x400  # NOCLOSEPROCESS, NOASYNC, FLAG_NO_UI
    info.lpVerb = "runas"
    info.lpFile = argv[0]
    info.lpParameters = subprocess.list2cmdline(list(argv[1:]))
    info.lpDirectory = os.path.dirname(os.path.abspath(argv[0])) or None
    info.nShow = 0  # SW_HIDE: no console window for python.exe from a checkout
    initialized = ole32.CoInitializeEx(None, 0x2 | 0x4) >= 0  # apartment threaded, no OLE1 DDE
    try:
        if not shell32.ShellExecuteExW(ctypes.byref(info)):
            error = ctypes.get_last_error()
            if error == ERROR_CANCELLED:
                raise Cancelled("The Windows permission prompt was declined.")
            raise NotStarted(f"Windows could not start the card helper: {ctypes.FormatError(error).strip()}")
    finally:
        if initialized:
            ole32.CoUninitialize()
    process = info.hProcess
    if not process:
        raise DeviceError("Windows started the card helper without a process to wait for.")
    try:
        if kernel32.WaitForSingleObject(process, int(timeout * 1000)) != 0:
            raise DeviceError(f"The card helper did not finish within {int(timeout)} s.")
        code = wintypes.DWORD(0)
        if not kernel32.GetExitCodeProcess(process, ctypes.byref(code)):
            raise DeviceError("The card helper's exit status could not be read.")
        return code.value
    finally:
        kernel32.CloseHandle(process)


def run_helper(request: dict, *, command: Sequence[str], launch: Callable[[Sequence[str], float], int] | None = None,
               timeout: float = READ_TIMEOUT, temp_root: str | None = None) -> dict:
    """One elevated operation. Returns the helper's result for exactly this request.

    Raises Cancelled (UAC declined: nothing ran) or DeviceError (no trustworthy result)."""
    launch = launch_elevated if launch is None else launch
    request = {**request, "format": winraw.FORMAT, "version": winraw.VERSION, "nonce": secrets.token_hex(16)}
    data = winraw.encode_request(request)
    digest = winraw.sha256(data)
    folder = Path(tempfile.mkdtemp(prefix="r-mod-card-", dir=temp_root))
    result_fd = None
    try:
        with open(folder / winraw.REQUEST_FILE, "xb") as f:
            f.write(data)
        result_fd = os.open(folder / winraw.RESULT_FILE,
                            os.O_CREAT | os.O_EXCL | os.O_RDWR | getattr(os, "O_BINARY", 0), 0o600)
        status = launch([*command, str(folder), digest], timeout)
        os.lseek(result_fd, 0, os.SEEK_SET)
        raw = b""
        while len(raw) <= winraw.MAX_RESULT_BYTES:
            piece = os.read(result_fd, 65536)
            if not piece:
                break
            raw += piece
        try:
            result = json.loads(raw) if raw and len(raw) <= winraw.MAX_RESULT_BYTES else None
        except ValueError:
            result = None
        if status != 0 or not isinstance(result, dict):
            raise DeviceError(f"The card helper ended without a result (exit status {status}).")
        if result.get("format") != winraw.FORMAT or result.get("version") != winraw.VERSION \
                or result.get("request_sha256") != digest:
            raise DeviceError("The card helper's result does not belong to this request.")
        if result.get("code") not in ("request_tampered", "bad_request") and result.get("nonce") != request["nonce"]:
            raise DeviceError("The card helper's result does not belong to this request.")
        return result
    finally:
        if result_fd is not None:
            os.close(result_fd)
        shutil.rmtree(folder, ignore_errors=True)
