"""The elevated Windows helper: raw access to one SD card, for one operation, then exit.

Windows needs administrator rights to read or write a disk's sectors. The app itself
never runs elevated: for each step it starts this helper through UAC (winelevate.py),
and the helper does exactly one of three things, described by a small request file:

- ``read``    the MBR and the partition's first 24 sectors;
- ``write``   the planned boot sectors, with rawio's rules and preconditions, then a
              read-only ``chkdsk`` of the volume;
- ``verify``  the read-only ``chkdsk`` alone.

The request cannot be swapped after the person approved the prompt: its SHA-256 is on
the helper's command line, which is fixed when the elevated process is created, and
the helper refuses a request file with any other hash. The helper also trusts no
request: whatever it is asked, it

- opens only ``\\\\.\\PhysicalDriveN`` and re-identifies it with its own queries (disk
  number, 512-byte sectors, size, SD or MMC bus, removable media, not the disk
  Windows runs from, and for a write the same vendor, product and serial as the read);
- requires the volume to be the one partition at the requested offset on that disk;
- locks the volume (FSCTL_LOCK_VOLUME; refused if anything has it open), dismounts it
  (FSCTL_DISMOUNT_VOLUME) and holds the lock for all I/O;
- writes only whole sectors 0, 11, 12 and 23 of the partition, only if the MBR, the
  whole boot area and the target sectors still hash to the planning read, and only a
  change confined to the boot-marker bytes that leaves a boot area that validates
  (layout.check_marker_only_change);
- never writes the MBR, never formats and never creates a file: its result goes into
  the empty file the app made, which must be a regular, single-link, empty file.

Win32 is reached through the small ``Win32Api`` layer (ctypes only), so everything
else here runs, and is tested, on any system. **Untested on real Windows.**
"""
from __future__ import annotations

from contextlib import contextmanager
import errno
import hashlib
import hmac
import json
import os
import re
import stat
import struct
import subprocess
import time

from . import layout, rawio
from .rawio import AREA_BYTES, DeviceError, SECTOR

FORMAT = "r-mod-card-helper"
VERSION = 1
REQUEST_FILE, RESULT_FILE = "request.json", "result.json"
MAX_REQUEST_BYTES = 64 * 1024
MAX_RESULT_BYTES = 256 * 1024
OPS = ("read", "write", "verify")

SD_MIN_BYTES = 2 * 1000**3
SD_MAX_BYTES = 2 * 1024**4
VOLUME_RE = re.compile(r"\\\\\?\\Volume\{[0-9a-fA-F]{8}-(?:[0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}\}")
SHA_RE = re.compile(r"[0-9a-f]{64}")
NONCE_RE = re.compile(r"[0-9a-f]{32}")

# winioctl.h
IOCTL_DISK_GET_DRIVE_GEOMETRY_EX = 0x000700A0
IOCTL_DISK_IS_WRITABLE = 0x00070024
IOCTL_STORAGE_QUERY_PROPERTY = 0x002D1400
IOCTL_STORAGE_GET_DEVICE_NUMBER = 0x002D1080
IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS = 0x00560000
FSCTL_LOCK_VOLUME = 0x00090018
FSCTL_UNLOCK_VOLUME = 0x0009001C
FSCTL_DISMOUNT_VOLUME = 0x00090020
FILE_DEVICE_DISK = 0x07
BUS_TYPES = {1: "SCSI", 2: "ATAPI", 3: "ATA", 4: "1394", 5: "SSA", 6: "Fibre Channel", 7: "USB", 8: "RAID",
             9: "iSCSI", 10: "SAS", 11: "SATA", 12: "SD", 13: "MMC", 14: "Virtual", 15: "File Backed Virtual",
             16: "Storage Spaces", 17: "NVMe", 18: "SCM", 19: "UFS"}
SD_BUS_TYPES = (12, 13)  # BusTypeSd, BusTypeMmc
ERROR_WRITE_PROTECT = 19

