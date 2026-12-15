"""Find removable SD cards, run diskutil, and open the card for raw access (macOS).

Only a card in an SD card slot is offered: on macOS ``diskutil`` must report the
Secure Digital protocol, removable and ejectable physical media, an MBR with one
FAT32 or exFAT partition (mounted under /Volumes, or not mounted at all, so that a
half-written card can still be restored), 512-byte sectors and a size between
2 GB and 2 TiB. Internal and boot disks, disk images, USB devices
(including USB card readers, which macOS cannot tell from other USB drives),
system images and anything else are refused with a reason.

Raw reads and writes use rawio.RawAccess: macOS ``authopen`` opens only the chosen
whole-disk device after the system password window and passes the descriptor to
this process. No code runs as root, and this module never sees a password.

Windows: cards in a built-in SD slot (SD or MMC bus, removable media) are listed
through PowerShell, and WinOps prepares them through an elevated helper (winraw.py).
**Not yet tried with a real card.** Linux: best-effort enumeration only, untested.
"""
from __future__ import annotations

import base64
from dataclasses import dataclass
import json
import os
import plistlib
import re
import subprocess
import sys
import time
from typing import Callable, Sequence

from messages import message, phrase

from . import rawio, winelevate, winraw
from .rawio import Cancelled, DeviceError  # noqa: F401  (shared with the raw-access layer)

SD_MIN_BYTES = 2 * 1000**3
SD_MAX_BYTES = 2 * 1024**4
WHOLE_ID_RE = re.compile(r"disk[0-9]{1,3}")
PART_ID_RE = re.compile(r"disk([0-9]{1,3})s([0-9]{1,2})")
MAC_FAT32_CONTENT = frozenset({"Windows_FAT_32", "DOS_FAT_32"})
DISKUTIL = "/usr/sbin/diskutil"

@dataclass(frozen=True)
class Candidate:
    platform: str
    whole_id: str
    partition_id: str
    model: str
    bus: str
    disk_bytes: int | None
    partition_offset: int | None
    partition_bytes: int | None
    filesystem: str | None
    volume_name: str
    mount_point: str
    location: str = ""
    refusals: tuple[str, ...] = ()

    @property
    def accepted(self) -> bool:
        return not self.refusals

    @property
    def raw_disk(self) -> str:
        return f"/dev/r{self.whole_id}"

    @property
    def raw_partition(self) -> str:
        return f"/dev/r{self.partition_id}"

    def identity(self) -> dict:
        """The card as chosen; recorded in backups."""
        return {k: getattr(self, k) for k in ("platform", "whole_id", "partition_id", "model", "bus", "disk_bytes",
                                              "partition_offset", "partition_bytes", "filesystem", "volume_name",
                                              "location")}

    @property
    def mounted(self) -> bool:
        return bool(self.mount_point)

    def label(self) -> str:
        """For the confirmation dialog, e.g. 'EOS_DIGITAL (126.9 GB exFAT SD card)'."""
        size = f"{self.disk_bytes / 1000**3:,.1f} GB" if self.disk_bytes else phrase("unknown size")
        kind = message("{filesystem} SD card", filesystem=self.filesystem) if self.filesystem else phrase("SD card")
        return message("{name} ({size} {kind})", name=self.volume_name or phrase("Unnamed card"), size=size, kind=kind)

    def summary(self) -> str:
        state = "" if self.mounted else phrase(", not mounted")
        return message("{label} - {model}, {device}{state}", label=self.label(), model=self.model or phrase("unknown model"),
                       device=self.whole_id, state=state)

    def details(self) -> list[str]:
        size = message("{gb:,.2f} GB ({size:,} bytes)", gb=self.disk_bytes / 1000**3,
                       size=self.disk_bytes) if self.disk_bytes else phrase("unknown")
        return [
            message("Model: {model} ({bus})", model=self.model or phrase("unknown"),
                    bus=self.bus or phrase("unknown connection")),
            message("Size: {size}", size=size),
            message("Filesystem: {filesystem}", filesystem=self.filesystem or phrase("unknown")),
            message("Volume name: {name}", name=self.volume_name or phrase("(none)")),
            message("Mounted at: {mount}", mount=self.mount_point or phrase("(not mounted)")),
            message("Device: {device}, partition {partition}", device=self.whole_id, partition=self.partition_id),
        ]


# Device identity that does not depend on the card being mounted.
FIXED_IDENTITY = ("platform", "whole_id", "partition_id", "model", "bus", "disk_bytes", "partition_offset",
                  "partition_bytes", "location")


