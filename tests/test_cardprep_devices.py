"""SD-card detection and refusal rules with mocked diskutil / lsblk / PowerShell output."""
from pathlib import Path
import plistlib
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tests"))

import cardprep_images as ci
from cardprep import devices

ROOT_INFO = {"DeviceIdentifier": "disk3s1s1", "ParentWholeDisk": "disk3", "APFSContainerReference": "disk3",
             "APFSPhysicalStores": [{"APFSPhysicalStore": "disk0s2"}], "MountPoint": "/"}
BOOT = devices.boot_wholes_macos(ROOT_INFO)


def internal_ssd():
    whole = ci.mac_whole("disk0", 1_000_555_581_440, BusProtocol="Apple Fabric", Content="GUID_partition_scheme",
                         Removable=False, RemovableMedia=False, Ejectable=False, MediaName="APPLE SSD",
                         DeviceTreePath="IODeviceTree:/arm-io/ans")
    part = ci.mac_part("disk0", 2, fs="apfs", content="Apple_APFS", offset=20480, size=994_610_155_520,
                       BusProtocol="Apple Fabric", mount="", name="")
    return whole, [part]


def disk_image():
    whole = ci.mac_whole("disk6", 8_000_000_000, BusProtocol="Disk Image", VirtualOrPhysical="Virtual",
                         MediaName="Apple UDIF read-write Media")
    return whole, [ci.mac_part("disk6", offset=4194304, size=7_995_805_696, BusProtocol="Disk Image")]


def usb_reader():
    whole = ci.mac_whole("disk5", BusProtocol="USB", MediaName="Generic STORAGE DEVICE", Internal=False)
    return whole, [ci.mac_part("disk5", BusProtocol="USB")]


