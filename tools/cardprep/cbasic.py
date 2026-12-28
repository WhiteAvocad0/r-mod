"""Canon Basic card staging, BootInfo verification, and returned ROM dump collection.

Standard library only, no Tkinter imports.

Research basis (EOS R5 firmware 2.2.1):
- Canon Basic on SDHC FAT32 (< 0x4000000 sectors) reads B:/script.req (17 B
  "for DC_scriptdisk") and B:/extend.m when SCRIPT (6 B) is at FAT32 VBR +0x1F0
  and the user presses Playback then SET once.
- SaveAllRomImageToFile() writes gang1NN.bin (0xE0000000..0xE4000000, 64 MiB)
  and gang2NN.bin (0xF0000000..0xF4000000, also 64 MiB) to A:/ if CFexpress is
  mounted, otherwise B:/ (SD card).
- EnableBootDisk() (0xE0B38D62) writes 0xFFFFFFFF to BootInfo +0x04 (VA
  0xE3FF8004, file offset 0x3FF8004); DisableBootDisk() (0xE0B38D74) writes
  0x00000000.
- The R5 2.2.1 BootDisk enable/disable scripts verify the 256 KiB firmware
  signature at 0xE0100000 (0x10000 u32 words summing to 0x22C94093, matching
  config/target_contract.json) before changing anything, write B:/BOOTFLAG.TXT
  with the found/expected values and result, and read back BootInfo directly
  from 0xE3FF8000 (+0x00, +0x04, +0x0C, +0x24) so confirmation needs no 64 MiB
  ROM dump. Pattern adapted from simoneluconi/magiclantern-eosr (GPL-2.0) and
  lclevy/cbasic_examples (including Coon's signature checksum).

Other EOS R cameras (test mode):
- Test-mode card scripts (UNTESTED_SCRIPTS) contain no hardcoded addresses or
  raw memory pokes and do not hardcode B:/; they call only Canon's named event
  procedures (SaveAllRomImageToFile, EnableBootDisk, DisableBootDisk). Behavior
  on cameras other than EOS R5 2.2.1 is hardware-untested.
- strict_target=False accepts regular firmware dumps between 1 MiB and 256 MiB
  as unchecked copies and never reads R5 2.2.1's BootInfo offset (0x3FF8004).
"""
from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import stat
import struct
import sys
from typing import Collection, Mapping

TOOLS_DIR = Path(__file__).resolve().parents[1]
if str(TOOLS_DIR) not in sys.path:
    sys.path.insert(0, str(TOOLS_DIR))

from messages import joined, message, phrase

from gui import card

ROM_BYTES = 0x4000000  # 67,108,864 bytes (64 MiB, exact EOS R5 2.2.1 size)
MIN_UNTESTED_ROM_BYTES = 1 * 1024 * 1024  # 1 MiB (gang2NN.bin is left out by its name, see GANG1_RE)
MAX_UNTESTED_ROM_BYTES = 256 * 1024 * 1024  # 256 MiB (bounds reads while covering 16-256 MiB ROMs)
_STREAM_CHUNK = 1024 * 1024
_DIFF_SLICE = 4096
ROM_BASE = 0xE0000000
R5_MAIN_START = 0xE0100000
R5_SIGNATURE_WORDS = 0x10000
R5_FW_SIGNATURE = 0x22C94093  # sum of 0x10000 u32_le words at 0xE0100000 (config/target_contract.json)
BOOTINFO_OFFSET = 0x3FF8000  # VA 0xE3FF8000
R5_BOOTINFO_VA = ROM_BASE + BOOTINFO_OFFSET
BOOTINFO_BYTES = 64
BOOTINFO_LOADER_BYTES = 48
MIN_FREE_BYTES = 300 * 1024 * 1024  # 300 MiB (two 64 MiB dumps plus margin)
MIN_BOOTFLAG_FREE_BYTES = 1 * 1024 * 1024  # 1 MiB (for BOOTFLAG.TXT without a 64 MiB dump)
MAX_SCRIPT_BYTES = 1024 * 1024
MAX_BOOTFLAG_BYTES = 64 * 1024

SCRIPT_REQ_NAME = "script.req"
SCRIPT_REQ_BYTES = b"for DC_scriptdisk"  # 17 B, SHA-256 60e6a567...1767
EXTEND_M_NAME = "extend.m"
BOOTFLAG_FILE_NAME = "BOOTFLAG.TXT"


def _r5_bootdisk_script(action: str, proc_name: str, summary: str) -> bytes:
    """Build a firmware-checked EOS R5 2.2.1 BootDisk script writing B:/BOOTFLAG.TXT."""
    return (
        f"' {summary} on Canon EOS R5 firmware 2.2.1 only (Canon Basic).\n"
        "' Checks the 256 KiB firmware signature at 0xE0100000 before changing anything,\n"
        "' writes B:/BOOTFLAG.TXT with the result, and reads back BootInfo (0xE3FF8000).\n"
        "' Adapted from simoneluconi/magiclantern-eosr (GPL-2.0) and lclevy/cbasic_examples.\n"
        "\n"
        f"dim expectedSig     = 0x{R5_FW_SIGNATURE:08X}\n"
        f"dim sigLen          = 0x{R5_SIGNATURE_WORDS:X}\n"
        f"dim pRomBaseAddress = 0x{R5_MAIN_START:08X}\n"
        f"dim pBootInfo       = 0x{R5_BOOTINFO_VA:08X}\n"
        "\n"
        "private sub compute_signature()\n"
        "  p = pRomBaseAddress\n"
        "  c = 0\n"
        "\n"
        "  For i = 0 To (sigLen - 1)\n"
        "    c = c + *p\n"
        "    p = p + 4\n"
        "  Next\n"
        "\n"
        "  compute_signature = c\n"
        "end sub\n"
        "\n"
        "private sub Initialize()\n"
        f'  fileName = "B:/{BOOTFLAG_FILE_NAME}"\n'
        "  RemoveFile(fileName)\n"
        "  f = OpenFileCREAT(fileName)\n"
        "  CloseFile(f)\n"
        "  f = OpenFileWR(fileName)\n"
        "\n"
        f'  WriteFileString(f, "action: {action}\\n")\n'
        "  sign = compute_signature()\n"
        '  WriteFileString(f, "fw signature: 0x%08x (expected 0x%08x)\\n", sign, expectedSig)\n'
        "\n"
        "  if sign = expectedSig Then\n"
        f"    {proc_name}()\n"
        f'    WriteFileString(f, "{proc_name}() called\\n")\n'
        "    p = pBootInfo\n"
        "    vMain = *p\n"
        "    p = p + 4\n"
        "    vBoot = *p\n"
        "    p = p + 8\n"
        "    vFirm = *p\n"
        "    p = p + 24\n"
        "    vAlt = *p\n"
        '    WriteFileString(f, "bootinfo main_firm: 0x%08x\\n", vMain)\n'
        '    WriteFileString(f, "bootinfo boot_disk: 0x%08x\\n", vBoot)\n'
        '    WriteFileString(f, "bootinfo firmware: 0x%08x\\n", vFirm)\n'
        '    WriteFileString(f, "bootinfo alt_path: 0x%08x\\n", vAlt)\n'
        "  else\n"
        '    WriteFileString(f, "signature mismatch, boot flag NOT changed\\n")\n'
        "  end if\n"
        "\n"
        "  CloseFile(f)\n"
        "end sub\n"
    ).encode("ascii")