def same_card(chosen: Candidate, now: Candidate) -> bool:
    """Whether a fresh query still describes the chosen card.

    The whole-disk and partition identity must be equal. The filesystem and volume
    name are compared only when both queries report them, because an unmounted or
    half-written card may not report them at all."""
    if any(getattr(chosen, k) != getattr(now, k) for k in FIXED_IDENTITY):
        return False
    return all(not (getattr(chosen, k) and getattr(now, k)) or getattr(chosen, k) == getattr(now, k)
               for k in ("filesystem", "volume_name"))


def _size_ok(size) -> bool:
    return isinstance(size, int) and not isinstance(size, bool) and SD_MIN_BYTES <= size <= SD_MAX_BYTES


def _size_reason(size) -> str:
    if not isinstance(size, int):
        return "The size could not be read."
    return message("The size ({size:,.1f} GB) is outside the SD card range (2 GB to 2 TiB).", size=size / 1000 ** 3)


# -- macOS ----------------------------------------------------------------------


def boot_wholes_macos(root_info: dict) -> set[str]:
    """Whole disks that hold the running system (from ``diskutil info -plist /``)."""
    wholes = set()
    for value in [root_info.get("ParentWholeDisk"), root_info.get("APFSContainerReference")] + [
            s.get("APFSPhysicalStore") for s in root_info.get("APFSPhysicalStores") or [] if isinstance(s, dict)]:
        if isinstance(value, str):
            m = re.match(r"(disk[0-9]+)", value)
            if m:
                wholes.add(m.group(1))
    if not wholes:
        raise DeviceError("Could not tell which disk macOS is running from; refusing to list cards.")
    return wholes


def classify_macos(whole: dict, parts: list[dict], boot_wholes: set[str]) -> Candidate:
    """Accept only a camera-style SD card in an SD slot; otherwise list every reason."""
    r: list[str] = []
    wid = whole.get("DeviceIdentifier") if isinstance(whole.get("DeviceIdentifier"), str) else ""
    bus = whole.get("BusProtocol") or ""
    size = whole.get("Size")
    if not WHOLE_ID_RE.fullmatch(wid) or whole.get("WholeDisk") is not True:
        r.append("Not a whole disk.")
    if wid in boot_wholes:
        r.append("This is the disk macOS is running from.")
    if whole.get("VirtualOrPhysical") == "Virtual" or bus == "Disk Image":
        r.append("This is a disk image or virtual disk, not a card.")
    elif whole.get("VirtualOrPhysical") != "Physical":
        r.append("macOS does not report this as a physical disk.")
    if bus != "Secure Digital":
        r.append(message("Connected over {bus}, not an SD card slot. USB card readers are not offered because macOS "
            "cannot tell them from other USB drives.",
            bus=bus or phrase("an unknown bus")))
    if not (whole.get("Removable") is True and whole.get("RemovableMedia") is True and whole.get("Ejectable") is True):
        r.append("Not removable, ejectable media.")
    if whole.get("SystemImage") is not False or whole.get("OSInternalMedia") is True:
        r.append("macOS marks this as system media.")
    if whole.get("DeviceBlockSize") != 512:
        r.append(message("Sector size {sector_size} is not 512 bytes.", sector_size=whole.get('DeviceBlockSize')))
    if whole.get("Content") != "FDisk_partition_scheme":
        r.append(message("Not an MBR partition table ({kind}); format the card in the camera.",
            kind=whole.get('Content') or phrase("none")))
    if whole.get("WritableMedia") is not True:
        r.append("The card is write-protected (check its lock switch).")
    if not _size_ok(size):
        r.append(_size_reason(size))
    part: dict = parts[0] if len(parts) == 1 else {}
    if len(parts) != 1:
        r.append(message("The card has {count} partitions; a card formatted in the camera has one.", count=len(parts)))
    pid = part.get("DeviceIdentifier") if isinstance(part.get("DeviceIdentifier"), str) else ""
    fs_type, content = part.get("FilesystemType"), part.get("Content")
    filesystem = "FAT32" if fs_type == "msdos" and content in MAC_FAT32_CONTENT else "exFAT" if fs_type == "exfat" else None
    mount = part.get("MountPoint") or ""
    offset, psize = part.get("PartitionMapPartitionOffset"), part.get("Size")
    name = part.get("VolumeName") or ""
    if any((p.get("MountPoint") or "") == "/" for p in parts if isinstance(p, dict)):
        r.append("A partition is mounted at /, the running system.")
    if part:  # the remaining checks describe the single partition
        m = PART_ID_RE.fullmatch(pid)
        if m is None or f"disk{m.group(1)}" != wid or part.get("ParentWholeDisk") != wid \
                or part.get("WholeDisk") is not False:
            r.append("The partition does not belong to this disk.")
        # The mount state is an observation, not a requirement: an unmounted, half-written or
        # unmountable card must stay reachable for restore. Its boot sectors are checked later.
        if filesystem is None and (fs_type or mount):
            r.append(message("The partition is not FAT32 or exFAT ({filesystem}).",
                filesystem=part.get('FilesystemName') or fs_type or content or phrase("unknown")))
        if mount and mount != "/" and not mount.startswith("/Volumes/"):
            r.append(message("The partition is mounted at {mount}, which is a system location.", mount=mount))
        if part.get("DeviceBlockSize") != 512 or part.get("WritableMedia") is not True:
            r.append("The partition is not writable 512-byte-sector media.")
        if not (isinstance(offset, int) and isinstance(psize, int) and isinstance(size, int)
                and 0 < offset and offset + psize <= size):
            r.append("The partition position could not be read.")
    return Candidate("darwin", wid, pid, whole.get("MediaName") or whole.get("IORegistryEntryName") or "", bus,
                     size if isinstance(size, int) else None, offset if isinstance(offset, int) else None,
                     psize if isinstance(psize, int) else None, filesystem, name, mount,
                     whole.get("DeviceTreePath") or "", tuple(r))