class MacClassify(unittest.TestCase):
    def test_lab_cards_are_accepted(self):
        fat = devices.classify_macos(ci.mac_whole(), [ci.mac_part()], BOOT)
        self.assertTrue(fat.accepted, fat.refusals)
        self.assertEqual((fat.filesystem, fat.volume_name, fat.model), ("FAT32", "EOS_DIGITAL", "Built In SDXC Reader"))
        self.assertEqual((fat.raw_disk, fat.raw_partition), ("/dev/rdisk4", "/dev/rdisk4s1"))
        self.assertEqual(fat.partition_offset, ci.LAB_FAT32["start_lba"] * 512)
        ex = devices.classify_macos(ci.mac_whole(size=ci.LAB_EXFAT["disk_bytes"]), [ci.mac_exfat_part()], BOOT)
        self.assertTrue(ex.accepted, ex.refusals)
        self.assertEqual(ex.filesystem, "exFAT")
        self.assertIn("Built In SDXC Reader", "\n".join(ex.details()))

    def refusal(self, whole, parts, text, boot=BOOT):
        cand = devices.classify_macos(whole, parts, boot)
        self.assertFalse(cand.accepted)
        self.assertTrue(any(text in r for r in cand.refusals), cand.refusals)
        return cand

    def test_internal_disk(self):
        cand = self.refusal(*internal_ssd(), "running from")
        self.assertTrue(any("not an SD card slot" in r for r in cand.refusals))

    def test_disk_image(self):
        self.refusal(*disk_image(), "disk image")
        self.refusal(ci.mac_whole(VirtualOrPhysical="Unknown"), [ci.mac_part()], "physical disk")

    def test_usb_reader(self):
        self.refusal(*usb_reader(), "USB card readers")

    def test_system_disk_even_if_it_looks_like_sd(self):
        self.refusal(ci.mac_whole(), [ci.mac_part()], "running from", boot={"disk4"})

    def test_other_refusals(self):
        self.refusal(ci.mac_whole(Content="GUID_partition_scheme"), [ci.mac_part()], "Not an MBR")
        self.refusal(ci.mac_whole(), [ci.mac_part(), ci.mac_part(index=2)], "2 partitions")
        self.refusal(ci.mac_whole(), [], "0 partitions")
        self.refusal(ci.mac_whole(size=1_000_000_000), [ci.mac_part(size=990_000_000)], "outside the SD card range")
        self.refusal(ci.mac_whole(size=4 * 1024**4), [ci.mac_part()], "outside the SD card range")
        self.refusal(ci.mac_whole(WritableMedia=False), [ci.mac_part()], "write-protected")
        self.refusal(ci.mac_whole(), [ci.mac_part(mount="/")], "running system")
        self.refusal(ci.mac_whole(), [ci.mac_part(mount="/private/var/x")], "system location")
        self.refusal(ci.mac_whole(), [ci.mac_part(fs="hfs", content="Apple_HFS")], "not FAT32 or exFAT")
        self.refusal(ci.mac_whole(), [ci.mac_part(fs="msdos", content="DOS_FAT_16")], "not FAT32 or exFAT")
        self.refusal(ci.mac_whole(DeviceBlockSize=4096), [ci.mac_part()], "not 512")
        self.refusal(ci.mac_whole(Removable=False), [ci.mac_part()], "removable")
        self.refusal(ci.mac_whole(SystemImage=True), [ci.mac_part()], "system media")
        self.refusal(ci.mac_whole(), [ci.mac_part(ParentWholeDisk="disk9")], "does not belong")

    def test_unmounted_card_stays_reachable(self):
        """F1: the mount state is an observation; an unmounted or unrecognised card is still offered."""
        cand = devices.classify_macos(ci.mac_whole(), [ci.mac_part(mount="", name="", fs=None, content="DOS_FAT_32")],
                                      BOOT)
        self.assertTrue(cand.accepted, cand.refusals)
        self.assertFalse(cand.mounted)
        self.assertIsNone(cand.filesystem)
        self.assertIn("not mounted", cand.summary())
        chosen = devices.classify_macos(ci.mac_whole(), [ci.mac_part()], BOOT)
        self.assertTrue(devices.same_card(chosen, cand))
        self.assertTrue(devices.same_card(cand, chosen))
        other = devices.classify_macos(ci.mac_whole(), [ci.mac_part(size=ci.LAB_FAT32["sectors"] * 512 - 512)], BOOT)
        self.assertFalse(devices.same_card(chosen, other))
        renamed = devices.classify_macos(ci.mac_whole(), [ci.mac_part(name="OTHER")], BOOT)
        self.assertFalse(devices.same_card(chosen, renamed))
        moved = devices.classify_macos(ci.mac_whole("disk5"), [ci.mac_part("disk5")], BOOT)
        self.assertFalse(devices.same_card(chosen, moved))

    def test_label_for_the_dialog(self):
        ex = devices.classify_macos(ci.mac_whole(size=ci.LAB_EXFAT["disk_bytes"]), [ci.mac_exfat_part()], BOOT)
        self.assertEqual(ex.label(), "EOS_DIGITAL (126.9 GB exFAT SD card)")

    def test_boot_disk_detection(self):
        self.assertEqual(BOOT, {"disk0", "disk3"})
        with self.assertRaises(devices.DeviceError):
            devices.boot_wholes_macos({})

    def test_enumerate(self):
        tables = {
            "/": ROOT_INFO,
            "disk0": internal_ssd()[0], "disk0s2": internal_ssd()[1][0],
            "disk4": ci.mac_whole(), "disk4s1": ci.mac_part(),
            "disk5": usb_reader()[0], "disk5s1": usb_reader()[1][0],
            "disk6": disk_image()[0], "disk6s1": disk_image()[1][0],
        }
        listing = {"AllDisksAndPartitions": [
            {"DeviceIdentifier": "disk0", "Partitions": [{"DeviceIdentifier": "disk0s2"}]},
            {"DeviceIdentifier": "disk4", "Partitions": [{"DeviceIdentifier": "disk4s1"}]},
            {"DeviceIdentifier": "disk5", "Partitions": [{"DeviceIdentifier": "disk5s1"}]},
            {"DeviceIdentifier": "disk6", "Partitions": [{"DeviceIdentifier": "disk6s1"}]},
        ]}
        calls = []

        def run(argv):
            calls.append(argv)
            if argv[1] == "list":
                return listing
            return tables[argv[-1]]
        found = devices.enumerate_macos(run)
        self.assertEqual([c.whole_id for c in found if c.accepted], ["disk4"])
        self.assertEqual(len(found), 4)
        self.assertTrue(all(a[0] == devices.DISKUTIL and a[1] in ("info", "list") for a in calls))

    def test_refresh_detects_a_swapped_card(self):
        chosen = devices.classify_macos(ci.mac_whole(), [ci.mac_part()], BOOT)
        state = {"disk4s1": ci.mac_part()}

        def run(argv, **kwargs):
            args = argv[1:]
            if args[:2] == ["list", "-plist"]:
                data = {"AllDisksAndPartitions": [{"DeviceIdentifier": "disk4",
                                                   "Partitions": [{"DeviceIdentifier": "disk4s1"}]}]}
            elif args[-1] == "/":
                data = ROOT_INFO
            elif args[-1] == "disk4":
                data = ci.mac_whole()
            else:
                data = state[args[-1]]
            return subprocess.CompletedProcess(argv, 0, plistlib.dumps(data), b"")
        ops = devices.MacOps(run=run)
        self.assertEqual(ops.refresh(chosen), chosen)
        state["disk4s1"] = ci.mac_part(name="OTHER")
        with self.assertRaises(devices.DeviceError):
            ops.refresh(chosen)