DUMP_SCRIPT = b"private sub Initialize()\n  SaveAllRomImageToFile()\nend sub\n"
ENABLE_BOOTDISK_SCRIPT = _r5_bootdisk_script("enable", "EnableBootDisk", "Enable BootDisk")
DISABLE_BOOTDISK_SCRIPT = _r5_bootdisk_script("disable", "DisableBootDisk", "Disable BootDisk")

# Address-free scripts for untested cameras (test mode): never dereference R5 ROM addresses or hardcode B:/.
UNTESTED_ENABLE_BOOTDISK_SCRIPT = (
    b"private sub Initialize()\n  EnableBootDisk()\n  SaveAllRomImageToFile()\nend sub\n"
)
UNTESTED_DISABLE_BOOTDISK_SCRIPT = (
    b"private sub Initialize()\n  DisableBootDisk()\n  SaveAllRomImageToFile()\nend sub\n"
)

SCRIPTS = {
    "dump": DUMP_SCRIPT,
    "enable_bootdisk": ENABLE_BOOTDISK_SCRIPT,
    "disable_bootdisk": DISABLE_BOOTDISK_SCRIPT,
}

UNTESTED_SCRIPTS = {
    "dump": DUMP_SCRIPT,
    "enable_bootdisk": UNTESTED_ENABLE_BOOTDISK_SCRIPT,
    "disable_bootdisk": UNTESTED_DISABLE_BOOTDISK_SCRIPT,
}

# Code regions outside the builder's contracts that establish BootInfo/IsScriptMode semantics for R5 2.2.1.
WIZARD_FINGERPRINTS = {
    "bootinfo_procs_registration": (
        0xE0B38CD4,
        0xE0B390F0,
        "cba2edcb039009605fbc3f9a1c6560f6605da65950af219122feecca5c0f518b",
    ),
    "loader_bootdisk_gate": (
        0xE00068C0,
        0xE0006940,
        "35db5bc4975dd55567127724250b2491428258dedccacac77064aca985830cd2",
    ),
    "loader_bootinfo_copy": (
        0xE0006FC4,
        0xE0007038,
        "c22c6119c7ee27880f47780b419f3acb4b6fa22170e9de22d18072cf1f91f50a",
    ),
    "sd_is_script_mode": (
        0xE06F73DC,
        0xE06F74B6,
        "6094bb8acdb36b4c3a78a7a31b723608610cb05e92439d9d99064eb9a5c89145",
    ),
}

DEFAULT_DUMP_ROOT = Path.home() / ".r5-build-assistant" / "rom-dumps"
DEFAULT_BOOTFLAG_ROOT = Path.home() / ".r5-build-assistant" / "bootflag-results"
GANG1_RE = re.compile(r"^gang1([0-9]{2,3})\.bin$", re.IGNORECASE)
_ACTION_RE = re.compile(r"^action:\s*(enable|disable)$")
_SIG_RE = re.compile(r"^fw signature:\s*0x([0-9a-fA-F]{8})\s*\(expected\s*0x([0-9a-fA-F]{8})\)$")
_BOOTINFO_LINE_RE = re.compile(r"^bootinfo\s+(main_firm|boot_disk|firmware|alt_path):\s*0x([0-9a-fA-F]{8})$")


class CBasicError(Exception):
    """A Canon Basic staging, verification, or dump collection refusal."""

    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code


@dataclass(frozen=True)
class BootInfoFacts:
    state: str  # "enabled", "disabled", or "unverified"
    boot_disk_raw: int | None
    rom_sha256: str
    block_hex: str
    before_compared: bool = False
    before_sha256: str | None = None
    changed_bytes: int | None = None
    changed_ranges: int | None = None
    first_diff_offset: int | None = None
    size_changed: bool = False


@dataclass(frozen=True)
class StagedCard:
    task: str
    card_root: Path
    backup_dir: Path
    baseline_gang1: dict[str, str]
    script_req_sha256: str
    extend_m_sha256: str
    messages: list[str]


@dataclass(frozen=True)
class ReturnedDump:
    card_file: Path
    local_path: Path
    sha256: str
    rom_summary: dict
    bootinfo: BootInfoFacts
    cleaned_files: list[str]
    messages: list[str]


@dataclass(frozen=True)
class BootFlagResult:
    action: str  # "enable" or "disable"
    outcome: str  # "enabled", "disabled", "mismatch", "unconfirmed_enable", "unconfirmed_disable"
    fw_signature: int
    expected_signature: int
    called: bool
    boot_disk_raw: int | None
    main_firm_raw: int | None
    firmware_raw: int | None
    alt_path_raw: int | None
    sha256: str
    raw_text: str


@dataclass(frozen=True)
class ReturnedBootFlag:
    card_file: Path
    local_path: Path
    sha256: str
    result: BootFlagResult
    cleaned_files: list[str]
    messages: list[str]