def run_plist(argv: list[str]) -> dict:
    proc = subprocess.run(argv, capture_output=True, timeout=60)
    if proc.returncode != 0:
        raise DeviceError(f"{' '.join(argv)} failed: {proc.stderr.decode(errors='replace').strip()}")
    try:
        value = plistlib.loads(proc.stdout)
    except Exception as exc:  # malformed plist is a device-query failure, not a crash
        raise DeviceError(f"{' '.join(argv)} returned an unreadable plist: {exc}") from exc
    if not isinstance(value, dict):
        raise DeviceError(f"{' '.join(argv)} did not return a dictionary.")
    return value


def enumerate_macos(run: Callable[[list[str]], dict] = run_plist) -> list[Candidate]:
    boot = boot_wholes_macos(run([DISKUTIL, "info", "-plist", "/"]))
    listing = run([DISKUTIL, "list", "-plist", "physical"])
    found = []
    for entry in listing.get("AllDisksAndPartitions") or []:
        wid = entry.get("DeviceIdentifier") if isinstance(entry, dict) else None
        if not isinstance(wid, str) or not WHOLE_ID_RE.fullmatch(wid):
            continue
        whole = run([DISKUTIL, "info", "-plist", wid])
        parts = [run([DISKUTIL, "info", "-plist", p["DeviceIdentifier"]])
                 for p in entry.get("Partitions") or [] if isinstance(p, dict) and isinstance(p.get("DeviceIdentifier"), str)]
        found.append(classify_macos(whole, parts, boot))
    return found


# -- Linux (untested) -------------------------------------------------------------

LINUX_SYSTEM_MOUNTS = ("/", "/boot", "/boot/efi", "/efi", "/usr", "/var", "/home", "[SWAP]")


def _mounts(dev: dict) -> list[str]:
    value = dev.get("mountpoints", dev.get("mountpoint"))
    values = value if isinstance(value, list) else [value]
    return [v for v in values if isinstance(v, str) and v]


def classify_linux(dev: dict) -> Candidate:
    """One lsblk --json --bytes disk entry. Best effort, untested."""
    r: list[str] = []
    name = dev.get("name") or ""
    size = dev.get("size")
    size = int(size) if isinstance(size, str) and size.isdigit() else size
    children = dev.get("children") or []
    if dev.get("type") != "disk":
        r.append("Not a whole disk.")
    if not re.fullmatch(r"mmcblk[0-9]+", name):
        r.append(message("Not an SD card slot (connected over {bus}).", bus=dev.get('tran') or phrase("an unknown bus")))
    if not (dev.get("rm") in (True, "1", 1) or dev.get("hotplug") in (True, "1", 1)):
        r.append("Not removable media.")
    if dev.get("ro") in (True, "1", 1):
        r.append("The card is write-protected.")
    if str(dev.get("log-sec", "512")) != "512":
        r.append("Sector size is not 512 bytes.")
    if dev.get("pttype") != "dos":
        r.append("Not an MBR partition table.")
    if not _size_ok(size):
        r.append(_size_reason(size))
    every = _mounts(dev) + [m for c in children for m in _mounts(c)]
    if any(m in LINUX_SYSTEM_MOUNTS for m in every):
        r.append("It holds a system mount.")
    part = children[0] if len(children) == 1 else {}
    if len(children) != 1:
        r.append(message("The card has {count} partitions; a card formatted in the camera has one.", count=len(children)))
    fs = {"vfat": "FAT32", "exfat": "exFAT"}.get(part.get("fstype"))
    if children and fs is None:
        r.append("The partition is not FAT32 or exFAT.")
    mounts = _mounts(part)
    return Candidate("linux", name, part.get("name") or "", (dev.get("model") or "").strip(), dev.get("tran") or "mmc",
                     size if isinstance(size, int) else None, None, None, fs, part.get("label") or "",
                     mounts[0] if mounts else "", dev.get("path") or "", tuple(r))


