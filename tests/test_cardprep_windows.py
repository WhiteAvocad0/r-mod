"""The Windows card path on any system: WinOps, the elevated helper and its request binding,
against whole-disk image files behind a stand-in for the Win32 layer. Nothing here calls
Windows, starts a process or touches a real disk."""
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tests"))

import cardprep_images as ci
from cardprep import devices, layout, rawio, winelevate, winraw, workflow

VOLUME = "\\\\?\\Volume{4c1b02c1-d990-11dc-99ae-806e6f6e6963}"
COMMAND = ("C:\\Apps\\R Mod Assistant.exe", "--card-helper")
ACCESS_DENIED = 5


class Handle:
    def __init__(self, kind, access):
        self.kind, self.access = kind, access


class FakeWin:
    """Stands in for winraw.Win32Api. The card is a whole-disk image file. Like Windows, it
    refuses unaligned I/O and any write to the disk while the volume is not locked and
    dismounted, and answers the queries with the structures Windows documents."""

    def __init__(self, image: Path, geometry: dict, *, number: int = 2):
        self.image, self.number = image, number
        self.disk_bytes = geometry["disk_bytes"]
        self.offset, self.part_bytes = geometry["start_lba"] * 512, geometry["sectors"] * 512
        self.sector_bytes, self.bus_type, self.removable = 512, 12, True
        self.reported_number = number
        self.vendor, self.product, self.revision, self.serial = "", "SD64G", "0.0", "0x1d731468"
        self.system_disk = 0
        self.extents = None
        self.lock_failures = 0  # how many lock attempts fail; True = all of them
        self.dismount_fails = self.write_protected = False
        self.short_read_at = None  # absolute byte offset whose read comes back short
        self.fail_write = self.short_write = None  # the Nth disk write fails or comes back short
        self.chkdsk = (0, "Windows has scanned the file system and found no problems.\r\n")
        self.chkdsk_raises = None
        self.locked = self.dismounted = False
        self.open_handles: list[Handle] = []
        self.log: list = []
        self.writes: list[int] = []

    def open(self, path, access):
        kind = {"\\\\.\\C:": "system", f"\\\\.\\PhysicalDrive{self.number}": "disk", VOLUME: "volume"}.get(path)
        if kind is None:
            raise OSError(2, f"The system cannot find the file specified: {path}")
        handle = Handle(kind, access)
        self.open_handles.append(handle)
        self.log.append(("open", kind, access))
        return handle

    def close(self, handle):
        self.open_handles.remove(handle)
        if handle.kind == "volume":
            self.locked = False  # Windows releases the lock with the handle
        self.log.append(("close", handle.kind))

    def _descriptor(self):
        header, strings, offsets = 36, b"", []
        for text in (self.vendor, self.product, self.revision, self.serial):
            offsets.append(header + len(strings) if text else 0)
            strings += text.encode() + b"\x00" if text else b""
        return struct.pack("<IIBBBBIIIIII", 36, header + len(strings), 0, 0, int(self.removable), 0, *offsets,
                           self.bus_type, 0) + strings

    def ioctl(self, handle, code, data=b"", out_size=0):
        if code == winraw.IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS:
            extents = [(self.system_disk, 1048576, 10**11)] if handle.kind == "system" else \
                self.extents if self.extents is not None else [(self.number, self.offset, self.part_bytes)]
            return struct.pack("<I4x", len(extents)) + b"".join(struct.pack("<I4xqq", *e) for e in extents)
        if code == winraw.IOCTL_DISK_GET_DRIVE_GEOMETRY_EX:
            return struct.pack("<qIIIIq", self.disk_bytes // (255 * 63 * 512), 11, 255, 63, self.sector_bytes,
                               self.disk_bytes) + bytes(8)
        if code == winraw.IOCTL_STORAGE_GET_DEVICE_NUMBER:
            return struct.pack("<III", 7, self.reported_number, 0)
        if code == winraw.IOCTL_STORAGE_QUERY_PROPERTY:
            assert data == struct.pack("<III", 0, 0, 0)
            return self._descriptor()
        if code == winraw.IOCTL_DISK_IS_WRITABLE:
            if self.write_protected:
                error = OSError(13, "The media is write protected.")
                error.winerror = winraw.ERROR_WRITE_PROTECT
                raise error
            return b""
        assert handle.kind == "volume" and handle.access == "readwrite", "volume control needs the volume handle"
        if code == winraw.FSCTL_LOCK_VOLUME:
            self.log.append("lock")
            if self.lock_failures is True or self.lock_failures > 0:
                if self.lock_failures is not True:
                    self.lock_failures -= 1
                raise OSError(ACCESS_DENIED, "Access is denied.")
            self.locked = True
        elif code == winraw.FSCTL_DISMOUNT_VOLUME:
            assert self.locked, "dismount happens under the lock"
            self.log.append("dismount")
            if self.dismount_fails:
                raise OSError(ACCESS_DENIED, "Access is denied.")
            self.dismounted = True
        elif code == winraw.FSCTL_UNLOCK_VOLUME:
            self.log.append("unlock")
            self.locked = self.dismounted = False
        else:
            raise AssertionError(f"unexpected control code {code:#x}")
        return b""

    def _aligned(self, handle, offset, length):
        assert handle.kind == "disk", "sector I/O goes to the whole disk"
        if offset % self.sector_bytes or length % self.sector_bytes:
            raise OSError(87, "The parameter is incorrect.")

    def read(self, handle, offset, length):
        self._aligned(handle, offset, length)
        assert handle.access in ("read", "readwrite")
        assert self.locked and self.dismounted, "raw reads happen under the volume lock"
        with open(self.image, "rb") as f:
            f.seek(offset)
            data = f.read(length)
        return data[:length // 2] if offset == self.short_read_at else data

    def write(self, handle, offset, data):
        self._aligned(handle, offset, len(data))
        if handle.access != "readwrite" or not (self.locked and self.dismounted):
            raise OSError(ACCESS_DENIED, "Access is denied.")  # Windows blocks writes to a mounted volume
        self.writes.append(offset)
        if len(self.writes) == self.fail_write:
            raise OSError(ACCESS_DENIED, "The request could not be performed because of an I/O device error.")
        if len(self.writes) == self.short_write:
            return 0
        with open(self.image, "r+b") as f:
            f.seek(offset)
            f.write(data)
        return len(data)

    def flush(self, handle):
        assert handle.kind == "disk"

    def system_volume(self):
        return "\\\\.\\C:"

    def run_chkdsk(self, volume, timeout):
        assert not self.open_handles and not self.locked, "chkdsk runs after the card is released"
        self.log.append(("chkdsk", volume))
        if self.chkdsk_raises:
            raise self.chkdsk_raises
        return self.chkdsk

    def sleep(self, seconds):
        self.log.append("sleep")


class Launcher:
    """Stands in for winelevate.launch_elevated: the UAC prompt, then the helper in this process."""

    def __init__(self, api):
        self.api = api
        self.ops: list[str] = []
        self.requests: list[dict] = []
        self.decline: set[str] = set()
        self.before_helper = None  # called with the request folder after the "prompt"
        self.lose_result = False
        self.helper_api_calls = 0

    def __call__(self, argv, timeout):
        assert tuple(argv[:-2]) == COMMAND
        folder, digest = argv[-2:]
        request = json.loads((Path(folder) / winraw.REQUEST_FILE).read_bytes())
        self.ops.append(request["op"])
        self.requests.append(request)
        if request["op"] in self.decline:
            raise devices.Cancelled("The Windows permission prompt was declined.")
        if self.before_helper:
            self.before_helper(Path(folder))
        if self.lose_result:
            return 1
        before = len(self.api.log)
        status = winraw.main([folder, digest], api=self.api)
        self.helper_api_calls = len(self.api.log) - before
        return status


def candidate(geometry, filesystem, **override):
    fields = dict(platform="win32", whole_id="PhysicalDrive2", partition_id=VOLUME, model="SDXC Card", bus="SD",
                  disk_bytes=geometry["disk_bytes"], partition_offset=geometry["start_lba"] * 512,
                  partition_bytes=geometry["sectors"] * 512, filesystem=filesystem, volume_name="EOS_DIGITAL",
                  mount_point="E:\\", location="serial=0x1d731468;id=SD\\DISK&GENERIC&SD64G\\5&1d731468")
    fields.update(override)
    return devices.Candidate(**fields)


class Images(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="cardprep-win-"))
        self.addCleanup(shutil.rmtree, self.tmp)
        self.backups = self.tmp / "backups"

    def card(self, kind="exFAT", **override):
        geometry = ci.LAB_EXFAT if kind == "exFAT" else ci.LAB_FAT32
        mbr, area, _ = ci.exfat_card(**override) if kind == "exFAT" else ci.fat32_card(**override)
        self.image = self.tmp / f"{kind}-{len(list(self.tmp.glob('*.img')))}.img"
        ci.write_disk_image(self.image, mbr, area, geometry["start_lba"])
        self.geometry, self.before = geometry, self.image.read_bytes()
        self.cand = candidate(geometry, kind)
        self.api = FakeWin(self.image, geometry)
        self.launch = Launcher(self.api)
        self.listed = [self.cand]
        self.ops = devices.WinOps(helper_command=COMMAND, enumerate=lambda: list(self.listed), launch=self.launch,
                                  probe=lambda path: None, sleep=lambda seconds: None)
        return self.cand, self.ops

    def area(self) -> bytes:
        start = self.geometry["start_lba"] * 512
        return self.image.read_bytes()[start:start + layout.AREA_BYTES]

    def unchanged(self) -> bool:
        return self.image.read_bytes() == self.before

    def released(self) -> bool:
        return not self.api.open_handles and not self.api.locked