class LinuxClassify(unittest.TestCase):
    def sd(self, **override):
        dev = {"name": "mmcblk0", "path": "/dev/mmcblk0", "type": "disk", "size": 15931539456, "rm": True,
               "hotplug": False, "ro": False, "tran": None, "model": None, "log-sec": 512, "pttype": "dos",
               "mountpoints": [None], "children": [{"name": "mmcblk0p1", "type": "part", "fstype": "exfat",
                                                    "label": "EOS_DIGITAL", "mountpoints": ["/media/me/EOS_DIGITAL"]}]}
        dev.update(override)
        return dev

    def test_sd_card_detected(self):
        cand = devices.classify_linux(self.sd())
        self.assertTrue(cand.accepted, cand.refusals)
        self.assertEqual((cand.filesystem, cand.volume_name), ("exFAT", "EOS_DIGITAL"))

    def test_refusals(self):
        self.assertFalse(devices.classify_linux(self.sd(name="sda", tran="usb")).accepted)
        self.assertFalse(devices.classify_linux(self.sd(rm=False, hotplug=False)).accepted)
        self.assertFalse(devices.classify_linux(self.sd(pttype="gpt")).accepted)
        self.assertFalse(devices.classify_linux(self.sd(children=[{"name": "p1", "fstype": "ext4",
                                                                   "mountpoints": ["/"]}])).accepted)

    def test_enumerate(self):
        found = devices.enumerate_linux(lambda argv: {"blockdevices": [self.sd(), self.sd(name="nvme0n1", rm=False)]})
        self.assertEqual([c.accepted for c in found], [True, False])


VOLUME = "\\\\?\\Volume{4c1b02c1-d990-11dc-99ae-806e6f6e6963}"