def enumerate_linux(run_json: Callable[[list[str]], dict] | None = None) -> list[Candidate]:
    def default(argv):
        return json.loads(subprocess.run(argv, capture_output=True, check=True, timeout=60, text=True).stdout)
    data = (run_json or default)(["lsblk", "--json", "--bytes", "--output",
                                  "NAME,PATH,TYPE,SIZE,RM,HOTPLUG,RO,TRAN,MODEL,FSTYPE,LABEL,MOUNTPOINT,LOG-SEC,PTTYPE"])
    return [classify_linux(d) for d in data.get("blockdevices") or [] if isinstance(d, dict) and d.get("type") == "disk"]


# -- Windows (untested on real hardware) ---------------------------------------------

WIN_DISK_RE = re.compile(r"PhysicalDrive([0-9]{1,3})")
WIN_VOLUME_RE = re.compile(r"\\\\\?\\Volume\{[0-9a-fA-F]{8}-(?:[0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}\}")
WIN_BUS_NAMES = {"7": "USB", "12": "SD", "13": "MMC"}  # when PowerShell gives the number, not the name
WIN_PARTITION_STYLES = {"1": "MBR", "2": "GPT", "0": "RAW"}
WIN_NO_FILESYSTEM = ("", "unknown", "raw")
# One read-only query. Win32_DiskDrive capability 7 is "Supports Removable Media".
WIN_LIST_SCRIPT = r"""
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$disks = @(Get-Disk | ForEach-Object {
  $d = $_
  $w = Get-CimInstance Win32_DiskDrive -Filter "Index=$($d.Number)" -ErrorAction SilentlyContinue
  $removable = $null
  if ($w) { $removable = [bool](@($w.Capabilities) -contains 7) }
  $parts = @(Get-Partition -DiskNumber $d.Number -ErrorAction SilentlyContinue | ForEach-Object {
    $p = $_
    $v = $null
    try { $v = $p | Get-Volume -ErrorAction Stop } catch { $v = $null }
    $fs = ''
    $label = ''
    if ($v) { $fs = [string]$v.FileSystem; $label = [string]$v.FileSystemLabel }
    [pscustomobject]@{
      PartitionNumber = [int]$p.PartitionNumber
      Offset = [uint64]$p.Offset
      Size = [uint64]$p.Size
      DriveLetter = [string]$p.DriveLetter
      AccessPaths = @($p.AccessPaths)
      FileSystem = $fs
      FileSystemLabel = $label
    }
  })
  [pscustomobject]@{
    Number = [int]$d.Number
    FriendlyName = [string]$d.FriendlyName
    BusType = [string]$d.BusType
    Size = [uint64]$d.Size
    IsSystem = [bool]$d.IsSystem
    IsBoot = [bool]$d.IsBoot
    IsReadOnly = [bool]$d.IsReadOnly
    PartitionStyle = [string]$d.PartitionStyle
    LogicalSectorSize = [int]$d.LogicalSectorSize
    SerialNumber = [string]$d.SerialNumber
    UniqueId = [string]$d.UniqueId
    Removable = $removable
    Partitions = $parts
  }
})
ConvertTo-Json -InputObject $disks -Depth 5 -Compress
"""


def _as_list(value) -> list:
    """A JSON array, also when Windows PowerShell 5.1 gives one object or wraps the array."""
    if isinstance(value, dict) and set(value) == {"value", "Count"}:
        value = value["value"]
    return value if isinstance(value, list) else [] if value is None else [value]