class Flow(Images):
    def test_exfat_prepare_writes_four_sectors_under_the_lock(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.assertTrue(session.needs_write)
        self.assertTrue(self.unchanged())
        report = workflow.write(session, ops)
        self.assertTrue(report.ok, report.lines)
        self.assertIn("done and verified", report.title)
        self.assertEqual(report.written_sectors, ci.LAB_EXFAT_ORACLE["sectors_in_write_order"])
        self.assertEqual(self.api.writes, [cand.partition_offset + s * 512
                                           for s in ci.LAB_EXFAT_ORACLE["sectors_in_write_order"]])
        self.assertEqual(layout.sha256(self.area()), ci.LAB_EXFAT_ORACLE["after_sha256"])
        self.assertEqual(self.launch.ops, ["read", "write"])  # two prompts; chkdsk ran inside the write's run
        text = "\n".join(str(line) for line in report.lines)
        self.assertIn("Volume check passed: chkdsk (read-only) found no problems (exit code 0).", text)
        self.assertIn("The card is mounted again.", text)
        self.assertTrue(self.released())
        # Outside the partition's four sectors nothing changed, the MBR included.
        after = self.image.read_bytes()
        sectors = {cand.partition_offset // 512 + s for s in (0, 11, 12, 23)}
        changed = {i // 512 for i in range(0, len(after), 512) if after[i:i + 512] != self.before[i:i + 512]}
        self.assertEqual(changed, sectors)

    def test_every_run_locks_dismounts_and_releases_in_order(self):
        cand, ops = self.card("FAT32")
        session = workflow.start(cand, ops, self.backups)
        self.assertEqual([e for e in self.api.log if isinstance(e, str)], ["lock", "dismount", "unlock"])
        workflow.write(session, ops)
        events = [e if isinstance(e, str) else e[0] for e in self.api.log]
        tail = events[events.index("unlock") + 1:]
        self.assertEqual([e for e in tail if e in ("lock", "dismount", "unlock", "chkdsk")],
                         ["lock", "dismount", "unlock", "chkdsk"])
        self.assertEqual(self.api.writes, [cand.partition_offset])
        self.assertEqual((self.area()[0x47:0x52], self.area()[0x5C:0x64]), (b"EOS_DEVELOP", b"BOOTDISK"))

    def test_already_prepared_checks_the_volume_with_its_own_prompt(self):
        cand, ops = self.card()
        workflow.write(workflow.start(cand, ops, self.backups), ops)
        marked = self.image.read_bytes()
        self.launch.ops.clear()
        session = workflow.start(cand, ops, self.backups)
        self.assertFalse(session.needs_write)
        self.assertTrue(session.report.ok, session.report.lines)
        self.assertIn("Already prepared", session.report.title)
        self.assertEqual(self.launch.ops, ["read", "verify"])
        self.assertEqual(self.image.read_bytes(), marked)

    def test_undo_restores_the_original_bytes(self):
        cand, ops = self.card()
        workflow.write(workflow.start(cand, ops, self.backups), ops)
        self.assertFalse(self.unchanged())
        session = workflow.start(cand, ops, self.backups, restore_from=workflow.LATEST)
        report = workflow.write(session, ops)
        self.assertTrue(report.ok, report.lines)
        self.assertTrue(self.unchanged())

    def test_cancel_at_the_confirmation_writes_nothing(self):
        cand, ops = self.card()
        report = workflow.cancel(workflow.start(cand, ops, self.backups), ops)
        self.assertTrue(report.nothing_written)
        self.assertTrue(self.unchanged())
        self.assertEqual(self.launch.ops, ["read"])

    def test_failed_volume_check_is_not_a_success(self):
        for code in (1, 2, 3, 50):
            with self.subTest(code=code):
                cand, ops = self.card()
                self.api.chkdsk = (code, "Errors found. CHKDSK cannot continue in read-only mode.\r\n")
                report = workflow.write(workflow.start(cand, ops, self.backups), ops)
                self.assertFalse(report.ok)
                self.assertEqual(report.title, "Card verification incomplete.")
                self.assertIn("Volume check FAILED", "\n".join(str(line) for line in report.lines))

    def test_volume_check_that_cannot_run_is_not_a_success(self):
        cand, ops = self.card()
        self.api.chkdsk_raises = OSError(2, "chkdsk.exe not found")
        report = workflow.write(workflow.start(cand, ops, self.backups), ops)
        self.assertFalse(report.ok)
        self.assertIn("chkdsk could not be run", "\n".join(str(line) for line in report.lines))


class Refusals(Images):
    def start_fails(self, text, ops=None):
        with self.assertRaises((workflow.PrepFailure, layout.CardPrepError, devices.DeviceError)) as raised:
            workflow.start(self.cand, ops or self.ops, self.backups)
        self.assertIn(text, str(raised.exception))
        self.assertIn("Nothing was written.", str(raised.exception))
        self.assertTrue(self.unchanged())
        self.assertTrue(self.released())
        return raised.exception

    def not_written(self, report, text):
        self.assertFalse(report.ok)
        self.assertTrue(report.nothing_written, report.lines)
        self.assertIn(text, report.title + "\n" + "\n".join(str(line) for line in report.lines))
        self.assertEqual(self.api.writes, [])
        self.assertTrue(self.released())

    def test_wrong_disk_is_refused_by_the_helper_itself(self):
        cases = {
            "another disk number": (lambda api: setattr(api, "reported_number", 3), "Windows opened disk 3"),
            "a USB device": (lambda api: setattr(api, "bus_type", 7), "connected over USB"),
            "a SATA disk": (lambda api: setattr(api, "bus_type", 11), "connected over SATA"),
            "fixed media": (lambda api: setattr(api, "removable", False), "removable media"),
            "another size": (lambda api: setattr(api, "disk_bytes", api.disk_bytes + 512), "bytes, not the"),
            "the system disk": (lambda api: setattr(api, "system_disk", 2), "the disk Windows is running from"),
            "volume elsewhere": (lambda api: setattr(api, "extents", [(1, api.offset, api.part_bytes)]),
                                 "not the chosen card's partition"),
            "volume at another offset": (lambda api: setattr(api, "extents", [(2, 1048576, api.part_bytes)]),
                                         "not the chosen card's partition"),
            "spanned volume": (lambda api: setattr(api, "extents", [(2, api.offset, 512), (3, 0, 512)]),
                               "2 extents"),
        }
        for name, (change, text) in cases.items():
            with self.subTest(name):
                self.card()
                change(self.api)
                self.start_fails(text)
                self.assertNotIn("dismount", self.api.log)

    def test_4k_sector_disk_is_refused_before_any_read(self):
        self.card()
        self.api.sector_bytes = 4096
        self.start_fails("Sector size 4096 is not 512 bytes.")
        self.assertNotIn("lock", self.api.log)

    def test_lock_failure_refuses_the_read(self):
        self.card()
        self.api.lock_failures = True
        self.start_fails("Close any files or windows using the card and try again.")
        self.assertEqual(self.api.log.count("lock"), winraw.LOCK_ATTEMPTS)
        self.assertNotIn("dismount", self.api.log)

    def test_lock_is_retried_briefly(self):
        cand, ops = self.card()
        self.api.lock_failures = 3
        self.assertTrue(workflow.start(cand, ops, self.backups).needs_write)
        self.assertEqual(self.api.log.count("lock"), 4)

    def test_lock_failure_refuses_the_write(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.lock_failures = True
        self.not_written(workflow.write(session, ops), "Windows could not lock the card")
        self.assertTrue(self.unchanged())

    def test_dismount_failure_refuses_and_unlocks(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.dismount_fails = True
        self.not_written(workflow.write(session, ops), "could not dismount")
        self.assertEqual(self.api.log[-3:], ["unlock", ("close", "volume"), ("close", "disk")])

    def test_uac_declined_at_the_read(self):
        self.card()
        self.launch.decline = {"read"}
        with self.assertRaises(devices.Cancelled) as raised:
            workflow.start(self.cand, self.ops, self.backups)
        self.assertIn("Nothing was written.", str(raised.exception))
        self.assertEqual(self.api.log, [])
        self.assertTrue(self.unchanged())

    def test_uac_declined_at_the_write(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        calls = len(self.api.log)
        self.launch.decline = {"write"}
        report = workflow.write(session, ops)
        self.assertIn("cancelled. Nothing was written.", report.title)
        self.assertTrue(report.nothing_written)
        self.assertEqual(len(self.api.log), calls)  # the helper never ran
        self.assertTrue(self.unchanged())

    def test_uac_declined_at_the_volume_check_is_incomplete(self):
        cand, ops = self.card()
        workflow.write(workflow.start(cand, ops, self.backups), ops)
        self.launch.decline = {"verify"}
        session = workflow.start(cand, ops, self.backups)
        self.assertFalse(session.report.ok)
        self.assertEqual(session.report.title, "Card verification incomplete.")
        self.assertIn("permission prompt was declined", "\n".join(str(line) for line in session.report.lines))

    def test_changed_bytes_between_read_and_write(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        with open(self.image, "r+b") as f:  # a sector no plan writes
            f.seek(cand.partition_offset + 5 * 512)
            f.write(b"\x01")
        changed = self.image.read_bytes()
        report = workflow.write(session, ops)
        self.assertIn("refused. Nothing was written.", report.title)
        self.assertIn("boot area changed since it was read", "\n".join(str(line) for line in report.lines))
        self.assertEqual(self.api.writes, [])
        self.assertEqual(self.image.read_bytes(), changed)

    def test_changed_mbr_between_read_and_write(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        with open(self.image, "r+b") as f:
            f.seek(440)
            f.write(b"\x99")
        report = workflow.write(session, ops)
        self.assertIn("refused. Nothing was written.", report.title)
        self.assertEqual(self.api.writes, [])

    def test_another_card_with_the_same_bytes_is_refused(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.serial = "0x99999999"  # the helper's own view of the device changed
        self.not_written(workflow.write(session, ops), "not the card that was read")
        self.assertTrue(self.unchanged())

    def test_card_reinserted_or_replaced_in_the_list(self):
        for change in (dict(location="serial=0x99999999;id=other"), dict(disk_bytes=63_000_000_000),
                       dict(partition_id=VOLUME.replace("4c1b", "4c1c")), dict(refusals=("The card is write-protected.",))):
            with self.subTest(change=change):
                cand, ops = self.card()
                session = workflow.start(cand, ops, self.backups)
                self.listed = [candidate(self.geometry, "exFAT", **change)]
                self.not_written(workflow.write(session, ops), "could not be re-checked before writing")
                self.assertEqual(self.launch.ops, ["read"])
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.listed = []
        self.not_written(workflow.write(session, ops), "is gone")

    def test_write_needs_the_read_of_the_same_session(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        fresh = devices.WinOps(helper_command=COMMAND, enumerate=lambda: [cand], launch=self.launch,
                               probe=lambda path: None, sleep=lambda seconds: None)
        self.not_written(workflow.write(session, fresh), "was not read in this session")
        self.assertEqual(self.launch.ops, ["read"])

    def test_write_protected_card(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.write_protected = True
        self.not_written(workflow.write(session, ops), "write-protected")

    def test_short_read(self):
        self.card()
        self.api.short_read_at = self.cand.partition_offset
        self.start_fails("short read")
        self.card()
        self.api.short_read_at = 0
        self.start_fails("short read")

    def test_short_read_before_the_write(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.short_read_at = cand.partition_offset
        self.not_written(workflow.write(session, ops), "short read")

    def test_short_write_is_possibly_written(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.short_write = 1
        report = workflow.write(session, ops)
        self.assertFalse(report.ok or report.nothing_written)
        self.assertEqual(report.written_sectors, [12])
        text = "\n".join(str(line) for line in report.lines)
        self.assertIn("short write", text)
        self.assertIn("Do not use the card yet.", text)
        self.assertTrue(self.released())
        self.assertFalse(any(isinstance(e, tuple) and e[0] == "chkdsk" for e in self.api.log))

    def test_failure_midway_reports_both_lists_and_undo_repairs_it(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.api.fail_write = 2
        report = workflow.write(session, ops)
        self.assertFalse(report.ok or report.nothing_written)
        self.assertEqual(report.written_sectors, [12, 23])
        text = "\n".join(str(line) for line in report.lines)
        self.assertIn("Sectors written: [12]; possibly written (started but not confirmed): [23].", text)
        self.assertIn("(1 of 4 confirmed)", text)
        self.assertEqual(self.api.writes, [cand.partition_offset + 12 * 512, cand.partition_offset + 23 * 512])
        self.assertTrue(self.released())
        self.assertFalse(self.unchanged())
        record = json.loads(report.record.read_text())
        self.assertEqual(record["raw_write"]["code"], "write_failed")
        # The half-written card (one stale exFAT region) is restored from the backup.
        self.api.fail_write = None
        self.api.writes.clear()
        undo = workflow.write(workflow.start(cand, ops, self.backups, restore_from=workflow.LATEST), ops)
        self.assertTrue(undo.ok, undo.lines)
        self.assertTrue(self.unchanged())

    def test_helper_that_returns_nothing_leaves_the_state_unknown(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        self.launch.lose_result = True
        report = workflow.write(session, ops)
        self.assertIn("card state unknown", report.title)
        self.assertFalse(report.nothing_written)

    def test_helper_not_started_is_not_written(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)

        def refuse(argv, timeout):
            raise winelevate.NotStarted("Windows could not start the card helper: file not found")
        ops.launch = refuse
        self.not_written(workflow.write(session, ops), "could not start the card helper")


class Requests(Images):
    """The request file and the helper's own rules, without the workflow."""

    def request(self, op="write", **override):
        cand = self.cand
        mbr = self.before[:512]
        area = self.area()
        plan = layout.plan_markers(mbr, area, disk_bytes=cand.disk_bytes)
        request = {"op": op, "disk_number": 2, "disk_bytes": cand.disk_bytes,
                   "partition_offset": cand.partition_offset, "partition_bytes": cand.partition_bytes,
                   "volume": VOLUME}
        if op == "read":
            request["length"] = layout.AREA_BYTES
        if op == "write":
            request.update(ranges=[[w.offset, 512] for w in plan.writes], after_hex=plan.after_bytes.hex(),
                           expect_sha256=layout.sha256(plan.expected_before), expect_mbr_sha256=layout.sha256(mbr),
                           expect_area_sha256=layout.sha256(area), check_volume=True,
                           expect_device={"bus_type": 12, "removable": True, "vendor": "", "product": "SD64G",
                                          "revision": "0.0", "serial": "0x1d731468"})
        request.update(override)
        return request

    def run_helper(self, request):
        return winelevate.run_helper(request, command=COMMAND, launch=self.launch, temp_root=str(self.tmp))

    def test_request_swapped_after_the_prompt_is_refused(self):
        self.card()
        other = self.request(disk_number=1)

        def swap(folder):
            forged = {**other, "format": winraw.FORMAT, "version": winraw.VERSION, "nonce": "0" * 32}
            (folder / winraw.REQUEST_FILE).write_bytes(winraw.encode_request(forged))
        self.launch.before_helper = swap
        result = self.run_helper(self.request())
        self.assertEqual((result["ok"], result["code"]), (False, "request_tampered"))
        self.assertEqual((result["written"], result["possibly_written"]), ([], []))
        self.assertEqual(self.launch.helper_api_calls, 0)  # the helper touched nothing
        self.assertTrue(self.unchanged())

    def test_one_changed_byte_in_the_request_is_refused(self):
        self.card()

        def flip(folder):
            path = folder / winraw.REQUEST_FILE
            data = bytearray(path.read_bytes())
            at = data.index(b'"after_hex":"') + 20
            data[at] = ord("0") if data[at] != ord("0") else ord("1")
            path.write_bytes(bytes(data))
        self.launch.before_helper = flip
        result = self.run_helper(self.request())
        self.assertEqual(result["code"], "request_tampered")
        self.assertTrue(self.unchanged())

    def test_tampered_request_through_the_workflow_writes_nothing(self):
        cand, ops = self.card()
        session = workflow.start(cand, ops, self.backups)
        calls = len(self.api.log)

        def swap(folder):
            path = folder / winraw.REQUEST_FILE
            path.write_bytes(path.read_bytes().replace(b'"disk_number":2', b'"disk_number":1'))
        self.launch.before_helper = swap
        report = workflow.write(session, ops)
        self.assertTrue(report.nothing_written, report.lines)
        self.assertIn("not the one the app wrote", "\n".join(str(line) for line in report.lines))
        self.assertEqual(len(self.api.log), calls)
        self.assertTrue(self.unchanged())

    def test_result_from_another_request_is_not_accepted(self):
        self.card()

        def stale(folder):
            (folder / winraw.RESULT_FILE).write_bytes(json.dumps(
                {"ok": True, "format": winraw.FORMAT, "version": winraw.VERSION, "request_sha256": "0" * 64,
                 "nonce": "0" * 32, "written": [], "possibly_written": []}).encode())
        self.launch.before_helper = stale
        with self.assertRaises(devices.DeviceError):
            self.run_helper(self.request())
        self.assertTrue(self.unchanged())  # the helper refused the non-empty result file and did nothing more

    def test_result_must_name_this_request(self):
        self.card()

        def answer(**fields):
            def launch(argv, timeout):
                folder, digest = argv[-2:]
                request = json.loads((Path(folder) / winraw.REQUEST_FILE).read_bytes())
                result = {"ok": True, "format": winraw.FORMAT, "version": winraw.VERSION, "request_sha256": digest,
                          "nonce": request["nonce"], "mbr_hex": "", "area_hex": "", "device": {}, **fields}
                (Path(folder) / winraw.RESULT_FILE).write_bytes(json.dumps(result).encode())
                return 0
            return launch
        ok = winelevate.run_helper(self.request("read"), command=COMMAND, launch=answer())
        self.assertTrue(ok["ok"])
        for fields in (dict(request_sha256="0" * 64), dict(nonce="0" * 32), dict(format="other"), dict(version=2)):
            with self.subTest(fields=fields):
                with self.assertRaises(devices.DeviceError):
                    winelevate.run_helper(self.request("read"), command=COMMAND, launch=answer(**fields))
        for raw in (b"", b"not json", b"[]", b"x" * (winraw.MAX_RESULT_BYTES + 1)):
            def launch(argv, timeout, raw=raw):
                (Path(argv[-2]) / winraw.RESULT_FILE).write_bytes(raw)
                return 0
            with self.assertRaises(devices.DeviceError):
                winelevate.run_helper(self.request("read"), command=COMMAND, launch=launch)

    def test_raw_write_rechecks_the_card_itself_before_asking_for_permission(self):
        cand, ops = self.card()
        ops.raw_read(cand, layout.AREA_BYTES)
        request = self.request()
        self.listed = [candidate(self.geometry, "exFAT", location="serial=0x99999999;id=other")]
        result = ops.raw_write(cand, [tuple(r) for r in request["ranges"]], request["expect_sha256"],
                               bytes.fromhex(request["after_hex"]), expect_mbr_sha256=request["expect_mbr_sha256"],
                               expect_area_sha256=request["expect_area_sha256"])
        self.assertEqual((result["ok"], result["code"], result["possibly_written"]), (False, "open_failed", []))
        self.assertIn("changed since you chose it", result["error"])
        self.assertEqual(self.launch.ops, ["read"])  # no prompt for the write
        self.assertTrue(self.unchanged())

    def test_request_folder_is_removed_and_carries_a_fresh_nonce(self):
        self.card()
        seen = []
        self.launch.before_helper = seen.append
        self.run_helper(self.request("read"))
        self.run_helper(self.request("read"))
        self.assertFalse(any(folder.exists() for folder in seen))
        nonces = [r["nonce"] for r in self.launch.requests]
        self.assertEqual(len(set(nonces)), 2)

    def test_helper_refuses_a_change_outside_the_markers(self):
        """A well-formed, correctly hashed request still cannot write arbitrary boot sectors."""
        self.card()
        area = self.area()
        cases = {}
        zeroed = bytes(512)
        cases["a wiped boot sector"] = ([[0, 512]], zeroed)
        geometry = bytearray(area[:512])
        geometry[72:80] = struct.pack("<Q", 1)  # exFAT VolumeLength
        cases["changed geometry"] = ([[0, 512]], bytes(geometry))
        marker_without_checksum = bytearray(area[:512])
        marker_without_checksum[122:130] = b"BOOTDISK"
        cases["markers without a valid checksum"] = ([[0, 512]], bytes(marker_without_checksum))
        for name, (ranges, after) in cases.items():
            with self.subTest(name):
                before = b"".join(area[o:o + n] for o, n in ranges)
                result = self.run_helper(self.request(ranges=ranges, after_hex=after.hex(),
                                                      expect_sha256=layout.sha256(before)))
                self.assertEqual((result["ok"], result["code"]), (False, "change_not_allowed"), result)
                self.assertEqual(self.api.writes, [])
                self.assertTrue(self.unchanged())
                self.assertTrue(self.released())

    def test_request_validation(self):
        self.card()
        good = {**self.request(), "format": winraw.FORMAT, "version": winraw.VERSION, "nonce": "ab" * 16}
        self.assertIsNone(winraw.validate_request(good))
        bad = {
            "extra field": {**good, "path": "C:\\Windows"},
            "missing field": {k: v for k, v in good.items() if k != "expect_mbr_sha256"},
            "unknown op": {**good, "op": "format"},
            "sector outside the whitelist": {**good, "ranges": [[512, 512]], "after_hex": "00" * 512},
            "the MBR": {**good, "ranges": [[-good["partition_offset"], 512]], "after_hex": "00" * 512},
            "two sectors at once": {**good, "ranges": [[0, 1024]], "after_hex": "00" * 1024},
            "five ranges": {**good, "ranges": [[0, 512]] * 5, "after_hex": "00" * 2560},
            "unaligned partition": {**good, "partition_offset": good["partition_offset"] + 1},
            "drive letter instead of a volume": {**good, "volume": "C:"},
            "device path": {**good, "volume": "\\\\.\\PhysicalDrive0"},
            "volume with a suffix": {**good, "volume": VOLUME + "\\Windows"},
            "disk too small": {**good, "disk_bytes": 10**9},
            "boolean disk": {**good, "disk_number": True},
            "old version": {**good, "version": 0},
            "bad hash": {**good, "expect_sha256": "zz"},
            "bad identity": {**good, "expect_device": {"bus_type": 12}},
        }
        for name, request in bad.items():
            with self.subTest(name):
                self.assertIsNotNone(winraw.validate_request(request))
        read = {**self.request("read"), "format": winraw.FORMAT, "version": winraw.VERSION, "nonce": "ab" * 16}
        self.assertIsNone(winraw.validate_request(read))
        self.assertIsNotNone(winraw.validate_request({**read, "length": 1024 * 1024}))
        result = self.run_helper(self.request(volume="C:"))
        self.assertEqual(result["code"], "bad_request")
        self.assertEqual(self.launch.helper_api_calls, 0)

    def test_result_file_must_be_the_apps_empty_file(self):
        folder = self.tmp / "results"
        folder.mkdir()
        missing, full, link, target = (folder / n for n in ("missing", "full", "link", "target"))
        with self.assertRaises(OSError):
            winraw.write_result(str(missing), b"{}")  # never created
        self.assertFalse(missing.exists())
        full.write_bytes(b"something else")
        with self.assertRaises(OSError):
            winraw.write_result(str(full), b"{}")
        self.assertEqual(full.read_bytes(), b"something else")
        target.write_bytes(b"")
        try:
            os.symlink(target, link)
        except (OSError, NotImplementedError):  # Windows without the privilege to make links
            pass
        else:
            with self.assertRaises(OSError):
                winraw.write_result(str(link), b"{}")
            os.unlink(link)
        os.link(target, link)  # a second name for the same file
        with self.assertRaises(OSError):
            winraw.write_result(str(target), b"{}")
        self.assertEqual(target.read_bytes(), b"")
        os.unlink(link)
        winraw.write_result(str(target), b"{}")
        self.assertEqual(target.read_bytes(), b"{}")

    def test_helper_usage_and_missing_request(self):
        self.assertEqual(winraw.main([]), 2)
        self.assertEqual(winraw.main([str(self.tmp / "nowhere"), "0" * 64], api=object()), 1)

    def test_volume_check_verdicts(self):
        self.assertEqual(winraw.chkdsk_verdict({"exit_code": 0, "output": "ok"})[0], True)
        for check in ({"exit_code": 1, "output": ""}, {"exit_code": 2, "output": ""}, {"exit_code": 3, "output": ""},
                      {"exit_code": 50, "output": ""}, {"exit_code": -1073741510, "output": ""}, {"exit_code": None},
                      {"exit_code": True}, {"exit_code": "0"}, {"error": "chkdsk could not be run"}, {}, None, "0"):
            with self.subTest(check=check):
                self.assertFalse(winraw.chkdsk_verdict(check)[0])
        self.assertIn("unknown exit code 50", winraw.chkdsk_verdict({"exit_code": 50, "output": ""})[1])
        progress = "Stage 1\r10 percent\r100 percent\r\nNo problems found.\r\n\r\n"
        self.assertEqual(winraw._tidy(progress), "100 percent\nNo problems found.")

    def test_parsers_refuse_truncated_answers(self):
        for parse in (winraw.parse_geometry, winraw.parse_device_descriptor, winraw.parse_device_number,
                      winraw.parse_extents):
            with self.assertRaises(ValueError):
                parse(b"\x00" * 4)
        with self.assertRaises(ValueError):
            winraw.parse_extents(struct.pack("<I4x", 2) + bytes(24))
        self.card()
        described = winraw.parse_device_descriptor(self.api._descriptor())
        self.assertEqual(described, {"bus_type": 12, "removable": True, "vendor": "", "product": "SD64G",
                                     "revision": "0.0", "serial": "0x1d731468"})

    def test_shared_write_rules_are_rawios(self):
        self.assertEqual(rawio.WRITABLE_SECTORS, (0, 11, 12, 23))
        self.assertIs(devices.Cancelled, rawio.Cancelled)


class Mount(unittest.TestCase):
    def ops(self, probe):
        self.sleeps = []
        return devices.WinOps(helper_command=COMMAND, enumerate=lambda: [], launch=None, probe=probe,
                              sleep=self.sleeps.append)

    def test_mount_waits_for_windows_to_mount_the_volume_again(self):
        answers = iter([OSError(21, "The device is not ready."), OSError(21, "The device is not ready."), None])

        def probe(path):
            answer = next(answers)
            if answer:
                raise answer
        cand = candidate(ci.LAB_EXFAT, "exFAT")
        self.assertEqual(self.ops(probe).mount(cand), (True, ""))
        self.assertEqual(len(self.sleeps), 2)

    def test_mount_reports_a_card_that_does_not_come_back(self):
        def probe(path):
            raise OSError(1005, "The volume does not contain a recognized file system.")
        ok, detail = self.ops(probe).mount(candidate(ci.LAB_EXFAT, "exFAT"))
        self.assertFalse(ok)
        self.assertIn("recognized file system", detail)
        ok, detail = self.ops(probe).mount(candidate(ci.LAB_EXFAT, None, mount_point=""))
        self.assertEqual((ok, detail), (False, "Windows gave the card no drive letter"))

    def test_unmount_is_left_to_the_helper(self):
        self.assertIsNone(self.ops(lambda path: None).unmount(candidate(ci.LAB_EXFAT, "exFAT")))

    def test_only_a_listed_windows_card_is_opened(self):
        ops = self.ops(lambda path: None)
        for cand in (candidate(ci.LAB_EXFAT, "exFAT", whole_id="disk4"),
                     candidate(ci.LAB_EXFAT, "exFAT", partition_id="E:"),
                     candidate(ci.LAB_EXFAT, "exFAT", platform="darwin"),
                     candidate(ci.LAB_EXFAT, "exFAT", partition_offset=None)):
            with self.assertRaises(devices.DeviceError):
                ops.raw_read(cand, layout.AREA_BYTES)


class HelperProcess(unittest.TestCase):
    """The real entry point of a checkout, as Windows would start it. The request is one
    the helper refuses before it looks for Windows, so nothing but the two files is touched."""

    def test_launcher_runs_helper_mode_and_refuses_a_swapped_request(self):
        import subprocess
        from gui import bundle
        with tempfile.TemporaryDirectory(prefix="cardprep-helper-") as tmp:
            (Path(tmp) / winraw.REQUEST_FILE).write_bytes(b'{"op":"write"}')
            (Path(tmp) / winraw.RESULT_FILE).write_bytes(b"")
            command = bundle.card_helper_command(frozen=False)
            proc = subprocess.run([*command, tmp, "0" * 64], capture_output=True, timeout=120)
            self.assertEqual(proc.returncode, 0, proc.stderr)
            result = json.loads((Path(tmp) / winraw.RESULT_FILE).read_bytes())
            self.assertEqual((result["ok"], result["code"], result["written"]), (False, "request_tampered", []))
            # Without the empty result file the app makes, the helper does nothing at all.
            os.unlink(Path(tmp) / winraw.RESULT_FILE)
            proc = subprocess.run([*command, tmp, "0" * 64], capture_output=True, timeout=120)
            self.assertEqual(proc.returncode, 1)
            self.assertEqual(sorted(os.listdir(tmp)), [winraw.REQUEST_FILE])


class Support(unittest.TestCase):
    def test_marker_ops_per_platform(self):
        self.assertIsInstance(devices.marker_ops("darwin"), devices.MacOps)
        ops = devices.marker_ops("win32", helper_command=COMMAND)
        self.assertIsInstance(ops, devices.WinOps)
        self.assertEqual(ops.helper_command, COMMAND)
        with self.assertRaises(devices.DeviceError):
            devices.marker_ops("win32")


if __name__ == "__main__":
    unittest.main()
