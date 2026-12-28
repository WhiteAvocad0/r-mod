"""Canon Basic card staging, BootInfo verification, and returned ROM dump collection tests."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tests"))

import build as build_mod
from cardprep import cbasic
from gui import card
from test_contracts import make_synthetic_contract_and_rom


def make_synthetic_cbasic_rom(boot_disk_val: int = 0x00000000):
    manifest, contract, rom = make_synthetic_contract_and_rom()
    fps = {}
    for name, (start_va, end_va, _) in cbasic.WIZARD_FINGERPRINTS.items():
        s_off = start_va - cbasic.ROM_BASE
        e_off = end_va - cbasic.ROM_BASE
        pattern = hashlib.sha256(f"wizard:{name}".encode()).digest()
        for pos in range(s_off, e_off, len(pattern)):
            chunk = pattern[: min(len(pattern), e_off - pos)]
            rom[pos : pos + len(chunk)] = chunk
        fps[name] = (start_va, end_va, hashlib.sha256(rom[s_off:e_off]).hexdigest())

    blk_off = cbasic.BOOTINFO_OFFSET
    rom[blk_off : blk_off + cbasic.BOOTINFO_BYTES] = b"\xff" * cbasic.BOOTINFO_BYTES
    struct.pack_into("<II", rom, blk_off, 0x00000000, boot_disk_val)
    return manifest, contract, fps, rom


class BootInfoTests(unittest.TestCase):
    def test_inspect_bootinfo_enabled_disabled_and_before_after_diff(self):
        _, _, fps, before = make_synthetic_cbasic_rom(0x00000000)
        _, _, _, after = make_synthetic_cbasic_rom(0xFFFFFFFF)

        b_facts = cbasic.inspect_bootinfo(bytes(before), fingerprints=fps)
        self.assertEqual((b_facts.state, b_facts.boot_disk_raw), ("disabled", 0x00000000))

        a_facts = cbasic.inspect_bootinfo(bytes(after), before_bytes=bytes(before), fingerprints=fps)
        self.assertEqual((a_facts.state, a_facts.boot_disk_raw), ("enabled", 0xFFFFFFFF))
        self.assertTrue(a_facts.before_compared)
        self.assertEqual(a_facts.before_sha256, b_facts.rom_sha256)

    def test_inspect_bootinfo_refusals(self):
        _, _, fps, rom = make_synthetic_cbasic_rom(0xFFFFFFFF)

        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.inspect_bootinfo(b"\x00" * 1024, fingerprints=fps)
        self.assertEqual(ctx.exception.code, "rom_length")

        bad_fp = bytearray(rom)
        bad_fp[0xE00068C0 - cbasic.ROM_BASE] ^= 1
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.inspect_bootinfo(bytes(bad_fp), fingerprints=fps)
        self.assertEqual(ctx.exception.code, "wizard_fingerprint_mismatch")

        bad_val = bytearray(rom)
        struct.pack_into("<I", bad_val, cbasic.BOOTINFO_OFFSET + 4, 0x12345678)
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.inspect_bootinfo(bytes(bad_val), fingerprints=fps)
        self.assertEqual(ctx.exception.code, "unexpected_bootdisk_value")

        for off in (0x00, 0x0C, 0x10, 0x24):
            bad_inv = bytearray(rom)
            bad_inv[cbasic.BOOTINFO_OFFSET + off] ^= 0x01
            with self.assertRaises(cbasic.CBasicError) as ctx:
                cbasic.inspect_bootinfo(bytes(bad_inv), fingerprints=fps)
            self.assertEqual(ctx.exception.code, "bootinfo_invariant")

        _, _, _, before = make_synthetic_cbasic_rom(0x00000000)
        drifted = bytearray(rom)
        drifted[cbasic.BOOTINFO_OFFSET + 0x20] ^= 0x01  # inside first 48 bytes, outside +0x04..+0x07
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.inspect_bootinfo(bytes(drifted), before_bytes=bytes(before), fingerprints=fps)
        self.assertEqual(ctx.exception.code, "bootinfo_unexpected_diff")


class CardStagingAndCollectionTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="cbasic-"))
        self.addCleanup(shutil.rmtree, self.tmp)
        self.card_dir = self.tmp / "card"
        (self.card_dir / "DCIM").mkdir(parents=True)
        self.backup_dir = self.tmp / "backup"
        self.dump_dir = self.tmp / "dumps"
        self.disk_usage_ok = mock.Mock(total=16 * 1000**3, free=2 * 1024**3)

    def _stage(self, task="dump", disk_usage=None, exact_size=True, strict_target=None):
        usage = self.disk_usage_ok if disk_usage is None else disk_usage
        with mock.patch.object(card.shutil, "disk_usage", return_value=usage), \
                mock.patch.object(cbasic.shutil, "disk_usage", return_value=usage), \
                mock.patch.object(card.os.path, "ismount", return_value=True):
            return cbasic.stage_script_files(
                self.card_dir, task, self.backup_dir, exact_size=exact_size, strict_target=strict_target
            )

    def test_exact_script_bytes_and_hashes_for_all_tasks(self):
        # Cross-check R5 2.2.1 signature constants against config/target_contract.json.
        tc = json.loads((ROOT / "config" / "target_contract.json").read_text())["rom_layout"]
        self.assertEqual(cbasic.R5_MAIN_START, tc["main_start"])
        self.assertEqual(cbasic.R5_SIGNATURE_WORDS, tc["signature_words"])
        self.assertEqual(cbasic.R5_FW_SIGNATURE, tc["signature"])

        staged = self._stage("enable_bootdisk")
        self.assertEqual((self.card_dir / "script.req").read_bytes(), b"for DC_scriptdisk")
        self.assertEqual(staged.script_req_sha256,
                         "60e6a567e9c0731d95415e0fb2c687efd2d6309f766edee17d127d77597d1767")
        self.assertEqual(staged.extend_m_sha256,
                         "94bdf5b50e8baefa293a7a1025dd076ed68a72efd7f8b52765d0ea9c99083784")
        en_bytes = (self.card_dir / "extend.m").read_bytes()
        for needle in (b"0x22C94093", b"0xE0100000", b"0x10000", b"0xE3FF8000", b"B:/BOOTFLAG.TXT",
                       b"if sign = expectedSig Then", b"EnableBootDisk()"):
            self.assertIn(needle, en_bytes)
        self.assertNotIn(b"SaveAllRomImageToFile()", en_bytes)

        staged_dis = self._stage("disable_bootdisk")
        self.assertEqual(staged_dis.extend_m_sha256,
                         "9bb7966b4a439aefa1b4e8493d6c52d6e5eebc33af7635ce528c6091aec52adb")
        dis_bytes = (self.card_dir / "extend.m").read_bytes()
        for needle in (b"0x22C94093", b"0xE0100000", b"0xE3FF8000", b"B:/BOOTFLAG.TXT",
                       b"if sign = expectedSig Then", b"DisableBootDisk()"):
            self.assertIn(needle, dis_bytes)
        # Previous extend.m was backed up into backup_dir before replacement.
        backups = list(self.backup_dir.glob("extend.m-*"))
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), cbasic.ENABLE_BOOTDISK_SCRIPT)

        # Test-mode scripts (strict_target=False) remain address-free and never hardcode B:/ or R5 addresses.
        staged_untested_en = self._stage("enable_bootdisk", exact_size=False, strict_target=False)
        self.assertEqual(staged_untested_en.extend_m_sha256,
                         "f2f78fd8c92621cb63396888d6f5c8329c0b01a6ee6b1c47b1be6878d662d5f3")
        staged_untested_dis = self._stage("disable_bootdisk", exact_size=False, strict_target=False)
        self.assertEqual(staged_untested_dis.extend_m_sha256,
                         "604b10173439ee2d8cc4c94ea733e9a44e18c79cd5cb10144016ff975c33f12c")
        for script in cbasic.UNTESTED_SCRIPTS.values():
            for forbidden in (b"0xE0100000", b"0xE3FF8000", b"0x22C94093", b"B:/", b"BOOTFLAG.TXT"):
                self.assertNotIn(forbidden, script)

        staged_dump = self._stage("dump")
        self.assertIn(b"SaveAllRomImageToFile()", (self.card_dir / "extend.m").read_bytes())
        self.assertNotIn(b"BootDisk", (self.card_dir / "extend.m").read_bytes())
        record = json.loads((self.backup_dir / "cbasic-staged.json").read_text())
        self.assertEqual(record["task"], "dump")
        self.assertEqual(record["extend_m_sha256"], staged_dump.extend_m_sha256)

    def test_stage_refusals_and_bootflag_staging_rules(self):
        with self.assertRaises(card.NeedsConfirmation):
            cbasic.stage_script_files(self.card_dir, "dump", self.backup_dir)

        low_space = mock.Mock(total=16 * 1000**3, free=100 * 1024 * 1024)
        with self.assertRaises(cbasic.CBasicError) as ctx:
            self._stage("dump", disk_usage=low_space)
        self.assertEqual(ctx.exception.code, "insufficient_free_space")

        # R5 BootDisk needs only 1 MiB (for BOOTFLAG.TXT), not 300 MiB, and backs up + clears stale BOOTFLAG.TXT.
        (self.card_dir / "BOOTFLAG.TXT").write_bytes(b"stale result\n")
        small_space = mock.Mock(total=16 * 1000**3, free=5 * 1024 * 1024)
        staged_bd = self._stage("enable_bootdisk", disk_usage=small_space)
        self.assertFalse((self.card_dir / "BOOTFLAG.TXT").exists())
        self.assertEqual(len(list(self.backup_dir.glob("BOOTFLAG.TXT-*"))), 1)
        self.assertTrue(any("cleared it from the card" in m for m in staged_bd.messages))

        tiny_space = mock.Mock(total=16 * 1000**3, free=512 * 1024)
        with self.assertRaises(cbasic.CBasicError) as ctx:
            self._stage("enable_bootdisk", disk_usage=tiny_space)
        self.assertEqual(ctx.exception.code, "insufficient_free_space")

        (self.card_dir / "AUTOEXEC.BIN").write_bytes(b"mod")
        with self.assertRaises(cbasic.CBasicError) as ctx:
            self._stage("dump")
        self.assertEqual(ctx.exception.code, "autoexec_present")

    def test_collect_returned_dump_discovers_new_verifies_and_cleans_scripts(self):
        manifest, contract, fps, rom_before = make_synthetic_cbasic_rom(0x00000000)
        _, _, _, rom_after = make_synthetic_cbasic_rom(0xFFFFFFFF)
        (self.card_dir / "gang100.bin").write_bytes(bytes(rom_before))
        staged = self._stage("dump")
        self.assertIn("gang100.bin", staged.baseline_gang1)

        real_check = build_mod.check_rom
        with mock.patch.object(build_mod, "check_rom",
                               lambda p, **k: real_check(p, manifest=manifest, target_contract=contract, **k)), \
                mock.patch.object(cbasic, "WIZARD_FINGERPRINTS", fps):
            # Before camera runs the script, require_new=True refuses cleanly and leaves scripts untouched.
            with self.assertRaises(cbasic.CBasicError) as ctx:
                cbasic.collect_returned_dump(
                    self.card_dir, self.dump_dir,
                    baseline_gang1=staged.baseline_gang1, require_new=True,
                    profile="shutter-feedback",
                )
            self.assertEqual(ctx.exception.code, "no_new_dump")
            self.assertTrue((self.card_dir / "extend.m").exists())

            # Camera runs script and writes gang101.bin.
            (self.card_dir / "GANG101.BIN").write_bytes(bytes(rom_after))
            before_local = self.tmp / "before.bin"
            before_local.write_bytes(bytes(rom_before))
            ret = cbasic.collect_returned_dump(
                self.card_dir, self.dump_dir,
                baseline_gang1=staged.baseline_gang1, require_new=True,
                before_rom=before_local, profile="shutter-feedback",
                backup_dir=self.backup_dir,
            )

        self.assertEqual(ret.card_file.name.lower(), "gang101.bin")
        self.assertEqual(ret.bootinfo.state, "enabled")
        self.assertTrue(ret.bootinfo.before_compared)
        self.assertEqual(ret.sha256, hashlib.sha256(rom_after).hexdigest())
        self.assertEqual(ret.local_path.read_bytes(), bytes(rom_after))
        self.assertEqual(sorted(f.lower() for f in ret.cleaned_files), ["extend.m", "script.req"])
        self.assertFalse((self.card_dir / "extend.m").exists())
        self.assertFalse((self.card_dir / "script.req").exists())

    def test_scan_gang1_files_orders_numerically_and_refuses_symlinks(self):
        for name in ("gang110.bin", "gang101.bin", "gang100.bin"):
            p = self.card_dir / name
            with open(p, "wb") as f:
                f.truncate(cbasic.ROM_BYTES)
        self.assertEqual([p.name for p in cbasic.scan_gang1_files(self.card_dir)],
                         ["gang100.bin", "gang101.bin", "gang110.bin"])
        try:
            (self.card_dir / "gang102.bin").symlink_to(self.card_dir / "gang100.bin")
        except (OSError, NotImplementedError):
            return
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.scan_gang1_files(self.card_dir)
        self.assertEqual(ctx.exception.code, "symlink_refused")

    def test_untested_camera_collect_accepts_non_r5_sizes_and_never_claims_verified(self):
        # 2 MiB non-R5 synthetic dumps (would fail R5 64 MiB length, check_rom, and WIZARD_FINGERPRINTS).
        two_mib = 2 * 1024 * 1024
        before_data = bytearray(b"\xAA" * two_mib)
        (self.card_dir / "gang100.bin").write_bytes(bytes(before_data))
        (self.card_dir / "gang200.bin").write_bytes(b"\x00" * two_mib)  # the other ROM; ignored by its name

        with mock.patch.object(card.shutil, "disk_usage", return_value=self.disk_usage_ok), \
                mock.patch.object(cbasic.shutil, "disk_usage", return_value=self.disk_usage_ok), \
                mock.patch.object(card.os.path, "ismount", return_value=True):
            staged = cbasic.stage_script_files(self.card_dir, "dump", self.backup_dir, exact_size=False)
        self.assertIn("gang100.bin", staged.baseline_gang1)
        # Strict scan still ignores non-64-MiB files.
        self.assertEqual(cbasic.scan_gang1_files(self.card_dir), [])
        self.assertEqual([p.name for p in cbasic.scan_gang1_files(self.card_dir, exact_size=False)], ["gang100.bin"])

        with mock.patch.object(build_mod, "check_rom", side_effect=AssertionError("must not call R5 check_rom")):
            with self.assertRaises(cbasic.CBasicError) as ctx:
                cbasic.collect_returned_dump(
                    self.card_dir, self.dump_dir,
                    baseline_gang1=staged.baseline_gang1, require_new=True,
                    strict_target=False,
                )
            self.assertEqual(ctx.exception.code, "no_new_dump")
            self.assertTrue((self.card_dir / "extend.m").exists())

            after_data = bytearray(before_data)
            after_data[0x1234:0x1238] = b"\xFF\xFF\xFF\xFF"
            after_data[0x100000:0x100002] = b"\x01\x02"
            (self.card_dir / "gang101.bin").write_bytes(bytes(after_data))

            # Step 2 (ROM dump): accepted as not checked, scripts cleaned.
            ret_rom = cbasic.collect_returned_dump(
                self.card_dir, self.dump_dir,
                baseline_gang1=staged.baseline_gang1, require_new=True,
                strict_target=False, backup_dir=self.backup_dir,
            )
            self.assertEqual(ret_rom.card_file.name, "gang101.bin")
            self.assertIs(ret_rom.rom_summary["verified"], False)
            self.assertEqual(ret_rom.rom_summary["bytes"], two_mib)
            self.assertEqual(ret_rom.bootinfo.state, "unverified")
            self.assertIsNone(ret_rom.bootinfo.boot_disk_raw)
            self.assertFalse((self.card_dir / "extend.m").exists())
            self.assertTrue(any("Not checked" in m for m in ret_rom.messages))

            # Step 3 (BootDisk) with before_rom: reports exact diff, never claims enabled.
            before_local = self.tmp / "before_2m.bin"
            before_local.write_bytes(bytes(before_data))
            ret_bd = cbasic.collect_returned_dump(
                self.card_dir, self.dump_dir,
                before_rom=before_local, strict_target=False, check_bootdisk=True,
                clean_scripts=False,
            )
            self.assertEqual(ret_bd.bootinfo.state, "unverified")
            self.assertTrue(ret_bd.bootinfo.before_compared)
            self.assertEqual(ret_bd.bootinfo.changed_bytes, 6)
            self.assertEqual(ret_bd.bootinfo.changed_ranges, 2)
            self.assertEqual(ret_bd.bootinfo.first_diff_offset, 0x1234)
            self.assertFalse(ret_bd.bootinfo.size_changed)
            self.assertTrue(any("6 byte(s) changed in 2 region(s)" in m and "0x1234" in m for m in ret_bd.messages))

            # Identical before/after dumps report zero bytes changed.
            same_local = self.tmp / "same_2m.bin"
            same_local.write_bytes(bytes(after_data))
            facts_same = cbasic.inspect_untested_dump(ret_bd.local_path, before_path=same_local)
            self.assertEqual((facts_same.state, facts_same.changed_bytes, facts_same.changed_ranges), ("unverified", 0, 0))
            self.assertIn("no bytes changed", cbasic.describe_untested_bootinfo(facts_same))

            # Different-size dumps report size_changed and stay unverified.
            bigger_local = self.tmp / "bigger.bin"
            bigger_local.write_bytes(b"\xFF" * (3 * 1024 * 1024))
            facts_sz = cbasic.inspect_untested_dump(ret_bd.local_path, before_path=bigger_local)
            self.assertEqual((facts_sz.state, facts_sz.size_changed), ("unverified", True))
            self.assertIn("different size", cbasic.describe_untested_bootinfo(facts_sz))

            # No before_rom reports unverified without comparison.
            facts_none = cbasic.inspect_untested_dump(ret_bd.local_path)
            self.assertEqual((facts_none.state, facts_none.before_compared), ("unverified", False))
            self.assertIn("cannot check the BootDisk setting", cbasic.describe_untested_bootinfo(facts_none))


def make_bootflag_bytes(
    *,
    action: str = "enable",
    found_sig: int = cbasic.R5_FW_SIGNATURE,
    expected_sig: int = cbasic.R5_FW_SIGNATURE,
    main_firm: int = 0x00000000,
    boot_disk: int = 0xFFFFFFFF,
    firmware: int = 0xFFFFFFFF,
    alt_path: int = 0xFFFFFFFF,
    crlf: bool = False,
) -> bytes:
    nl = "\r\n" if crlf else "\n"
    lines = [
        f"action: {action}",
        f"fw signature: 0x{found_sig:08x} (expected 0x{expected_sig:08x})",
    ]
    if found_sig == expected_sig:
        proc = "EnableBootDisk" if action == "enable" else "DisableBootDisk"
        lines.extend([
            f"{proc}() called",
            f"bootinfo main_firm: 0x{main_firm:08x}",
            f"bootinfo boot_disk: 0x{boot_disk:08x}",
            f"bootinfo firmware: 0x{firmware:08x}",
            f"bootinfo alt_path: 0x{alt_path:08x}",
        ])
    else:
        lines.append("signature mismatch, boot flag NOT changed")
    return (nl.join(lines) + nl).encode("ascii")


class BootFlagResultTests(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="bootflag-"))
        self.addCleanup(shutil.rmtree, self.tmp)
        self.card_dir = self.tmp / "card"
        (self.card_dir / "DCIM").mkdir(parents=True)
        self.backup_dir = self.tmp / "backup"
        self.dest_dir = self.tmp / "results"
        self.disk_usage_ok = mock.Mock(total=16 * 1000**3, free=2 * 1024**3)

    def _stage(self, task: str):
        with mock.patch.object(card.shutil, "disk_usage", return_value=self.disk_usage_ok), \
                mock.patch.object(cbasic.shutil, "disk_usage", return_value=self.disk_usage_ok), \
                mock.patch.object(card.os.path, "ismount", return_value=True):
            return cbasic.stage_script_files(self.card_dir, task, self.backup_dir)

    def test_right_firmware_enable_and_disable_confirmed_and_scripts_cleaned(self):
        # Right firmware: enable
        self._stage("enable_bootdisk")
        raw_en = make_bootflag_bytes(action="enable", boot_disk=0xFFFFFFFF, crlf=True)
        (self.card_dir / "BOOTFLAG.TXT").write_bytes(raw_en)
        ret_en = cbasic.collect_bootflag_result(
            self.card_dir, self.dest_dir, expected_action="enable", backup_dir=self.backup_dir
        )
        self.assertEqual(ret_en.result.outcome, "enabled")
        self.assertEqual(ret_en.result.fw_signature, cbasic.R5_FW_SIGNATURE)
        self.assertEqual(ret_en.result.boot_disk_raw, 0xFFFFFFFF)
        self.assertTrue(ret_en.result.called)
        self.assertEqual(ret_en.local_path.read_bytes(), raw_en)
        self.assertEqual(ret_en.local_path.suffix, ".txt")
        self.assertFalse((self.card_dir / "extend.m").exists())
        self.assertFalse((self.card_dir / "script.req").exists())
        self.assertIn("BootDisk) is ON", ret_en.messages[0])

        # Right firmware: disable (turning off)
        self._stage("disable_bootdisk")
        self.assertFalse((self.card_dir / "BOOTFLAG.TXT").exists(), "stale BOOTFLAG.TXT cleared on staging")
        raw_dis = make_bootflag_bytes(action="disable", boot_disk=0x00000000)
        (self.card_dir / "bootflag.txt").write_bytes(raw_dis)
        ret_dis = cbasic.collect_bootflag_result(
            self.card_dir, self.dest_dir, expected_action="disable", backup_dir=self.backup_dir
        )
        self.assertEqual(ret_dis.result.outcome, "disabled")
        self.assertEqual(ret_dis.result.boot_disk_raw, 0x00000000)
        self.assertTrue(ret_dis.result.called)
        self.assertFalse((self.card_dir / "extend.m").exists())
        self.assertFalse((self.card_dir / "script.req").exists())
        self.assertIn("BootDisk) is OFF", ret_dis.messages[0])
        self.assertIn("Mods will not start", ret_dis.messages[0])

    def test_wrong_firmware_changes_nothing_and_cleans_scripts(self):
        for action, task in (("enable", "enable_bootdisk"), ("disable", "disable_bootdisk")):
            with self.subTest(action=action):
                self._stage(task)
                raw = make_bootflag_bytes(action=action, found_sig=0xE95FEB0E)  # e.g. EOS R6 signature
                (self.card_dir / "BOOTFLAG.TXT").write_bytes(raw)
                ret = cbasic.collect_bootflag_result(
                    self.card_dir, self.dest_dir, expected_action=action, backup_dir=self.backup_dir
                )
                self.assertEqual(ret.result.outcome, "mismatch")
                self.assertFalse(ret.result.called)
                self.assertEqual(ret.result.fw_signature, 0xE95FEB0E)
                self.assertEqual(ret.result.expected_signature, cbasic.R5_FW_SIGNATURE)
                self.assertIsNone(ret.result.boot_disk_raw)
                self.assertFalse((self.card_dir / "extend.m").exists())
                self.assertIn("0xE95FEB0E", ret.messages[0])
                self.assertIn("0x22C94093", ret.messages[0])
                self.assertIn("NOT changed", ret.messages[0])

    def test_missing_bootflag_file_refuses_and_leaves_scripts_untouched(self):
        self._stage("enable_bootdisk")
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.collect_bootflag_result(self.card_dir, self.dest_dir, expected_action="enable")
        self.assertEqual(ctx.exception.code, "no_bootflag_file")
        self.assertTrue((self.card_dir / "extend.m").exists())
        self.assertTrue((self.card_dir / "script.req").exists())

    def test_unconfirmed_enable_and_disable_never_claim_success(self):
        # Command ran, but BootInfo +0x04 did not flip to the target value.
        raw_en_fail = make_bootflag_bytes(action="enable", boot_disk=0x00000000)
        res_en = cbasic.parse_bootflag_result(raw_en_fail, expected_action="enable")
        self.assertEqual(res_en.outcome, "unconfirmed_enable")
        self.assertIn("could NOT be confirmed as on", cbasic.describe_bootflag_result(res_en))

        raw_dis_fail = make_bootflag_bytes(action="disable", boot_disk=0xFFFFFFFF)
        res_dis = cbasic.parse_bootflag_result(raw_dis_fail, expected_action="disable")
        self.assertEqual(res_dis.outcome, "unconfirmed_disable")
        self.assertIn("could NOT be confirmed as off", cbasic.describe_bootflag_result(res_dis))

    def test_damaged_truncated_incomplete_and_contradictory_bootflag_files_refused(self):
        # "Command ran" without BootInfo readback is NOT enough to confirm!
        called_only_enable = (
            b"action: enable\n"
            b"fw signature: 0x22c94093 (expected 0x22c94093)\n"
            b"EnableBootDisk() called\n"
        )
        called_only_disable = (
            b"action: disable\n"
            b"fw signature: 0x22c94093 (expected 0x22c94093)\n"
            b"DisableBootDisk() called\n"
        )
        missing_one_word = (
            b"action: disable\n"
            b"fw signature: 0x22c94093 (expected 0x22c94093)\n"
            b"DisableBootDisk() called\n"
            b"bootinfo main_firm: 0x00000000\n"
            b"bootinfo boot_disk: 0x00000000\n"
            b"bootinfo firmware: 0xffffffff\n"
        )
        contradictory_mismatch = (
            b"action: enable\n"
            b"fw signature: 0x12345678 (expected 0x22c94093)\n"
            b"EnableBootDisk() called\n"
        )
        wrong_expected = make_bootflag_bytes(action="enable", found_sig=0xE95FEB0E, expected_sig=0xE95FEB0E)
        wrong_call_line = (
            b"action: disable\n"
            b"fw signature: 0x22c94093 (expected 0x22c94093)\n"
            b"EnableBootDisk() called\n"
            b"bootinfo main_firm: 0x00000000\n"
            b"bootinfo boot_disk: 0x00000000\n"
            b"bootinfo firmware: 0xffffffff\n"
            b"bootinfo alt_path: 0xffffffff\n"
        )
        for label, payload in (
            ("empty", b""),
            ("binary_nul", b"action: enable\x00\n"),
            ("non_ascii", b"action: enable\n\xff\xfe\n"),
            ("oversized", b"A" * (cbasic.MAX_BOOTFLAG_BYTES + 1)),
            ("truncated_2lines", b"action: enable\nfw signature: 0x22c94093 (expected 0x22c94093)\n"),
            ("bad_action", b"action: erase\nfw signature: 0x22c94093 (expected 0x22c94093)\nEnableBootDisk() called\n"),
            ("bad_sig_line", b"action: enable\nsignature=22c94093\nEnableBootDisk() called\n"),
            ("called_only_enable", called_only_enable),
            ("called_only_disable", called_only_disable),
            ("missing_one_word", missing_one_word),
            ("contradictory_mismatch", contradictory_mismatch),
            ("wrong_expected_sig", wrong_expected),
            ("wrong_call_line", wrong_call_line),
        ):
            with self.subTest(case=label):
                with self.assertRaises(cbasic.CBasicError) as ctx:
                    cbasic.parse_bootflag_result(payload)
                self.assertEqual(ctx.exception.code, "bootflag_invalid")

        # Action mismatch (e.g., staged disable, found enable)
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.parse_bootflag_result(make_bootflag_bytes(action="enable"), expected_action="disable")
        self.assertEqual(ctx.exception.code, "bootflag_action_mismatch")

        # BootInfo invariant failures
        for kwargs in ({"main_firm": 1}, {"firmware": 0}, {"alt_path": 0}):
            with self.assertRaises(cbasic.CBasicError) as ctx:
                cbasic.parse_bootflag_result(make_bootflag_bytes(action="enable", **kwargs))
            self.assertEqual(ctx.exception.code, "bootinfo_invariant")

        # Unexpected boot_disk value (neither 0x00000000 nor 0xFFFFFFFF)
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.parse_bootflag_result(make_bootflag_bytes(action="disable", boot_disk=0x12345678))
        self.assertEqual(ctx.exception.code, "unexpected_bootdisk_value")

        # Symlink refused on card
        real = self.tmp / "real.txt"
        real.write_bytes(make_bootflag_bytes(action="enable"))
        try:
            (self.card_dir / "BOOTFLAG.TXT").symlink_to(real)
        except (OSError, NotImplementedError):
            return
        with self.assertRaises(cbasic.CBasicError) as ctx:
            cbasic.inspect_bootflag_file(self.card_dir / "BOOTFLAG.TXT")
        self.assertEqual(ctx.exception.code, "symlink_refused")


if __name__ == "__main__":
    unittest.main()