def classify_windows(disk: dict, system_drive: str) -> Candidate:
    """One disk of WIN_LIST_SCRIPT's answer. Accept only a card in an SD card slot.

    Windows names the bus the disk is on. A card in a built-in slot is on the SD (or MMC)
    bus and holds removable media; that is what is offered. A USB card reader is on the USB
    bus, with removable media and usually a generic name, exactly like a USB stick, so it
    cannot be told from one and is refused with that reason, as on macOS."""
    r: list[str] = []
    number = disk.get("Number")
    size = disk.get("Size")
    bus = str(disk.get("BusType") or "").strip()
    bus = WIN_BUS_NAMES.get(bus, bus)
    style = str(disk.get("PartitionStyle") or "").strip()
    style = WIN_PARTITION_STYLES.get(style, style)
    if not isinstance(number, int) or isinstance(number, bool) or not 0 <= number <= 255:
        r.append("Not a whole disk.")
        number = None
    if bus.upper() == "USB":
        r.append("Connected over USB, not an SD card slot. USB card readers are not offered because Windows "
                 "cannot tell a card in a USB reader from a USB stick or drive.")
    elif bus not in ("SD", "MMC"):
        r.append(message("Connected over {bus}, not an SD card slot.", bus=bus or phrase("an unknown bus")))
    if disk.get("IsSystem") is not False or disk.get("IsBoot") is not False:
        r.append("This is the disk Windows is running from.")
    if disk.get("Removable") is not True:
        r.append("Windows does not report removable media in this disk.")
    if disk.get("IsReadOnly") is not False:
        r.append("The card is write-protected.")
    if style != "MBR":
        r.append("Not an MBR partition table.")
    if disk.get("LogicalSectorSize") != 512:
        r.append("Sector size is not 512 bytes.")
    if not _size_ok(size):
        r.append(_size_reason(size))
    parts = [p for p in _as_list(disk.get("Partitions")) if isinstance(p, dict)]
    if len(parts) != 1:
        r.append(message("The card has {count} partitions; a card formatted in the camera has one.", count=len(parts)))
    part = parts[0] if len(parts) == 1 else {}
    letter = str(part.get("DriveLetter") or "").strip("\x00 ")
    letter = letter.upper() if re.fullmatch(r"[A-Za-z]", letter) else ""
    volumes = sorted({str(a).rstrip("\\") for a in _as_list(part.get("AccessPaths"))
                      if isinstance(a, str) and WIN_VOLUME_RE.fullmatch(a.rstrip("\\"))})
    reported = str(part.get("FileSystem") or "").strip()
    filesystem = {"fat32": "FAT32", "exfat": "exFAT"}.get(reported.lower())
    offset, psize = part.get("Offset"), part.get("Size")
    if part:
        if len(volumes) != 1:
            r.append("Windows shows no single volume for the card's partition. Remove the card, put it back and "
                     "search again.")
        # No filesystem is an observation, not a refusal: a half-written card must stay
        # reachable for restore. Its boot sectors are checked after the read.
        if filesystem is None and reported.lower() not in WIN_NO_FILESYSTEM:
            r.append(message("The partition is not FAT32 or exFAT ({filesystem}).", filesystem=reported))
        if not (isinstance(offset, int) and isinstance(psize, int) and isinstance(size, int)
                and not isinstance(offset, bool) and 0 < offset and 0 < psize and offset + psize <= size):
            r.append("The partition position could not be read.")
        if letter and system_drive.upper().startswith(letter + ":"):
            r.append("This is the Windows system drive.")
    serial = str(disk.get("SerialNumber") or "").strip()
    location = f"serial={serial};id={str(disk.get('UniqueId') or '').strip()}"
    return Candidate("win32", f"PhysicalDrive{number}" if number is not None else "",
                     volumes[0] if len(volumes) == 1 else "", str(disk.get("FriendlyName") or "").strip(), bus,
                     size if isinstance(size, int) else None, offset if isinstance(offset, int) else None,
                     psize if isinstance(psize, int) else None, filesystem,
                     str(part.get("FileSystemLabel") or ""), f"{letter}:\\" if letter else "", location, tuple(r))


def run_powershell_json(script: str):
    """Windows PowerShell as the person, without a profile; its UTF-8 JSON answer."""
    root = os.environ.get("SystemRoot") or os.environ.get("WINDIR") or ""
    exe = os.path.join(root, "System32", "WindowsPowerShell", "v1.0", "powershell.exe") if root else ""
    # -EncodedCommand (UTF-16LE in base64) carries the script past every quoting rule unchanged.
    encoded = base64.b64encode(script.encode("utf-16-le")).decode("ascii")
    argv = [exe if exe and os.path.isfile(exe) else "powershell", "-NoProfile", "-NonInteractive",
            "-EncodedCommand", encoded]
    try:
        proc = subprocess.run(argv, capture_output=True, timeout=120, stdin=subprocess.DEVNULL)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise DeviceError(f"PowerShell could not list the disks: {exc}") from exc
    if proc.returncode != 0:
        raise DeviceError("PowerShell could not list the disks: "
                          + (proc.stderr.decode("utf-8", errors="replace").strip() or f"exit status {proc.returncode}"))
    text = proc.stdout.decode("utf-8-sig", errors="replace").strip()
    try:
        return json.loads(text) if text else None
    except ValueError as exc:
        raise DeviceError(f"PowerShell returned an unreadable disk list: {exc}") from exc