def _sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _u32(data: bytes, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def _stat_regular_rom(path: Path, *, min_bytes: int, max_bytes: int) -> int:
    """Validate that path is a regular non-symlink file within [min_bytes, max_bytes]."""
    p = Path(path)
    st = os.lstat(p)
    if stat.S_ISLNK(st.st_mode):
        raise CBasicError("symlink_refused", message("{file} is a symbolic link; refusing it.", file=p.name))
    if not stat.S_ISREG(st.st_mode):
        raise CBasicError("not_regular_file", message("{file} is not a regular file.", file=p.name))
    if min_bytes == max_bytes:
        if st.st_size != min_bytes:
            raise CBasicError("rom_length", message("{file} must be exactly {expected:,} bytes, got {actual:,}.",
                file=p.name, expected=min_bytes, actual=st.st_size))
    elif st.st_size < min_bytes or st.st_size > max_bytes:
        raise CBasicError("rom_length", message(
            "{file} must be between {min_mib} MiB and {max_mib} MiB, got {actual:,} bytes.",
            file=p.name, min_mib=min_bytes // (1024 * 1024), max_mib=max_bytes // (1024 * 1024), actual=st.st_size))
    return st.st_size


def _open_regular_readonly(path: Path):
    """Open path read-only without following symlinks and verify the opened descriptor is a regular file."""
    flags = os.O_RDONLY | getattr(os, "O_NOFOLLOW", 0) | getattr(os, "O_BINARY", 0)
    fd = os.open(path, flags)
    try:
        st = os.fstat(fd)
        if not stat.S_ISREG(st.st_mode):
            raise CBasicError("not_regular_file", message("{file} is not a regular file.", file=path.name))
    except BaseException:
        os.close(fd)
        raise
    return os.fdopen(fd, "rb")


def _stream_sha256(path: Path, *, limit: int) -> tuple[str, int]:
    """Stream-hash a regular non-symlink file, refusing growth past limit."""
    p = Path(path)
    st = os.lstat(p)
    if stat.S_ISLNK(st.st_mode):
        raise CBasicError("symlink_refused", message("{file} is a symbolic link; refusing it.", file=p.name))
    if not stat.S_ISREG(st.st_mode):
        raise CBasicError("not_regular_file", message("{file} is not a regular file.", file=p.name))
    if st.st_size > limit:
        raise CBasicError("rom_length", message("{file} is larger than {limit:,} bytes.", file=p.name, limit=limit))
    h = hashlib.sha256()
    total = 0
    with _open_regular_readonly(p) as f:
        while True:
            chunk = f.read(_STREAM_CHUNK)
            if not chunk:
                break
            total += len(chunk)
            if total > limit:
                raise CBasicError("rom_length", message("{file} grew past {limit:,} bytes while reading.",
                    file=p.name, limit=limit))
            h.update(chunk)
    return h.hexdigest(), total


def _diff_files(before_path: Path, after_path: Path, *, expected_size: int) -> tuple[int, int, int | None]:
    """Stream-compare two equal-sized files; return (changed_bytes, changed_ranges, first_diff_offset)."""
    changed_bytes = 0
    changed_ranges = 0
    first_diff: int | None = None
    in_diff = False
    offset = 0
    with _open_regular_readonly(before_path) as fb, _open_regular_readonly(after_path) as fa:
        while True:
            cb = fb.read(_STREAM_CHUNK)
            ca = fa.read(_STREAM_CHUNK)
            if len(cb) != len(ca):
                raise CBasicError("rom_changed", "A firmware copy changed size while comparing.")
            if not cb:
                break
            if cb == ca:
                in_diff = False
                offset += len(cb)
                continue
            for pos in range(0, len(cb), _DIFF_SLICE):
                sb = cb[pos : pos + _DIFF_SLICE]
                sa = ca[pos : pos + _DIFF_SLICE]
                if sb == sa:
                    in_diff = False
                    continue
                for i, (bb, ba) in enumerate(zip(sb, sa)):
                    if bb != ba:
                        changed_bytes += 1
                        if first_diff is None:
                            first_diff = offset + pos + i
                        if not in_diff:
                            changed_ranges += 1
                            in_diff = True
                    else:
                        in_diff = False
            offset += len(cb)
    if offset != expected_size:
        raise CBasicError("rom_changed", "A firmware copy changed size while comparing.")
    return changed_bytes, changed_ranges, first_diff


def _copy_file_verified(
    src: Path,
    dest_dir: Path,
    stem: str,
    *,
    expected_bytes: int,
    expected_sha256: str,
    limit: int,
    suffix: str = ".bin",
) -> Path:
    """Atomically stream-copy src into dest_dir (mode 0600) and verify SHA-256 readback."""
    dest_dir = Path(dest_dir)
    dest_dir.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    local_path = _unique_path(dest_dir, f"{stamp}-{stem}-{expected_sha256[:12]}{suffix}")
    temp = dest_dir / f".{local_path.name}.{secrets.token_hex(4)}.tmp"
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    fd = os.open(temp, flags, 0o600)
    created = True
    try:
        h = hashlib.sha256()
        copied = 0
        with os.fdopen(fd, "wb") as out_f, _open_regular_readonly(src) as in_f:
            while True:
                chunk = in_f.read(_STREAM_CHUNK)
                if not chunk:
                    break
                copied += len(chunk)
                if copied > limit:
                    raise CBasicError("copy_verify_failed", "Source firmware dump grew while copying.")
                out_f.write(chunk)
                h.update(chunk)
            out_f.flush()
            os.fsync(out_f.fileno())
        if copied != expected_bytes or h.hexdigest() != expected_sha256:
            raise CBasicError("copy_verify_failed", "Source firmware dump changed while copying.")
        temp_sha, temp_size = _stream_sha256(temp, limit=limit)
        if temp_sha != expected_sha256 or temp_size != expected_bytes:
            raise CBasicError("copy_verify_failed", "Local copy of the ROM dump did not read back with the expected SHA-256.")
        os.replace(temp, local_path)
        created = False
    finally:
        if created:
            try:
                os.unlink(temp)
            except FileNotFoundError:
                pass
    final_sha, final_size = _stream_sha256(local_path, limit=limit)
    if final_sha != expected_sha256 or final_size != expected_bytes:
        raise CBasicError("copy_verify_failed", message("Saved ROM dump at {path} failed final readback verification.", path=local_path))
    return local_path


def _unique_path(directory: Path, filename: str) -> Path:
    directory.mkdir(parents=True, exist_ok=True)
    stem, suffix = os.path.splitext(filename)
    for n in range(1, 1000):
        candidate = directory / (filename if n == 1 else f"{stem}-{n}{suffix}")
        if not candidate.exists():
            return candidate
    raise CBasicError("backup_collision", message("Could not choose a new filename for {filename} in {directory}.",
        filename=filename, directory=directory))


def _write_backup(backup_dir: Path, name: str, data: bytes) -> Path:
    expected = _sha256(data)
    dest = _unique_path(backup_dir, f"{name}-{expected[:12]}")
    with open(dest, "xb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    if _sha256(card._read_file(dest, limit=max(len(data), 1))) != expected:
        raise CBasicError("backup_verify_failed", message("The backup at {backup} did not read back correctly.", backup=dest))
    return dest


def _check_card_dir(card_root: Path) -> Path:
    root = Path(card_root)
    if not root.is_dir():
        raise CBasicError("card_refused", message("{folder} is not a folder.", folder=root))
    resolved = root.resolve()
    protected = card.protected_location(
        resolved, windows=os.name == "nt", home=Path.home().resolve(), environ=os.environ
    )
    if protected:
        raise CBasicError("card_refused", protected)
    return resolved


def inspect_bootinfo(
    rom_bytes: bytes,
    *,
    before_bytes: bytes | None = None,
    fingerprints: Mapping[str, tuple[int, int, str]] | None = None,
) -> BootInfoFacts:
    """Verify wizard BootInfo/loader/IsScriptMode fingerprints, loader invariants, and BootDisk state."""
    if len(rom_bytes) != ROM_BYTES:
        raise CBasicError("rom_length", message("ROM dump must be exactly {expected:,} bytes, got {actual:,}.",
            expected=ROM_BYTES, actual=len(rom_bytes)))
    fps = WIZARD_FINGERPRINTS if fingerprints is None else fingerprints
    mismatches = []
    for name, (start_va, end_va, expected) in fps.items():
        got = _sha256(rom_bytes[start_va - ROM_BASE : end_va - ROM_BASE])
        if got != expected:
            mismatches.append(message("{region} (got {actual}..., expected {expected}...)",
                region=name, actual=got[:12], expected=expected[:12]))
    if mismatches:
        raise CBasicError(
            "wizard_fingerprint_mismatch",
            message("Wizard BootInfo/script fingerprints do not match EOS R5 2.2.1: {details}", details=joined("; ", mismatches)),
        )

    blk = rom_bytes[BOOTINFO_OFFSET : BOOTINFO_OFFSET + BOOTINFO_BYTES]
    failures = []
    if _u32(blk, 0x00) != 0:
        failures.append(message("+0x00 main_firm is 0x{value:08X}, expected 0x00000000", value=_u32(blk, 0x00)))
    if _u32(blk, 0x0C) != 0xFFFFFFFF:
        failures.append(message("+0x0C firmware is 0x{value:08X}, expected 0xFFFFFFFF", value=_u32(blk, 0x0C)))
    if blk[0x10:0x20] != b"\xff" * 16:
        failures.append("+0x10..+0x1F loader flags are not all 0xFF")
    if _u32(blk, 0x24) != 0xFFFFFFFF:
        failures.append(message("+0x24 alt_path is 0x{value:08X}, expected 0xFFFFFFFF", value=_u32(blk, 0x24)))
    if failures:
        raise CBasicError("bootinfo_invariant", message("Unexpected BootInfo invariants: {details}", details=joined("; ", failures)))

    bd = _u32(blk, 0x04)
    if bd == 0xFFFFFFFF:
        state = "enabled"
    elif bd == 0x00000000:
        state = "disabled"
    else:
        raise CBasicError(
            "unexpected_bootdisk_value",
            message("BootInfo +0x04 has unexpected value 0x{value:08X} (expected 0x00000000 or 0xFFFFFFFF).",
                value=bd),
        )

    before_compared = False
    before_sha = None
    if before_bytes is not None:
        before = inspect_bootinfo(before_bytes, fingerprints=fps)
        before_blk = before_bytes[BOOTINFO_OFFSET : BOOTINFO_OFFSET + BOOTINFO_BYTES]
        if blk[:4] != before_blk[:4] or blk[8:BOOTINFO_LOADER_BYTES] != before_blk[8:BOOTINFO_LOADER_BYTES]:
            raise CBasicError(
                "bootinfo_unexpected_diff",
                "BootInfo bytes outside +0x04..+0x07 differed between the before and after ROM dumps.",
            )
        before_compared = True
        before_sha = before.rom_sha256

    return BootInfoFacts(
        state=state,
        boot_disk_raw=bd,
        rom_sha256=_sha256(rom_bytes),
        block_hex=blk.hex(),
        before_compared=before_compared,
        before_sha256=before_sha,
    )


def inspect_untested_dump(
    after_path: Path,
    *,
    before_path: Path | None = None,
) -> BootInfoFacts:
    """Hash an untested camera's firmware dump and optionally byte-diff it against an earlier dump.

    Never reads R5 2.2.1's fixed BootInfo offset (0x3FF8004) and never claims BootDisk is enabled or disabled.
    """
    after = Path(after_path)
    _stat_regular_rom(after, min_bytes=MIN_UNTESTED_ROM_BYTES, max_bytes=MAX_UNTESTED_ROM_BYTES)
    after_sha, after_size = _stream_sha256(after, limit=MAX_UNTESTED_ROM_BYTES)
    if after_size < MIN_UNTESTED_ROM_BYTES:
        raise CBasicError("rom_length", message(
            "{file} must be between {min_mib} MiB and {max_mib} MiB, got {actual:,} bytes.",
            file=after.name, min_mib=MIN_UNTESTED_ROM_BYTES // (1024 * 1024),
            max_mib=MAX_UNTESTED_ROM_BYTES // (1024 * 1024), actual=after_size))

    if before_path is None:
        return BootInfoFacts(
            state="unverified",
            boot_disk_raw=None,
            rom_sha256=after_sha,
            block_hex="",
            before_compared=False,
            before_sha256=None,
        )

    before = Path(before_path)
    _stat_regular_rom(before, min_bytes=MIN_UNTESTED_ROM_BYTES, max_bytes=MAX_UNTESTED_ROM_BYTES)
    before_sha, before_size = _stream_sha256(before, limit=MAX_UNTESTED_ROM_BYTES)
    if before_size != after_size:
        return BootInfoFacts(
            state="unverified",
            boot_disk_raw=None,
            rom_sha256=after_sha,
            block_hex="",
            before_compared=True,
            before_sha256=before_sha,
            size_changed=True,
        )

    changed_bytes, changed_ranges, first_diff = _diff_files(before, after, expected_size=after_size)
    return BootInfoFacts(
        state="unverified",
        boot_disk_raw=None,
        rom_sha256=after_sha,
        block_hex="",
        before_compared=True,
        before_sha256=before_sha,
        changed_bytes=changed_bytes,
        changed_ranges=changed_ranges,
        first_diff_offset=first_diff,
        size_changed=False,
    )


def describe_untested_bootinfo(facts: BootInfoFacts) -> str:
    """Plain-language summary of an untested camera's BootDisk readback (never claims enabled/disabled)."""
    if facts.before_compared:
        if facts.size_changed:
            return ("Not verified: the returned copy has a different size from the earlier copy. "
                    "This app only checks BootInfo on the EOS R5 (2.2.1).")
        if facts.changed_bytes == 0:
            return ("Not verified: no bytes changed compared to the earlier firmware copy. "
                    "The camera may not have changed BootDisk, or the setting may not be in this copy.")
        return message(
            "Not verified: {changed_bytes:,} byte(s) changed in {changed_ranges} region(s) compared to the "
            "earlier copy (first change at 0x{offset:X}). This app cannot confirm whether that is the "
            "BootDisk setting on your camera, because it only checks BootInfo on the EOS R5 (2.2.1).",
            changed_bytes=facts.changed_bytes,
            changed_ranges=facts.changed_ranges,
            offset=facts.first_diff_offset,
        )
    return ("Not verified: saved the firmware copy, but this app cannot check the BootDisk setting on "
            "your camera because it only checks BootInfo on the EOS R5 (2.2.1).")


def scan_gang1_files(card_root: Path, *, exact_size: bool = True) -> list[Path]:
    """Return regular gang1NN.bin files at the top of card_root, sorted by numeric index.

    When exact_size is True (EOS R5 2.2.1), requires exact 64 MiB (ROM_BYTES).
    When exact_size is False (untested cameras), accepts 1 MiB to 256 MiB.
    """
    root = Path(card_root)
    matches: list[tuple[int, str, Path]] = []
    for entry in root.iterdir():
        m = GANG1_RE.fullmatch(entry.name)
        if not m:
            continue
        st = os.lstat(entry)
        if stat.S_ISLNK(st.st_mode):
            raise CBasicError("symlink_refused", message("{file} on the card is a symbolic link; refusing it.", file=entry.name))
        if not stat.S_ISREG(st.st_mode):
            continue
        size_ok = (st.st_size == ROM_BYTES) if exact_size else (MIN_UNTESTED_ROM_BYTES <= st.st_size <= MAX_UNTESTED_ROM_BYTES)
        if size_ok:
            matches.append((int(m.group(1)), entry.name.casefold(), entry))
    matches.sort(key=lambda item: (item[0], item[1]))
    return [item[2] for item in matches]


def _write_card_file(root: Path, filename: str, content: bytes, backup_dir: Path, messages: list[str]) -> None:
    expected_sha = _sha256(content)
    matches = sorted(p for p in root.iterdir() if p.name.casefold() == filename.casefold())
    if len(matches) > 1:
        raise CBasicError(
            "ambiguous_file",
            message("More than one {filename} spelling exists on the card: {names}",
                    filename=filename, names=", ".join(p.name for p in matches)),
        )
    existing = matches[0] if matches else None
    existing_sha: str | None = None
    if existing is not None:
        st = os.lstat(existing)
        if not stat.S_ISREG(st.st_mode):
            raise CBasicError("not_regular_file", message("{file} on the card is not a regular file.", file=existing.name))
        old = card._read_file(existing, limit=MAX_SCRIPT_BYTES)
        existing_sha = _sha256(old)
        if existing_sha == expected_sha:
            messages.append(message("{file} on the card already has the exact expected bytes.", file=existing.name))
            return
        backup = _write_backup(backup_dir, existing.name, old)
        messages.append(message("Backed up existing {file} to {backup}.", file=existing.name, backup=backup))

    target = existing if existing is not None else root / filename
    temp = root / f"{card.TEMP_PREFIX}{secrets.token_hex(4).upper()}{card.TEMP_SUFFIX}"
    flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL | getattr(os, "O_BINARY", 0)
    fd = os.open(temp, flags, 0o644)
    created = True
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(content)
            f.flush()
            os.fsync(f.fileno())
        if _sha256(card._read_file(temp, limit=MAX_SCRIPT_BYTES)) != expected_sha:
            raise CBasicError("write_verify_failed", message("Temporary copy for {file} did not read back correctly.", file=filename))
        now_matches = sorted(p for p in root.iterdir() if p.name.casefold() == filename.casefold())
        if existing is None:
            if now_matches:
                raise CBasicError("card_changed", message("{file} appeared on the card during staging.", file=filename))
        elif now_matches != [existing] or _sha256(card._read_file(existing, limit=MAX_SCRIPT_BYTES)) != existing_sha:
            raise CBasicError("card_changed", message("{file} on the card changed during staging.", file=existing.name))
        os.replace(temp, target)
        created = False
    finally:
        if created:
            try:
                os.unlink(temp)
            except FileNotFoundError:
                pass
    if _sha256(card._read_file(target, limit=MAX_SCRIPT_BYTES)) != expected_sha:
        raise CBasicError("write_verify_failed", message("{file} on the card did not read back with the expected SHA-256.", file=target.name))
    messages.append(message("Staged and verified {file} ({size} bytes, SHA-256 {digest}...).",
        file=target.name, size=len(content), digest=expected_sha[:12]))


def parse_bootflag_result(
    raw: bytes,
    *,
    expected_action: str | None = None,
    expected_signature: int = R5_FW_SIGNATURE,
) -> BootFlagResult:
    """Strictly parse a B:/BOOTFLAG.TXT result file produced by an R5 2.2.1 BootDisk script.

    Refuses empty, binary, truncated, contradictory, or invariant-failing files. A line saying
    EnableBootDisk()/DisableBootDisk() was called is never enough on its own: all four BootInfo
    readback words (+0x00, +0x04, +0x0C, +0x24) must be present and valid.
    """
    if not raw:
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT is empty; the camera script did not finish writing it.")
    if len(raw) > MAX_BOOTFLAG_BYTES:
        raise CBasicError("bootflag_invalid", message(
            "BOOTFLAG.TXT is unexpectedly large ({size:,} bytes); refusing it.", size=len(raw)))
    if b"\x00" in raw:
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT contains binary data and appears damaged.")
    try:
        text = raw.decode("ascii")
    except UnicodeDecodeError as exc:
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT is not plain ASCII text and appears damaged.") from exc

    normalized = text.replace("\r\n", "\n").replace("\r", "\n")
    lines = normalized.split("\n")
    while lines and lines[-1] == "":
        lines.pop()
    if len(lines) < 3 or any(line == "" for line in lines):
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT is incomplete or damaged.")

    m_action = _ACTION_RE.fullmatch(lines[0].strip())
    if not m_action:
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT is missing a valid action line.")
    action = m_action.group(1)
    if expected_action is not None and action != expected_action:
        raise CBasicError(
            "bootflag_action_mismatch",
            message("BOOTFLAG.TXT is for '{found}', not '{expected}'. Run the newly prepared card in the camera first.",
                    found=action, expected=expected_action),
        )

    m_sig = _SIG_RE.fullmatch(lines[1].strip())
    if not m_sig:
        raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT is missing a valid firmware signature line.")
    found_sig = int(m_sig.group(1), 16)
    file_expected_sig = int(m_sig.group(2), 16)
    if file_expected_sig != expected_signature:
        raise CBasicError(
            "bootflag_invalid",
            message("BOOTFLAG.TXT checked for unexpected signature 0x{actual:08X} (expected 0x{expected:08X} for EOS R5 2.2.1).",
                    actual=file_expected_sig, expected=expected_signature),
        )

    sha = _sha256(raw)
    status_line = lines[2].strip()
    if found_sig != expected_signature:
        if len(lines) != 3 or status_line != "signature mismatch, boot flag NOT changed":
            raise CBasicError("bootflag_invalid", "BOOTFLAG.TXT has contradictory lines after a firmware signature mismatch.")
        return BootFlagResult(
            action=action,
            outcome="mismatch",
            fw_signature=found_sig,
            expected_signature=file_expected_sig,
            called=False,
            boot_disk_raw=None,
            main_firm_raw=None,
            firmware_raw=None,
            alt_path_raw=None,
            sha256=sha,
            raw_text=normalized,
        )

    expected_call = "EnableBootDisk() called" if action == "enable" else "DisableBootDisk() called"
    if status_line != expected_call:
        raise CBasicError("bootflag_invalid", message(
            "BOOTFLAG.TXT did not report '{expected}'; the file appears damaged.", expected=expected_call))
    if len(lines) != 7:
        raise CBasicError(
            "bootflag_invalid",
            "BOOTFLAG.TXT is incomplete: BootInfo readback values are missing, so the result cannot be confirmed.",
        )

    expected_fields = ("main_firm", "boot_disk", "firmware", "alt_path")
    values: dict[str, int] = {}
    for line, want_field in zip(lines[3:7], expected_fields):
        m_bi = _BOOTINFO_LINE_RE.fullmatch(line.strip())
        if not m_bi or m_bi.group(1) != want_field:
            raise CBasicError("bootflag_invalid", message(
                "BOOTFLAG.TXT is damaged: expected a 'bootinfo {field}' readback line.", field=want_field))
        values[want_field] = int(m_bi.group(2), 16)

    failures = []
    if values["main_firm"] != 0x00000000:
        failures.append(message("+0x00 main_firm is 0x{value:08X}, expected 0x00000000", value=values["main_firm"]))
    if values["firmware"] != 0xFFFFFFFF:
        failures.append(message("+0x0C firmware is 0x{value:08X}, expected 0xFFFFFFFF", value=values["firmware"]))
    if values["alt_path"] != 0xFFFFFFFF:
        failures.append(message("+0x24 alt_path is 0x{value:08X}, expected 0xFFFFFFFF", value=values["alt_path"]))
    if failures:
        raise CBasicError("bootinfo_invariant", message("Unexpected BootInfo invariants: {details}", details=joined("; ", failures)))

    bd = values["boot_disk"]
    if bd not in (0xFFFFFFFF, 0x00000000):
        raise CBasicError(
            "unexpected_bootdisk_value",
            message("BootInfo +0x04 has unexpected value 0x{value:08X} (expected 0x00000000 or 0xFFFFFFFF).", value=bd),
        )

    if action == "enable":
        outcome = "enabled" if bd == 0xFFFFFFFF else "unconfirmed_enable"
    else:
        outcome = "disabled" if bd == 0x00000000 else "unconfirmed_disable"

    return BootFlagResult(
        action=action,
        outcome=outcome,
        fw_signature=found_sig,
        expected_signature=file_expected_sig,
        called=True,
        boot_disk_raw=bd,
        main_firm_raw=values["main_firm"],
        firmware_raw=values["firmware"],
        alt_path_raw=values["alt_path"],
        sha256=sha,
        raw_text=normalized,
    )


def describe_bootflag_result(result: BootFlagResult) -> str:
    """Plain-language summary of a parsed BOOTFLAG.TXT result."""
    if result.outcome == "enabled":
        return message(
            "Firmware 2.2.1 confirmed (signature 0x{found:08X}). Card startup (BootDisk) is ON "
            "(BootInfo +0x04 = 0xFFFFFFFF).",
            found=result.fw_signature,
        )
    if result.outcome == "disabled":
        return message(
            "Firmware 2.2.1 confirmed (signature 0x{found:08X}). Card startup (BootDisk) is OFF "
            "(BootInfo +0x04 = 0x00000000). Mods will not start until you turn it on again.",
            found=result.fw_signature,
        )
    if result.outcome == "mismatch":
        return message(
            "Wrong camera firmware: found signature 0x{found:08X}, expected 0x{expected:08X} for EOS R5 2.2.1. "
            "Card startup (BootDisk) was NOT changed.",
            found=result.fw_signature,
            expected=result.expected_signature,
        )
    if result.outcome == "unconfirmed_enable":
        return message(
            "EnableBootDisk() ran on firmware 2.2.1 (0x{found:08X}), but BootInfo +0x04 still reads 0x{value:08X}. "
            "Card startup could NOT be confirmed as on.",
            found=result.fw_signature,
            value=result.boot_disk_raw,
        )
    return message(
        "DisableBootDisk() ran on firmware 2.2.1 (0x{found:08X}), but BootInfo +0x04 still reads 0x{value:08X}. "
        "Card startup could NOT be confirmed as off.",
        found=result.fw_signature,
        value=result.boot_disk_raw,
    )


def inspect_bootflag_file(
    path: Path,
    *,
    expected_action: str | None = None,
    expected_signature: int = R5_FW_SIGNATURE,
) -> BootFlagResult:
    """Read a regular non-symlink BOOTFLAG.TXT file and parse it strictly."""
    p = Path(path)
    st = os.lstat(p)
    if stat.S_ISLNK(st.st_mode):
        raise CBasicError("symlink_refused", message("{file} is a symbolic link; refusing it.", file=p.name))
    if not stat.S_ISREG(st.st_mode):
        raise CBasicError("bootflag_invalid", message("{file} is not a regular file.", file=p.name))
    if st.st_size > MAX_BOOTFLAG_BYTES:
        raise CBasicError("bootflag_invalid", message(
            "BOOTFLAG.TXT is unexpectedly large ({size:,} bytes); refusing it.", size=st.st_size))
    with _open_regular_readonly(p) as f:
        raw = f.read(MAX_BOOTFLAG_BYTES + 1)
    return parse_bootflag_result(raw, expected_action=expected_action, expected_signature=expected_signature)


def _clear_stale_bootflag(root: Path, backup_dir: Path, messages: list[str]) -> list[str]:
    """Back up and remove any existing BOOTFLAG.TXT before staging a new R5 BootDisk card."""
    matches = sorted(p for p in root.iterdir() if p.name.casefold() == BOOTFLAG_FILE_NAME.casefold())
    if len(matches) > 1:
        raise CBasicError(
            "ambiguous_file",
            message("More than one {filename} spelling exists on the card: {names}",
                    filename=BOOTFLAG_FILE_NAME, names=", ".join(p.name for p in matches)),
        )
    cleared: list[str] = []
    for entry in matches:
        st = os.lstat(entry)
        if stat.S_ISLNK(st.st_mode):
            raise CBasicError("symlink_refused", message("{file} on the card is a symbolic link; refusing it.", file=entry.name))
        if not stat.S_ISREG(st.st_mode):
            raise CBasicError("not_regular_file", message("{file} on the card is not a regular file.", file=entry.name))
        if st.st_size <= MAX_SCRIPT_BYTES:
            old = card._read_file(entry, limit=MAX_SCRIPT_BYTES)
            backup = _write_backup(backup_dir, entry.name, old)
            messages.append(message("Backed up previous {file} to {backup} and cleared it from the card.",
                file=entry.name, backup=backup))
        entry.unlink()
        cleared.append(entry.name)
    return cleared


def stage_script_files(
    card_root: Path,
    task: str,
    backup_dir: Path,
    *,
    confirmed_warnings: Collection[str] = (),
    exact_size: bool = True,
    strict_target: bool | None = None,
) -> StagedCard:
    """Back up any existing script files and atomically stage script.req + extend.m for task."""
    if task not in SCRIPTS:
        raise ValueError(f"unknown Canon Basic task {task!r}")
    strict = exact_size if strict_target is None else bool(strict_target)
    uses_bootflag_only = strict and task in ("enable_bootdisk", "disable_bootdisk")
    script_bytes = SCRIPTS[task] if strict else UNTESTED_SCRIPTS[task]

    info = card.inspect_card(card_root)
    if info.errors:
        raise CBasicError("card_refused", joined(" ", info.errors))
    if info.existing is not None:
        raise CBasicError(
            "autoexec_present",
            message("{name} is on this card. Remove or back up AUTOEXEC.BIN first so a BootDisk-enabled camera "
                "boots normal Canon firmware during Canon Basic steps.",
                name=info.existing.name),
        )
    unconfirmed = [w for w in info.warnings if w not in confirmed_warnings]
    if unconfirmed:
        raise card.NeedsConfirmation(joined(" ", unconfirmed))
    try:
        free_bytes = shutil.disk_usage(info.root).free
    except OSError as exc:
        raise CBasicError("free_space_unknown", message("Could not check free space on {folder}: {error}", folder=info.root, error=exc)) from exc
    min_free = MIN_BOOTFLAG_FREE_BYTES if uses_bootflag_only else MIN_FREE_BYTES
    if free_bytes < min_free:
        if uses_bootflag_only:
            raise CBasicError(
                "insufficient_free_space",
                message("Need at least 1 MiB free on the card for BOOTFLAG.TXT (only {free:.1f} MiB free).",
                    free=free_bytes / (1024 * 1024)),
            )
        raise CBasicError(
            "insufficient_free_space",
            message("Need at least 300 MiB free on the card for ROM dumps (only {free:.1f} MiB free).",
                free=free_bytes / (1024 * 1024)),
        )

    backup_dir = Path(backup_dir)
    backup_dir.mkdir(parents=True, exist_ok=True)
    messages: list[str] = []
    baseline_gang1: dict[str, str] = {}
    bootflag_cleared: list[str] = []
    if uses_bootflag_only:
        bootflag_cleared = _clear_stale_bootflag(info.root, backup_dir, messages)
    else:
        scan_limit = ROM_BYTES if exact_size else MAX_UNTESTED_ROM_BYTES
        baseline_gang1 = {
            p.name.casefold(): _stream_sha256(p, limit=scan_limit)[0]
            for p in scan_gang1_files(info.root, exact_size=exact_size)
        }

    _write_card_file(info.root, SCRIPT_REQ_NAME, SCRIPT_REQ_BYTES, backup_dir, messages)
    _write_card_file(info.root, EXTEND_M_NAME, script_bytes, backup_dir, messages)

    req_sha = _sha256(SCRIPT_REQ_BYTES)
    ext_sha = _sha256(script_bytes)
    record = {
        "task": task,
        "strict_target": strict,
        "card_root": str(info.root),
        "baseline_gang1": baseline_gang1,
        "bootflag_cleared": bootflag_cleared,
        "script_req_sha256": req_sha,
        "extend_m_sha256": ext_sha,
    }
    (backup_dir / "cbasic-staged.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    messages.append(card.eject_hint())
    return StagedCard(task, info.root, backup_dir, baseline_gang1, req_sha, ext_sha, messages)


def collect_bootflag_result(
    card_root: Path,
    dest_dir: Path = DEFAULT_BOOTFLAG_ROOT,
    *,
    expected_action: str | None = None,
    expected_signature: int = R5_FW_SIGNATURE,
    clean_scripts: bool = True,
    backup_dir: Path | None = None,
) -> ReturnedBootFlag:
    """Read and strictly validate BOOTFLAG.TXT from a returned R5 2.2.1 card, save a copy, and clean scripts."""
    root = _check_card_dir(card_root)
    matches = sorted(p for p in root.iterdir() if p.name.casefold() == BOOTFLAG_FILE_NAME.casefold())
    if len(matches) > 1:
        raise CBasicError(
            "ambiguous_file",
            message("More than one {filename} spelling exists on the card: {names}",
                    filename=BOOTFLAG_FILE_NAME, names=", ".join(p.name for p in matches)),
        )
    if not matches:
        raise CBasicError(
            "no_bootflag_file",
            "No BOOTFLAG.TXT result file was found on the card: the Canon Basic script did not run. "
            "Check that the card is a FAT32 SDHC card (up to 32 GB) with the SCRIPT marker, any other "
            "memory card was removed, and you pressed Playback then SET once and waited for the card light.",
        )
    chosen = matches[0]
    result = inspect_bootflag_file(chosen, expected_action=expected_action, expected_signature=expected_signature)
    raw_bytes = chosen.stat().st_size
    local_path = _copy_file_verified(
        chosen,
        dest_dir,
        f"bootflag-{result.action}",
        expected_bytes=raw_bytes,
        expected_sha256=result.sha256,
        limit=MAX_BOOTFLAG_BYTES,
        suffix=".txt",
    )
    cleaned = remove_script_files(root, backup_dir or dest_dir) if clean_scripts else []
    messages = [
        describe_bootflag_result(result),
        message("Saved result copy to {path} (SHA-256 {digest}...).", path=local_path, digest=result.sha256[:12]),
    ]
    if cleaned:
        messages.append(message("Removed Canon Basic script file(s) from the card: {files}.", files=", ".join(cleaned)))
    return ReturnedBootFlag(chosen, local_path, result.sha256, result, cleaned, messages)


def remove_script_files(card_root: Path, backup_dir: Path | None = None) -> list[str]:
    """Remove extend.m and script.req from the card root so a stray SET cannot repeat a script."""
    root = _check_card_dir(card_root)
    removed: list[str] = []
    for target_name in (EXTEND_M_NAME, SCRIPT_REQ_NAME):
        matches = sorted(p for p in root.iterdir() if p.name.casefold() == target_name.casefold())
        for entry in matches:
            st = os.lstat(entry)
            if not stat.S_ISREG(st.st_mode):
                continue
            if backup_dir is not None:
                data = card._read_file(entry, limit=MAX_SCRIPT_BYTES)
                _write_backup(Path(backup_dir), entry.name, data)
            entry.unlink()
            removed.append(entry.name)
    return removed


def collect_returned_dump(
    card_root: Path,
    dest_dir: Path = DEFAULT_DUMP_ROOT,
    *,
    baseline_gang1: Mapping[str, str] | None = None,
    require_new: bool = False,
    before_rom: Path | None = None,
    profile: str = "xpan-crop",
    record_indicator: str | None = None,
    options: Mapping[str, str | None] | None = None,
    clean_scripts: bool = True,
    backup_dir: Path | None = None,
    strict_target: bool = True,
    check_bootdisk: bool = False,
) -> ReturnedDump:
    """Find the returned gang1NN.bin dump, verify (or save unchecked in test mode), copy privately, and clean scripts."""
    root = _check_card_dir(card_root)
    read_limit = ROM_BYTES if strict_target else MAX_UNTESTED_ROM_BYTES
    candidates = scan_gang1_files(root, exact_size=strict_target)
    if baseline_gang1 is not None:
        new_files = [
            p
            for p in candidates
            if p.name.casefold() not in baseline_gang1
            or _stream_sha256(p, limit=read_limit)[0] != baseline_gang1[p.name.casefold()]
        ]
        if require_new and not new_files:
            if strict_target:
                raise CBasicError(
                    "no_new_dump",
                    "No new gang1NN.bin dump was found on the card: the Canon Basic script did not run. "
                    "Check that the card is a FAT32 SDHC card (up to 32 GB) with the SCRIPT marker, any CFexpress "
                    "card was removed, and you pressed Playback then SET once and waited for the card light.",
                )
            raise CBasicError(
                "no_new_dump",
                "No new gang1NN.bin dump was found on the card: the Canon Basic script may not have run, "
                "or this camera may not support SaveAllRomImageToFile(). Check that the card is a FAT32 SDHC "
                "card (up to 32 GB) with the SCRIPT marker, any other memory card was removed, and you pressed "
                "Playback then SET once and waited for the card light. If the camera saved a dump under another "
                "filename, choose it directly with 'I already have a firmware copy…'.",
            )
        chosen = new_files[-1] if new_files else (candidates[-1] if candidates else None)
    else:
        chosen = candidates[-1] if candidates else None

    if chosen is None:
        if strict_target:
            raise CBasicError("no_dump_found", "No gang1NN.bin ROM dump (67,108,864 bytes) was found at the top of the card.")
        raise CBasicError(
            "no_dump_found",
            "No gang1NN.bin firmware dump (1 MiB to 256 MiB) was found at the top of the card. "
            "If your camera saved a dump under another filename, choose it directly with 'I already have a firmware copy…'.",
        )

    if not strict_target:
        _stat_regular_rom(chosen, min_bytes=MIN_UNTESTED_ROM_BYTES, max_bytes=MAX_UNTESTED_ROM_BYTES)
        rom_sha, rom_size = _stream_sha256(chosen, limit=MAX_UNTESTED_ROM_BYTES)
        if rom_size < MIN_UNTESTED_ROM_BYTES:
            raise CBasicError("rom_length", message(
                "{file} must be between {min_mib} MiB and {max_mib} MiB, got {actual:,} bytes.",
                file=chosen.name, min_mib=MIN_UNTESTED_ROM_BYTES // (1024 * 1024),
                max_mib=MAX_UNTESTED_ROM_BYTES // (1024 * 1024), actual=rom_size))
        local_path = _copy_file_verified(
            chosen, dest_dir, chosen.stem, expected_bytes=rom_size, expected_sha256=rom_sha, limit=MAX_UNTESTED_ROM_BYTES
        )
        bootinfo = inspect_untested_dump(local_path, before_path=Path(before_rom) if before_rom is not None else None)
        cleaned = remove_script_files(root, backup_dir or dest_dir) if clean_scripts else []
        rom_summary = {"verified": False, "bytes": rom_size, "sha256": rom_sha, "target": None}
        messages = [
            message("Imported {file} ({size:,} bytes, SHA-256 {digest}) to {path}.",
                file=chosen.name, size=rom_size, digest=rom_sha, path=local_path),
            "Not checked: this firmware copy was saved without verifying it, because this app only checks EOS R5 (2.2.1) firmware.",
        ]
        if check_bootdisk or before_rom is not None:
            messages.append(describe_untested_bootinfo(bootinfo))
        if cleaned:
            messages.append(message("Removed Canon Basic script file(s) from the card: {files}.", files=", ".join(cleaned)))
        messages.append("Keep this firmware copy private; never upload or share it.")
        return ReturnedDump(chosen, local_path, rom_sha, rom_summary, bootinfo, cleaned, messages)

    import build

    data = card._read_file(chosen, ROM_BYTES)
    if len(data) != ROM_BYTES:
        raise CBasicError("rom_length", message("{file} must be exactly {expected:,} bytes, got {actual:,}.",
            file=chosen.name, expected=ROM_BYTES, actual=len(data)))

    opts: dict[str, str | None] = dict(options or {})
    if record_indicator is not None and "record_indicator" not in opts:
        opts["record_indicator"] = record_indicator
    try:
        rom_summary = build.check_rom(chosen, profile=profile, **opts)
    except (ValueError, OSError) as exc:
        raise CBasicError("rom_refused", message("{file} was refused by the ROM check: {error}", file=chosen.name, error=exc)) from exc

    before_bytes = card._read_file(Path(before_rom), ROM_BYTES) if before_rom is not None else None
    bootinfo = inspect_bootinfo(data, before_bytes=before_bytes)

    rom_sha = _sha256(data)
    local_path = _copy_file_verified(
        chosen, dest_dir, chosen.stem, expected_bytes=ROM_BYTES, expected_sha256=rom_sha, limit=ROM_BYTES
    )

    cleaned = remove_script_files(root, backup_dir or dest_dir) if clean_scripts else []
    regions = rom_summary["verified_code_regions"] + rom_summary.get("verified_xpan_regions", 0)
    messages = [
        message("Imported {file} ({size:,} bytes, SHA-256 {digest}) to {path}.",
            file=chosen.name, size=len(data), digest=rom_sha, path=local_path),
        message("ROM admission passed for {profile}: {count} fingerprinted regions match.",
            profile=profile, count=regions),
        message("BootInfo check passed: BootDisk is {state} (+0x04 = 0x{value:08X}).",
            state=phrase(bootinfo.state.upper()), value=bootinfo.boot_disk_raw),
    ]
    if bootinfo.before_compared:
        messages.append("Compared 48-byte BootInfo block with previous dump: only +0x04..+0x07 changed.")
    if cleaned:
        messages.append(message("Removed Canon Basic script file(s) from the card: {files}.", files=", ".join(cleaned)))
    messages.append("Keep this ROM dump private; never upload or share it. gang2NN.bin is not needed by the builder.")
    return ReturnedDump(chosen, local_path, rom_sha, rom_summary, bootinfo, cleaned, messages)