class WindowsClassify(unittest.TestCase):
    PART = {"PartitionNumber": 1, "Offset": 4194304, "Size": 15927345152, "DriveLetter": "E",
            "AccessPaths": ["E:\\", VOLUME + "\\"], "FileSystem": "FAT32", "FileSystemLabel": "EOS_DIGITAL"}
    DISK = {"Number": 2, "FriendlyName": "SDHC Card", "BusType": "SD", "Size": 15931539456, "IsSystem": False,
            "IsBoot": False, "IsReadOnly": False, "PartitionStyle": "MBR", "LogicalSectorSize": 512,
            "SerialNumber": " 0x1d731468 ", "UniqueId": "SD\\DISK&GENERIC&SD16G\\5&1d731468", "Removable": True,
            "Partitions": [PART]}

    def classify(self, **change):
        return devices.classify_windows({**self.DISK, **change}, "C:")

    def test_sd_card_in_a_built_in_slot_is_offered(self):
        cand = self.classify()
        self.assertTrue(cand.accepted, cand.refusals)
        self.assertEqual((cand.platform, cand.whole_id, cand.partition_id), ("win32", "PhysicalDrive2", VOLUME))
        self.assertEqual((cand.mount_point, cand.filesystem, cand.volume_name), ("E:\\", "FAT32", "EOS_DIGITAL"))
        self.assertEqual((cand.partition_offset, cand.partition_bytes), (4194304, 15927345152))
        self.assertEqual(cand.location, "serial=0x1d731468;id=SD\\DISK&GENERIC&SD16G\\5&1d731468")
        self.assertTrue(self.classify(BusType="MMC").accepted)
        # Windows PowerShell may give the enumeration's number instead of its name.
        self.assertTrue(self.classify(BusType="12", PartitionStyle="1").accepted)
        self.assertEqual(self.classify(BusType="12").bus, "SD")

    def refused(self, text, **change):
        cand = self.classify(**change)
        self.assertFalse(cand.accepted)
        self.assertTrue(any(text in r for r in cand.refusals), cand.refusals)
        return cand

    def test_usb_readers_sticks_and_drives_are_refused_alike(self):
        for name in ("Generic STORAGE DEVICE", "Generic- SD/MMC", "SanDisk Ultra", "WD Elements"):
            for removable in (True, False):
                cand = self.refused("cannot tell a card in a USB reader from a USB stick", BusType="USB",
                                    FriendlyName=name, Removable=removable)
                self.assertEqual(cand.bus, "USB")
        self.refused("cannot tell a card in a USB reader", BusType="7")

    def test_other_disks(self):
        self.refused("Connected over NVMe", BusType="NVMe", Removable=False)
        self.refused("Connected over an unknown bus", BusType=None)
        self.refused("the disk Windows is running from", IsBoot=True)
        self.refused("the disk Windows is running from", IsSystem=True)
        self.refused("the disk Windows is running from", IsSystem=None)  # unknown is not "no"
        self.refused("removable media", Removable=False)  # internal eMMC on the MMC bus
        self.refused("removable media", Removable=None)
        self.refused("write-protected", IsReadOnly=True)
        self.refused("Not an MBR partition table", PartitionStyle="GPT")
        self.refused("Sector size is not 512", LogicalSectorSize=4096)
        self.refused("outside the SD card range", Size=10**9)
        self.refused("Not a whole disk", Number=None)

    def test_partitions_and_volumes(self):
        self.refused("has 2 partitions", Partitions=[self.PART, {**self.PART, "PartitionNumber": 2}])
        self.refused("has 0 partitions", Partitions=[])
        self.refused("no single volume", Partitions=[{**self.PART, "AccessPaths": ["E:\\"]}])
        self.refused("no single volume", Partitions=[{**self.PART, "AccessPaths": None}])
        self.refused("not FAT32 or exFAT (NTFS)", Partitions=[{**self.PART, "FileSystem": "NTFS"}])
        self.refused("position could not be read", Partitions=[{**self.PART, "Offset": None}])
        self.refused("position could not be read", Partitions=[{**self.PART, "Size": 2 * 15927345152}])
        self.assertFalse(devices.classify_windows(self.DISK, "E:").accepted)  # the Windows system drive

    def test_card_without_a_filesystem_or_letter_stays_reachable_for_restore(self):
        for reported in ("", None, "Unknown", "RAW"):
            cand = self.classify(Partitions=[{**self.PART, "FileSystem": reported, "DriveLetter": "\x00",
                                              "AccessPaths": [VOLUME + "\\"]}])
            self.assertTrue(cand.accepted, cand.refusals)
            self.assertEqual((cand.filesystem, cand.mount_point, cand.mounted), (None, "", False))

    def test_enumerate_handles_one_object_and_wrapped_arrays(self):
        scripts = []

        def answer(value):
            return lambda script: (scripts.append(script), value)[1]
        for value in (self.DISK, [self.DISK], {"value": [self.DISK], "Count": 1}):
            found = devices.enumerate_windows(answer(value))
            self.assertEqual(len(found), 1)
            self.assertTrue(found[0].accepted, found[0].refusals)
        wrapped = {**self.DISK, "Partitions": {"value": [self.PART], "Count": 1}}
        self.assertTrue(devices.enumerate_windows(answer(wrapped))[0].accepted)
        self.assertEqual(devices.enumerate_windows(answer(None)), [])
        self.assertIs(scripts[0], devices.WIN_LIST_SCRIPT)

    def test_powershell_is_given_the_script_unquoted_and_read_as_utf8(self):
        import base64
        import json
        from unittest import mock
        seen = {}

        def run(argv, **kwargs):
            seen["argv"], seen["kwargs"] = argv, kwargs
            body = json.dumps([{**self.DISK, "Partitions": [{**self.PART, "FileSystemLabel": "\u76f8\u673a"}]}],
                              ensure_ascii=False)
            return subprocess.CompletedProcess(argv, 0, b"\xef\xbb\xbf" + body.encode("utf-8"), b"")
        with mock.patch.object(devices.subprocess, "run", run):
            found = devices.enumerate_windows()
        self.assertEqual(found[0].volume_name, "\u76f8\u673a")
        argv = seen["argv"]
        self.assertEqual(argv[1:4], ["-NoProfile", "-NonInteractive", "-EncodedCommand"])
        self.assertEqual(base64.b64decode(argv[4]).decode("utf-16-le"), devices.WIN_LIST_SCRIPT)
        self.assertEqual(seen["kwargs"]["stdin"], subprocess.DEVNULL)
        failed = subprocess.CompletedProcess([], 1, b"", b"Get-Disk : Access denied")
        with mock.patch.object(devices.subprocess, "run", return_value=failed):
            with self.assertRaises(devices.DeviceError):
                devices.enumerate_windows()
        with mock.patch.object(devices.subprocess, "run", return_value=subprocess.CompletedProcess([], 0, b"{oops", b"")):
            with self.assertRaises(devices.DeviceError):
                devices.enumerate_windows()

    def test_listing_script_only_reads(self):
        script = devices.WIN_LIST_SCRIPT
        for verb in ("Set-", "Clear-", "Format-", "Initialize-", "New-", "Remove-", "Repair-", "Update-",
                     "Mount-", "Dismount-", "Add-", "Resize-"):
            self.assertNotIn(verb, script)
        for needed in ("Get-Disk", "Get-Partition", "Get-Volume", "Win32_DiskDrive", "ConvertTo-Json"):
            self.assertIn(needed, script)


class Support(unittest.TestCase):
    def test_where_card_steps_work(self):
        self.assertTrue(devices.prepare_supported("darwin"))
        self.assertFalse(devices.prepare_supported("linux"))
        # The Canon Basic card steps key on prepare_supported and stay macOS only.
        self.assertFalse(devices.prepare_supported("win32"))
        self.assertTrue(devices.markers_supported("darwin"))
        self.assertTrue(devices.markers_supported("win32"))
        self.assertFalse(devices.markers_supported("linux"))


if __name__ == "__main__":
    unittest.main()