def enumerate_windows(run_json: Callable[[str], object] | None = None) -> list[Candidate]:
    disks = _as_list((run_json or run_powershell_json)(WIN_LIST_SCRIPT))
    drive = os.environ.get("SystemDrive", "C:")
    return [classify_windows(d, drive) for d in disks if isinstance(d, dict)]


def enumerate_candidates(platform: str | None = None) -> list[Candidate]:
    platform = sys.platform if platform is None else platform
    if platform == "darwin":
        return enumerate_macos()
    if platform.startswith("linux"):
        return enumerate_linux()
    if platform.startswith("win"):
        return enumerate_windows()
    return []


def prepare_supported(platform: str | None = None) -> bool:
    """Where every card step works, including the Canon Basic SCRIPT cards: macOS."""
    return (sys.platform if platform is None else platform) == "darwin"


def markers_supported(platform: str | None = None) -> bool:
    """Where the boot markers ("Get this card ready", Undo and Restore) can be written:
    macOS, and Windows through WinOps (not yet tried with a real card)."""
    platform = sys.platform if platform is None else platform
    return platform == "darwin" or platform == "win32"


def marker_ops(platform: str | None = None, *, helper_command: Sequence[str] | None = None):
    """The ops object for the boot-marker workflow on this system."""
    platform = sys.platform if platform is None else platform
    if platform == "win32":
        if not helper_command:
            raise DeviceError("The elevated card helper has no command to start it with.")
        return WinOps(helper_command=helper_command)
    return MacOps()


# -- macOS diskutil actions and raw access -----------------------------------------


def _completed(run, argv: list[str], timeout: int, **kwargs) -> subprocess.CompletedProcess:
    """Run a command; a timeout or start failure becomes a failed result instead of an exception."""
    try:
        return run(argv, capture_output=True, timeout=timeout, **kwargs)
    except subprocess.TimeoutExpired:
        return subprocess.CompletedProcess(argv, 124, "" if kwargs.get("text") else b"",
                                           f"{' '.join(argv)} did not finish within {timeout} s."
                                           if kwargs.get("text") else b"timed out")
    except OSError as exc:
        return subprocess.CompletedProcess(argv, 127, "" if kwargs.get("text") else b"",
                                           str(exc) if kwargs.get("text") else str(exc).encode())


def verification_start_error(output: str) -> bool:
    """Recognize diskutil's unrecognized-filesystem status in a verification diagnostic."""
    for line in output.splitlines():
        line = line.strip()
        if (line.startswith("Error starting file system verification for ")
                and line.endswith("(-69846)")) or line.startswith("Error: -69846:"):
            return True
    return False