LOCK_ATTEMPTS = 10
LOCK_DELAY = 0.5
CHKDSK_TIMEOUT = 1500
DEVICE_KEYS = ("bus_type", "removable", "vendor", "product", "revision", "serial")


class Refused(Exception):
    """The helper will not do this; nothing was written."""

    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def encode_request(request: dict) -> bytes:
    """The exact bytes of a request file; their SHA-256 goes on the helper's command line."""
    return json.dumps(request, sort_keys=True, separators=(",", ":")).encode("ascii")


# -- the Win32 layer -----------------------------------------------------------------


class Win32Api:
    """The only code that calls Windows. Handles are opaque; failures raise OSError."""

    ACCESS = {"query": 0, "read": 0x80000000, "readwrite": 0x80000000 | 0x40000000}

    def __init__(self):
        import ctypes
        from ctypes import wintypes

        self._ctypes, self._wintypes = ctypes, wintypes
        k = self._k = ctypes.WinDLL("kernel32", use_last_error=True)
        handle, dword, void = wintypes.HANDLE, wintypes.DWORD, ctypes.c_void_p
        k.CreateFileW.argtypes = [wintypes.LPCWSTR, dword, dword, void, dword, dword, handle]
        k.CreateFileW.restype = handle
        k.CloseHandle.argtypes = [handle]
        k.CloseHandle.restype = wintypes.BOOL
        k.DeviceIoControl.argtypes = [handle, dword, void, dword, void, dword, ctypes.POINTER(dword), void]
        k.DeviceIoControl.restype = wintypes.BOOL
        k.SetFilePointerEx.argtypes = [handle, ctypes.c_longlong, void, dword]
        k.SetFilePointerEx.restype = wintypes.BOOL
        k.ReadFile.argtypes = [handle, void, dword, ctypes.POINTER(dword), void]
        k.ReadFile.restype = wintypes.BOOL
        k.WriteFile.argtypes = [handle, void, dword, ctypes.POINTER(dword), void]
        k.WriteFile.restype = wintypes.BOOL
        k.FlushFileBuffers.argtypes = [handle]
        k.FlushFileBuffers.restype = wintypes.BOOL
        k.GetWindowsDirectoryW.argtypes = [wintypes.LPWSTR, wintypes.UINT]
        k.GetWindowsDirectoryW.restype = wintypes.UINT
        k.GetSystemDirectoryW.argtypes = [wintypes.LPWSTR, wintypes.UINT]
        k.GetSystemDirectoryW.restype = wintypes.UINT
        self._invalid = ctypes.c_void_p(-1).value

    def _fail(self):
        return self._ctypes.WinError(self._ctypes.get_last_error())

    def open(self, path: str, access: str):
        """``access`` is query (no data access), read or readwrite; always shared, never created."""
        handle = self._k.CreateFileW(path, self.ACCESS[access], 0x1 | 0x2, None, 3, 0, None)  # OPEN_EXISTING
        if handle is None or handle == self._invalid:
            raise self._fail()
        return handle

    def close(self, handle) -> None:
        self._k.CloseHandle(handle)

    def ioctl(self, handle, code: int, data: bytes = b"", out_size: int = 0) -> bytes:
        ctypes = self._ctypes
        out = ctypes.create_string_buffer(out_size) if out_size else None
        inp = ctypes.create_string_buffer(data, len(data)) if data else None
        returned = self._wintypes.DWORD(0)
        if not self._k.DeviceIoControl(handle, code, inp, len(data), out, out_size, ctypes.byref(returned), None):
            raise self._fail()
        return out.raw[:returned.value] if out is not None else b""

    def _seek(self, handle, offset: int) -> None:
        if not self._k.SetFilePointerEx(handle, offset, None, 0):  # FILE_BEGIN
            raise self._fail()

    def read(self, handle, offset: int, length: int) -> bytes:
        ctypes = self._ctypes
        self._seek(handle, offset)
        buf = ctypes.create_string_buffer(length)
        done = self._wintypes.DWORD(0)
        if not self._k.ReadFile(handle, buf, length, ctypes.byref(done), None):
            raise self._fail()
        return buf.raw[:done.value]

    def write(self, handle, offset: int, data: bytes) -> int:
        ctypes = self._ctypes
        self._seek(handle, offset)
        buf = ctypes.create_string_buffer(data, len(data))
        done = self._wintypes.DWORD(0)
        if not self._k.WriteFile(handle, buf, len(data), ctypes.byref(done), None):
            raise self._fail()
        return done.value

    def flush(self, handle) -> None:
        if not self._k.FlushFileBuffers(handle):
            raise self._fail()

    def _directory(self, function) -> str:
        buf = self._ctypes.create_unicode_buffer(260)
        size = function(buf, 260)
        if not 0 < size < 260:
            raise OSError(errno.ENOENT, "Windows did not name its own folder.")
        return buf.value

    def system_volume(self) -> str:
        """The volume Windows runs from, e.g. ``\\\\.\\C:``."""
        drive = os.path.splitdrive(self._directory(self._k.GetWindowsDirectoryW))[0]
        if not re.fullmatch(r"[A-Za-z]:", drive):
            raise OSError(errno.ENOENT, "The Windows folder is not on a lettered drive.")
        return "\\\\.\\" + drive

    def run_chkdsk(self, volume: str, timeout: float) -> tuple[int, str]:
        """Read-only: chkdsk.exe from the system folder with the volume as its only argument."""
        exe = os.path.join(self._directory(self._k.GetSystemDirectoryW), "chkdsk.exe")
        try:
            proc = subprocess.run([exe, volume], stdin=subprocess.DEVNULL, capture_output=True, timeout=timeout,
                                  creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        except subprocess.TimeoutExpired as exc:
            raise OSError(errno.ETIMEDOUT, f"chkdsk did not finish within {int(timeout)} s.") from exc
        try:
            text = (proc.stdout + proc.stderr).decode("oem", errors="replace")
        except LookupError:
            text = (proc.stdout + proc.stderr).decode("utf-8", errors="replace")
        return proc.returncode, text

    def sleep(self, seconds: float) -> None:
        time.sleep(seconds)


# -- what Windows answers (pure parsing) ------------------------------------------------


def parse_geometry(data: bytes) -> tuple[int, int]:
    """(bytes per logical sector, disk size) from DISK_GEOMETRY_EX."""
    if len(data) < 32:
        raise ValueError("DISK_GEOMETRY_EX is too short.")
    _cylinders, _media, _tracks, _sectors, sector_bytes, disk_bytes = struct.unpack_from("<qIIIIq", data, 0)
    return sector_bytes, disk_bytes


def parse_device_descriptor(data: bytes) -> dict:
    """Removable-media flag, bus type and the device's own strings from STORAGE_DEVICE_DESCRIPTOR."""
    if len(data) < 36:
        raise ValueError("STORAGE_DEVICE_DESCRIPTOR is too short.")
    removable = data[10]
    vendor, product, revision, serial, bus = struct.unpack_from("<IIIII", data, 12)

    def text(offset: int) -> str:
        if not 36 <= offset < len(data):
            return ""
        end = data.find(b"\x00", offset)
        return data[offset:end if end >= 0 else len(data)].decode("ascii", errors="replace").strip()

    return {"bus_type": bus, "removable": removable == 1, "vendor": text(vendor), "product": text(product),
            "revision": text(revision), "serial": text(serial)}


def parse_device_number(data: bytes) -> tuple[int, int]:
    """(device type, device number) from STORAGE_DEVICE_NUMBER."""
    if len(data) < 12:
        raise ValueError("STORAGE_DEVICE_NUMBER is too short.")
    device_type, number, _partition = struct.unpack_from("<III", data, 0)
    return device_type, number


def parse_extents(data: bytes) -> list[tuple[int, int, int]]:
    """(disk number, starting offset, length) of each extent in VOLUME_DISK_EXTENTS."""
    if len(data) < 8:
        raise ValueError("VOLUME_DISK_EXTENTS is too short.")
    count = struct.unpack_from("<I", data, 0)[0]
    if len(data) < 8 + 24 * count:
        raise ValueError("VOLUME_DISK_EXTENTS is cut short.")
    return [struct.unpack_from("<I4xqq", data, 8 + 24 * i) for i in range(count)]


def describe_disk(api, handle) -> dict:
    """The disk as Windows describes the open handle itself."""
    sector_bytes, disk_bytes = parse_geometry(api.ioctl(handle, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, b"", 256))
    device_type, number = parse_device_number(api.ioctl(handle, IOCTL_STORAGE_GET_DEVICE_NUMBER, b"", 12))
    # STORAGE_PROPERTY_QUERY: StorageDeviceProperty, PropertyStandardQuery
    descriptor = parse_device_descriptor(api.ioctl(handle, IOCTL_STORAGE_QUERY_PROPERTY, struct.pack("<III", 0, 0, 0),
                                                   4096))
    return {"device_type": device_type, "number": number, "sector_bytes": sector_bytes, "disk_bytes": disk_bytes,
            **descriptor}


def device_identity(facts: dict) -> dict:
    """What must be the same at the write as at the read."""
    return {key: facts[key] for key in DEVICE_KEYS}


def disk_problem(facts: dict, request: dict) -> str | None:
    """Why this disk is not the requested SD card, or None."""
    if facts["device_type"] != FILE_DEVICE_DISK or facts["number"] != request["disk_number"]:
        return f"Windows opened disk {facts['number']}, not the requested disk {request['disk_number']}."
    if facts["sector_bytes"] != SECTOR:
        return f"Sector size {facts['sector_bytes']} is not 512 bytes."
    if facts["bus_type"] not in SD_BUS_TYPES:
        return (f"The disk is connected over {BUS_TYPES.get(facts['bus_type'], facts['bus_type'])}, "
                "not an SD card slot.")
    if not facts["removable"]:
        return "Windows does not report removable media in this disk."
    if facts["disk_bytes"] != request["disk_bytes"]:
        return (f"The disk holds {facts['disk_bytes']:,} bytes, not the {request['disk_bytes']:,} of the card "
                "that was chosen.")
    return None


def system_disks(api) -> set[int]:
    """The disks under the volume Windows runs from; unknown is refused, not assumed empty."""
    try:
        handle = api.open(api.system_volume(), "query")
        try:
            extents = parse_extents(api.ioctl(handle, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, b"", 8 + 24 * 16))
        finally:
            api.close(handle)
    except (OSError, ValueError) as exc:
        raise Refused("system_unknown", f"Could not tell which disk Windows is running from ({exc}).") from exc
    if not extents:
        raise Refused("system_unknown", "Could not tell which disk Windows is running from.")
    return {disk for disk, _offset, _length in extents}


def open_card(api, request: dict, access: str):
    """Open the requested disk and bind the handle to the request. Raises Refused."""
    number = request["disk_number"]
    if number in system_disks(api):
        raise Refused("system_disk", "This is the disk Windows is running from.")
    try:
        disk = api.open(f"\\\\.\\PhysicalDrive{number}", access)
    except OSError as exc:
        raise Refused("open_failed", f"Windows could not open disk {number} ({exc}).") from exc
    try:
        try:
            facts = describe_disk(api, disk)
        except (OSError, ValueError) as exc:
            raise Refused("identity", f"Windows could not describe disk {number} ({exc}).") from exc
        problem = disk_problem(facts, request)
        if problem:
            raise Refused("identity", problem)
        return disk, facts
    except BaseException:
        api.close(disk)
        raise


def check_volume_extent(api, volume, request: dict) -> None:
    """The volume must be exactly the one partition at the requested place on the requested disk."""
    try:
        extents = parse_extents(api.ioctl(volume, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, b"", 8 + 24 * 4))
    except (OSError, ValueError) as exc:
        raise Refused("volume", f"Windows could not say where the card's volume is ({exc}).") from exc
    if len(extents) != 1:
        raise Refused("volume", f"The volume has {len(extents)} extents; a card's volume has one.")
    disk, offset, length = extents[0]
    if disk != request["disk_number"] or offset != request["partition_offset"] \
            or not 0 < length <= request["partition_bytes"]:
        raise Refused("volume", f"The volume is on disk {disk} at byte {offset:,} ({length:,} bytes), not the "
                                f"chosen card's partition (disk {request['disk_number']} at "
                                f"{request['partition_offset']:,}, {request['partition_bytes']:,} bytes).")


@contextmanager
def locked_card(api, request: dict, access: str):
    """The disk handle, with the card's volume locked and dismounted for as long as the block runs."""
    disk, facts = open_card(api, request, access)
    try:
        try:
            volume = api.open(request["volume"], "readwrite")
        except OSError as exc:
            raise Refused("volume", f"Windows could not open the card's volume ({exc}).") from exc
        try:
            check_volume_extent(api, volume, request)
            problem = None
            for attempt in range(LOCK_ATTEMPTS):
                try:
                    api.ioctl(volume, FSCTL_LOCK_VOLUME)
                    problem = None
                    break
                except OSError as exc:
                    problem = exc
                    if attempt + 1 < LOCK_ATTEMPTS:
                        api.sleep(LOCK_DELAY)
            if problem is not None:
                raise Refused("lock_failed", f"Windows could not lock the card ({problem}). Close any files or "
                                             "windows using the card and try again.")
            try:
                try:
                    api.ioctl(volume, FSCTL_DISMOUNT_VOLUME)
                except OSError as exc:
                    raise Refused("dismount_failed", f"Windows could not dismount the card ({exc}).") from exc
                yield disk, facts
            finally:
                try:
                    api.ioctl(volume, FSCTL_UNLOCK_VOLUME)
                except OSError:
                    pass  # closing the handle releases the lock too
        finally:
            api.close(volume)
    finally:
        api.close(disk)


# -- sector I/O on the disk handle -----------------------------------------------------


def _io(api):
    """(read, write, flush) with rawio's contract: exact lengths, OSError otherwise."""
    def read(handle, offset: int, length: int) -> bytes:
        data = api.read(handle, offset, length)
        if len(data) != length:
            raise OSError(errno.EIO, f"short read at byte {offset}: {len(data)} of {length} bytes")
        return data

    def write(handle, offset: int, data: bytes) -> None:
        count = api.write(handle, offset, data)
        if count != len(data):
            raise OSError(errno.EIO, f"short write at byte {offset}: {count} of {len(data)} bytes")

    return read, write, api.flush


def _check_partition(mbr: bytes, sector0: bytes | None, request: dict) -> None:
    """The card's own MBR (and boot sector) must give the requested partition start and size."""
    try:
        rawio.check_start(mbr, sector0, request["partition_offset"])
    except DeviceError as exc:
        raise Refused("start_mismatch", str(exc)) from exc
    used = [mbr[446 + 16 * i:462 + 16 * i] for i in range(4) if mbr[446 + 16 * i:462 + 16 * i] != bytes(16)]
    size = int.from_bytes(used[0][12:16], "little") * SECTOR
    if size != request["partition_bytes"]:
        raise Refused("start_mismatch", f"The MBR partition holds {size:,} bytes, not the expected "
                                        f"{request['partition_bytes']:,}.")


def _read_boot(api, disk, request: dict, length: int) -> tuple[bytes, bytes]:
    read, _write, _flush = _io(api)
    try:
        mbr = read(disk, 0, SECTOR)
        _check_partition(mbr, None, request)
        area = read(disk, request["partition_offset"], length)
    except OSError as exc:
        raise Refused("read_failed", f"Reading the card failed: {exc}") from exc
    _check_partition(mbr, area[:SECTOR], request)
    return mbr, area


def read_op(api, request: dict) -> dict:
    with locked_card(api, request, "read") as (disk, facts):
        mbr, area = _read_boot(api, disk, request, request["length"])
    return {"ok": True, "mbr_hex": mbr.hex(), "area_hex": area.hex(), "device": device_identity(facts)}


class Progress:
    """What a write has done so far, kept outside the call so a crash can still report it."""

    def __init__(self):
        self.written: list[int] = []
        self.started: list[int] = []


def write_op(api, request: dict, progress: Progress) -> dict:
    ranges = [(offset, length) for offset, length in request["ranges"]]
    after = bytes.fromhex(request["after_hex"])
    start = request["partition_offset"]
    with locked_card(api, request, "readwrite") as (disk, facts):
        if device_identity(facts) != request["expect_device"]:
            raise Refused("identity", "The disk is not the card that was read (its vendor, product or serial "
                                      "number differs).")
        try:
            api.ioctl(disk, IOCTL_DISK_IS_WRITABLE)
        except OSError as exc:  # anything but an explicit write-protect answer is not a verdict
            if getattr(exc, "winerror", None) == ERROR_WRITE_PROTECT:
                raise Refused("write_protected", "The card is write-protected (check its lock switch).") from exc
        mbr, area = _read_boot(api, disk, request, AREA_BYTES)
        if sha256(mbr) == request["expect_mbr_sha256"] and sha256(area) == request["expect_area_sha256"]:
            planned = bytearray(area)
            for index, (offset, length) in enumerate(ranges):
                planned[offset:offset + length] = after[index * SECTOR:(index + 1) * SECTOR]
            try:
                layout.check_marker_only_change(mbr, area, bytes(planned), disk_bytes=request["disk_bytes"])
            except layout.CardPrepError as exc:
                raise Refused("change_not_allowed", str(exc)) from exc
        # Otherwise the card changed since the read: _write_steps refuses it as before_mismatch.
        try:
            result = rawio._write_steps(disk, start, ranges, after, request["expect_sha256"],
                                        request["expect_mbr_sha256"], request["expect_area_sha256"],
                                        progress.written, progress.started, io=_io(api))
        except OSError as exc:
            return {"ok": False, "code": "os_error", "error": str(exc), "written": list(progress.written),
                    "possibly_written": list(progress.started)}
    if result.get("ok") and request["check_volume"]:
        result["volume_check"] = check_volume(api, request["volume"])
    return result


def verify_op(api, request: dict) -> dict:
    disk, _facts = open_card(api, request, "query")
    try:
        try:
            volume = api.open(request["volume"], "query")
        except OSError as exc:
            raise Refused("volume", f"Windows could not open the card's volume ({exc}).") from exc
        try:
            check_volume_extent(api, volume, request)
        finally:
            api.close(volume)
    finally:
        api.close(disk)
    return {"ok": True, "volume_check": check_volume(api, request["volume"])}


# -- the volume check --------------------------------------------------------------------


def _tidy(output: str, keep: int = 14) -> str:
    """chkdsk's last lines, without its carriage-return progress updates."""
    lines = []
    for line in output.replace("\r\n", "\n").split("\n"):
        parts = [p.strip() for p in line.split("\r") if p.strip()]
        if parts:
            lines.append(parts[-1])
    return "\n".join(lines[-keep:])


def check_volume(api, volume: str) -> dict:
    """Run chkdsk without /f (it changes nothing). The exit code is interpreted by chkdsk_verdict."""
    try:
        code, output = api.run_chkdsk(volume, CHKDSK_TIMEOUT)
    except (OSError, ValueError) as exc:
        return {"error": f"chkdsk could not be run: {exc}"}
    return {"exit_code": code, "output": _tidy(output)}


def chkdsk_verdict(check) -> tuple[bool, str]:
    """(passed, text). Only exit code 0 of a completed read-only chkdsk is a pass.

    chkdsk's documented codes: 0 no errors; 1 errors found and fixed (not possible without
    /f); 2 cleanup done, or not done because /f was not given; 3 could not check, or errors
    left unfixed because /f was not given. Its text is localized, so it is shown, not read."""
    if not isinstance(check, dict):
        return False, "The volume check returned no result."
    if "error" in check:
        return False, str(check["error"])
    code, output = check.get("exit_code"), str(check.get("output") or "").strip()
    if isinstance(code, bool) or not isinstance(code, int):
        return False, "The volume check returned no exit code."
    meaning = {0: "chkdsk (read-only) found no problems (exit code 0).",
               1: "chkdsk reported exit code 1 (errors found and fixed), which a read-only check should "
                  "never give; not counted as a pass.",
               2: "chkdsk (read-only) reported exit code 2: the volume needs cleanup it did not do.",
               3: "chkdsk (read-only) reported exit code 3: it could not check the volume, or found errors "
                  "it did not fix."}.get(code, f"chkdsk ended with the unknown exit code {code}; not counted "
                                               "as a pass.")
    return code == 0, meaning + ("\n" + output if output else "")


# -- requests ------------------------------------------------------------------------------


def _is_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


COMMON_KEYS = {"format", "version", "nonce", "op", "disk_number", "disk_bytes", "partition_offset",
               "partition_bytes", "volume"}
OP_KEYS = {"read": {"length"},
           "write": {"ranges", "after_hex", "expect_sha256", "expect_mbr_sha256", "expect_area_sha256",
                     "expect_device", "check_volume"},
           "verify": set()}


def validate_request(request) -> str | None:
    """Why a request is not one this helper accepts, or None. Unknown fields are refused."""
    if not isinstance(request, dict) or request.get("format") != FORMAT or request.get("version") != VERSION:
        return "Not a request for this version of the helper."
    op = request.get("op")
    if op not in OPS:
        return "Unknown operation."
    if set(request) != COMMON_KEYS | OP_KEYS[op]:
        return "The request has missing or unexpected fields."
    if not (isinstance(request["nonce"], str) and NONCE_RE.fullmatch(request["nonce"])):
        return "Bad nonce."
    number, size = request["disk_number"], request["disk_bytes"]
    start, length = request["partition_offset"], request["partition_bytes"]
    if not all(_is_int(v) for v in (number, size, start, length)):
        return "The card's numbers are not integers."
    if not 0 <= number <= 255:
        return "Bad disk number."
    if not SD_MIN_BYTES <= size <= SD_MAX_BYTES:
        return "The disk size is outside the SD card range (2 GB to 2 TiB)."
    if start < SECTOR or start % SECTOR or length < AREA_BYTES or length % SECTOR or start + length > size:
        return "The partition is not sector aligned inside the disk."
    if not (isinstance(request["volume"], str) and VOLUME_RE.fullmatch(request["volume"])):
        return "The volume is not a volume GUID path."
    if op == "read":
        return None if request["length"] == AREA_BYTES and _is_int(request["length"]) else \
            "Only the 24-sector boot area is read."
    if op == "verify":
        return None
    ranges = request["ranges"]
    if not (isinstance(ranges, list) and all(isinstance(r, list) and len(r) == 2 and all(_is_int(v) for v in r)
                                             for r in ranges)):
        return "The ranges are not a list of offset and length pairs."
    try:
        after = bytes.fromhex(request["after_hex"]) if isinstance(request["after_hex"], str) else None
    except ValueError:
        after = None
    if after is None:
        return "The bytes to write are not hexadecimal."
    problem = rawio.validate_ranges([tuple(r) for r in ranges], after)
    if problem:
        return problem
    for key in ("expect_sha256", "expect_mbr_sha256", "expect_area_sha256"):
        if not (isinstance(request[key], str) and SHA_RE.fullmatch(request[key])):
            return f"{key} is not a SHA-256."
    device = request["expect_device"]
    if not (isinstance(device, dict) and set(device) == set(DEVICE_KEYS) and _is_int(device["bus_type"])
            and isinstance(device["removable"], bool)
            and all(isinstance(device[k], str) for k in ("vendor", "product", "revision", "serial"))):
        return "The expected device identity is malformed."
    if not isinstance(request["check_volume"], bool):
        return "check_volume is not a boolean."
    return None


def _refusal(code: str, error: str, progress: Progress | None = None) -> dict:
    return {"ok": False, "code": code, "error": error, "written": list(progress.written) if progress else [],
            "possibly_written": list(progress.started) if progress else []}


def run(api, request: dict, progress: Progress) -> dict:
    """One validated request against the card; every refusal is a result."""
    try:
        if request["op"] == "read":
            return read_op(api, request)
        if request["op"] == "write":
            return write_op(api, request, progress)
        return verify_op(api, request)
    except Refused as exc:
        return _refusal(exc.code, str(exc), progress)


# -- the helper process ----------------------------------------------------------------------


def _read_regular(path: str, limit: int) -> bytes:
    info = os.lstat(path)
    if not stat.S_ISREG(info.st_mode) or info.st_size > limit:
        raise OSError(errno.EINVAL, f"{path} is not a request file.")
    with open(path, "rb") as f:
        return f.read(limit + 1)


def open_result(path: str) -> int:
    """Open the empty result file the app created; never create, replace or follow a link.

    An elevated process must not be steerable into overwriting another file, so the path
    must be a regular file and no link, before and after it is opened, and the file that was
    opened must be regular, empty and have a single name. Where the system gives the same
    file identity for a path and a descriptor (not relied on for Windows), the two must also
    be the same file. The caller owns the descriptor."""
    def named() -> os.stat_result:
        info = os.lstat(path)
        if not stat.S_ISREG(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:  # reparse point
            raise OSError(errno.EINVAL, "The result path is not a regular file.")
        return info

    before = named()
    fd = os.open(path, os.O_WRONLY | getattr(os, "O_BINARY", 0) | getattr(os, "O_NOFOLLOW", 0))
    try:
        opened, after = os.fstat(fd), named()
        same = os.name == "nt" or (opened.st_dev, opened.st_ino) == (before.st_dev, before.st_ino) \
            == (after.st_dev, after.st_ino)
        if not stat.S_ISREG(opened.st_mode) or opened.st_size != 0 or opened.st_nlink != 1 or not same:
            raise OSError(errno.EINVAL, "The result file is not the empty file the app created.")
    except BaseException:
        os.close(fd)
        raise
    return fd


def write_result(path: str, data: bytes) -> None:
    """open_result, then the whole result, flushed."""
    fd = open_result(path)
    try:
        _write_all(fd, data)
    finally:
        os.close(fd)


def _write_all(fd: int, data: bytes) -> None:
    done = 0
    while done < len(data):
        done += os.write(fd, data[done:])
    os.fsync(fd)


def main(argv: list[str], *, api=None) -> int:
    """``<app> --card-helper FOLDER SHA256``: do FOLDER/request.json if it has that hash.

    Exit status 0 means a result was written (a refusal is a result too)."""
    if len(argv) != 2:
        return 2
    folder, digest = argv
    try:  # before anything else: without a place for the result, nothing is done
        result_fd = open_result(os.path.join(folder, RESULT_FILE))
    except (OSError, ValueError):
        return 1
    progress = Progress()
    nonce = None
    try:
        try:
            raw = _read_regular(os.path.join(folder, REQUEST_FILE), MAX_REQUEST_BYTES)
            if not (SHA_RE.fullmatch(digest) and hmac.compare_digest(sha256(raw), digest)):
                result = _refusal("request_tampered", "The request file is not the one the app wrote (its "
                                                      "SHA-256 differs from the one given at the permission prompt).")
            else:
                request = json.loads(raw)
                problem = validate_request(request)
                if problem:
                    result = _refusal("bad_request", f"The request was refused: {problem}")
                else:
                    nonce = request["nonce"]
                    result = run(Win32Api() if api is None else api, request, progress)
        except Exception as exc:  # report, with whatever a write had already done
            result = _refusal("helper_error", f"{type(exc).__name__}: {exc}", progress)
        result.update({"format": FORMAT, "version": VERSION, "request_sha256": digest, "nonce": nonce})
        try:
            _write_all(result_fd, json.dumps(result).encode("ascii"))
        except Exception:
            return 1
        return 0
    finally:
        os.close(result_fd)