class MacOps:
    """diskutil as the person; raw sector access through authopen (no code runs as root)."""

    def __init__(self, *, run: Callable[..., subprocess.CompletedProcess] = subprocess.run,
                 raw: rawio.RawAccess | None = None):
        self.run = run
        self.raw = raw or rawio.RawAccess()

    def _diskutil(self, *args: str, timeout: int = 120) -> subprocess.CompletedProcess:
        return _completed(self.run, [DISKUTIL, *args], timeout, text=True)

    def _plist(self, *args: str) -> dict:
        proc = _completed(self.run, [DISKUTIL, *args], 60)
        if proc.returncode != 0:
            raise DeviceError(f"diskutil {' '.join(args)} failed.")
        try:
            value = plistlib.loads(proc.stdout)
        except Exception as exc:
            raise DeviceError(f"diskutil {' '.join(args)} returned an unreadable plist.") from exc
        if not isinstance(value, dict):
            raise DeviceError(f"diskutil {' '.join(args)} returned no dictionary.")
        return value

    def refresh(self, cand: Candidate) -> Candidate:
        """Query the card again by its whole-disk and partition identity (mounted or not);
        refuse if it is no longer exactly the card the person chose."""
        boot = boot_wholes_macos(self._plist("info", "-plist", "/"))
        listing = self._plist("list", "-plist", cand.whole_id)
        entries = [e for e in listing.get("AllDisksAndPartitions") or []
                   if isinstance(e, dict) and e.get("DeviceIdentifier") == cand.whole_id]
        if len(entries) != 1:
            raise DeviceError(f"{cand.whole_id} is gone. Was the card removed? Search for cards again.")
        whole = self._plist("info", "-plist", cand.whole_id)
        parts = [self._plist("info", "-plist", p["DeviceIdentifier"]) for p in entries[0].get("Partitions") or []
                 if isinstance(p, dict) and isinstance(p.get("DeviceIdentifier"), str)]
        now = classify_macos(whole, parts, boot)
        if not now.accepted:
            raise DeviceError("The card is no longer acceptable: " + " ".join(now.refusals))
        if not same_card(cand, now):
            raise DeviceError("The card changed since you chose it (another card, or it was reinserted). "
                              "Search for cards again.")
        return now

    def unmount(self, cand: Candidate) -> None:
        proc = self._diskutil("unmount", cand.partition_id)
        if proc.returncode != 0:
            raise DeviceError(f"Could not unmount {cand.partition_id}: {(proc.stdout + proc.stderr).strip()} "
                              "Close any files or windows using the card and try again.")

    def mount(self, cand: Candidate) -> tuple[bool, str]:
        proc = self._diskutil("mount", cand.partition_id)
        return proc.returncode == 0, (proc.stdout + proc.stderr).strip()

    def verify(self, cand: Candidate) -> tuple[bool, str]:
        proc = self._diskutil("verifyVolume", cand.partition_id, timeout=1800)
        return proc.returncode == 0, (proc.stdout + proc.stderr).strip()

    def _device(self, cand: Candidate) -> str:
        if not WHOLE_ID_RE.fullmatch(cand.whole_id) or not isinstance(cand.partition_offset, int):
            raise DeviceError(f"{cand.whole_id} is not a whole-disk device this tool opens.")
        return cand.raw_disk

    def raw_read(self, cand: Candidate, length: int) -> tuple[bytes, bytes]:
        """One password window (read-only): the MBR and the partition's first ``length`` bytes."""
        return self.raw.read(self._device(cand), cand.partition_offset, length, confirm=lambda: self.refresh(cand))

    def raw_write(self, cand: Candidate, ranges: list[tuple[int, int]], expect_sha256: str, after: bytes, *,
                  expect_mbr_sha256: str, expect_area_sha256: str) -> dict:
        """One password window (read/write): the planned partition sectors, with all checks."""
        return self.raw.write(self._device(cand), cand.partition_offset, ranges, after, expect_sha256=expect_sha256,
                              expect_mbr_sha256=expect_mbr_sha256, expect_area_sha256=expect_area_sha256,
                              confirm=lambda: self.refresh(cand))


# -- Windows: the elevated helper ------------------------------------------------------


class WinOps:
    """The MacOps contract on Windows 10/11. Not yet tried with a real card.

    Listing and re-checking run as the person (PowerShell, read-only). Each raw step runs
    in the elevated helper (winraw.py) behind one UAC prompt: it re-identifies the disk,
    locks and dismounts the card's volume, does its I/O and lets Windows mount it again.

    Differences from macOS, all on the safe side of the same rules:

    - ``unmount`` does nothing. Windows cannot keep a volume dismounted between two
      processes, so the card is mounted between the read and the write. The write is still
      refused unless the MBR, the whole boot area and the target sectors hash to the read.
    - the volume check (read-only ``chkdsk``) needs administrator rights, so it runs in
      the helper: straight after a successful write, in the same run, or on its own.
    """

    def __init__(self, *, helper_command: Sequence[str], enumerate: Callable[[], list[Candidate]] | None = None,
                 launch=None, probe: Callable[[str], object] = os.stat, sleep: Callable[[float], None] = time.sleep):
        self.helper_command = tuple(helper_command)
        self.enumerate = enumerate_windows if enumerate is None else enumerate
        self.launch, self.probe, self.sleep = launch, probe, sleep
        self._devices: dict[tuple, dict] = {}  # the helper's own view of each card it read
        self._checks: dict[tuple, dict] = {}  # chkdsk results from write runs, used once

    @staticmethod
    def _key(cand: Candidate) -> tuple:
        return tuple(getattr(cand, k) for k in FIXED_IDENTITY)

    def refresh(self, cand: Candidate) -> Candidate:
        """List the disks again; refuse unless the chosen card is still there, acceptable and the same."""
        found = [c for c in self.enumerate() if c.whole_id == cand.whole_id]
        if len(found) != 1:
            raise DeviceError(f"{cand.whole_id} is gone. Was the card removed? Search for cards again.")
        now = found[0]
        if not now.accepted:
            raise DeviceError("The card is no longer acceptable: " + " ".join(now.refusals))
        if not same_card(cand, now):
            raise DeviceError("The card changed since you chose it (another card, or it was reinserted). "
                              "Search for cards again.")
        return now

    def unmount(self, cand: Candidate) -> None:
        """Nothing to do here: the helper locks and dismounts the volume for each raw step."""

    def mount(self, cand: Candidate) -> tuple[bool, str]:
        """Windows mounts the volume again by itself on the next access; make that access."""
        if not cand.mount_point:
            return False, "Windows gave the card no drive letter"
        problem = ""
        for attempt in range(10):
            try:
                self.probe(cand.mount_point)
                return True, ""
            except OSError as exc:
                problem = str(exc)
                if attempt < 9:
                    self.sleep(0.5)
        return False, problem

    def _request(self, cand: Candidate, op: str) -> dict:
        m = WIN_DISK_RE.fullmatch(cand.whole_id)
        if cand.platform != "win32" or m is None or not WIN_VOLUME_RE.fullmatch(cand.partition_id) \
                or not all(isinstance(v, int) for v in (cand.disk_bytes, cand.partition_offset, cand.partition_bytes)):
            raise DeviceError(f"{cand.whole_id or 'This disk'} is not a card this tool opens.")
        return {"op": op, "disk_number": int(m.group(1)), "disk_bytes": cand.disk_bytes,
                "partition_offset": cand.partition_offset, "partition_bytes": cand.partition_bytes,
                "volume": cand.partition_id}

    def _helper(self, request: dict, timeout: float) -> dict:
        return winelevate.run_helper(request, command=self.helper_command, launch=self.launch, timeout=timeout)

    def raw_read(self, cand: Candidate, length: int) -> tuple[bytes, bytes]:
        """One UAC prompt: the MBR and the partition's first ``length`` bytes, read under a volume lock."""
        result = self._helper({**self._request(cand, "read"), "length": length}, winelevate.READ_TIMEOUT)
        if result.get("ok") is not True:
            raise DeviceError(str(result.get("error") or "The card helper could not read the card."))
        try:
            mbr, area = bytes.fromhex(result["mbr_hex"]), bytes.fromhex(result["area_hex"])
            device = dict(result["device"])
        except (KeyError, TypeError, ValueError) as exc:
            raise DeviceError("The card helper's read result is malformed.") from exc
        self._devices[self._key(cand)] = device
        return mbr, area

    def raw_write(self, cand: Candidate, ranges: list[tuple[int, int]], expect_sha256: str, after: bytes, *,
                  expect_mbr_sha256: str, expect_area_sha256: str) -> dict:
        """One UAC prompt: the planned partition sectors, with all checks, then chkdsk.

        Refusals and failures are results; only a declined prompt raises Cancelled, and a
        helper that returns nothing usable raises DeviceError (the card's state is unknown)."""
        key = self._key(cand)
        device = self._devices.get(key)
        if device is None:
            return {"ok": False, "code": "open_failed", "written": [], "possibly_written": [],
                    "error": "This card was not read in this session, so it cannot be recognized again."}
        try:
            request = {**self._request(cand, "write"), "ranges": [list(r) for r in ranges], "after_hex": after.hex(),
                       "expect_sha256": expect_sha256, "expect_mbr_sha256": expect_mbr_sha256,
                       "expect_area_sha256": expect_area_sha256, "expect_device": device, "check_volume": True}
            self.refresh(cand)
        except DeviceError as exc:
            return {"ok": False, "code": "open_failed", "error": str(exc), "written": [], "possibly_written": []}
        self._checks.pop(key, None)
        try:
            result = self._helper(request, winelevate.WRITE_TIMEOUT)
        except winelevate.NotStarted as exc:
            return {"ok": False, "code": "open_failed", "error": str(exc), "written": [], "possibly_written": []}
        if not isinstance(result.get("ok"), bool) or not isinstance(result.get("written"), list) \
                or not isinstance(result.get("possibly_written"), list):
            raise DeviceError("The card helper's write result is malformed.")
        check = result.pop("volume_check", None)
        if result["ok"] and check is not None:
            self._checks[key] = check
        return {k: v for k, v in result.items() if k not in ("format", "version", "request_sha256", "nonce")}

    def verify(self, cand: Candidate) -> tuple[bool, str]:
        """Read-only chkdsk: the one from the write's own run, else one more UAC prompt."""
        check = self._checks.pop(self._key(cand), None)
        if check is None:
            try:
                result = self._helper(self._request(cand, "verify"), winelevate.WRITE_TIMEOUT)
            except Cancelled:
                return False, "The volume check did not run: the Windows permission prompt was declined."
            except DeviceError as exc:
                return False, f"The volume check did not run: {exc}"
            if result.get("ok") is not True:
                return False, f"The volume check did not run: {result.get('error') or 'no reason given'}"
            check = result.get("volume_check")
        return winraw.chkdsk_verdict(check)
