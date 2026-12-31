"""R Mod Assistant state, checks and runner logic, without a display or Tkinter."""
from datetime import datetime
import io
import contextlib
import itertools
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
import features
import firmware_tables
from cardprep import cbasic
from gui import checks, runner, state
from test_audio_profile import build_wav_bytes
from test_cbasic import make_bootflag_bytes, make_synthetic_cbasic_rom
from test_contracts import make_synthetic_contract_and_rom


def ready(s: state.AssistantState, tmp: Path) -> None:
    """Fill every required input with a path and a passing result (no firmware copy needed)."""
    for input_id in s.manifest.inputs:
        s.set_input(input_id, tmp / f"{input_id}.wav")
    s.set_toolchain(tmp / "tc")
    s.set_output_dir(tmp / "out")
    for what, input_id in (("toolchain", None), *(("input", i) for i in s.manifest.inputs)):
        key = s.begin(what, input_id)
        s.finish(what, key, True, "ok", input_id=input_id)


class StateTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)

    def test_every_buildable_gui_selection_is_accepted_by_the_builder_cli(self):
        manifest = features.load()
        options = manifest.options
        indicator, stop = options["record_indicator"], options["record_stop_indicator"]
        combos = 0
        for profile, value, stop_value in itertools.product(manifest.profile_ids, indicator.values, stop.values):
            s = state.AssistantState(manifest)
            s.set_profile(profile)
            try:
                s.set_option("record_indicator", value)
                s.set_option("record_stop_indicator", stop_value)
            except ValueError:
                self.assertTrue(profile not in indicator.profiles or profile not in stop.profiles)
                self.assertTrue(value != indicator.default or stop_value != stop.default)
                continue
            ready(s, self.tmp)
            if manifest.profiles[profile].requires_option and value == indicator.default \
                    and stop_value == stop.default:
                # The extras build needs at least one extra; the GUI says so instead of building.
                self.assertTrue(any("needs at least one" in b for b in s.blockers()), s.blockers())
                continue
            self.assertEqual(s.blockers(), [])
            argv = s.build_argv()
            self.assertNotIn("--rom", argv, "GUI must call the builder without --rom")
            parser = build_mod.build_parser()
            args = parser.parse_args(argv)
            self.assertIsNone(build_mod.cli_selection_error(args), argv)
            self.assertEqual(args.profile, profile)
            for oid, chosen in (("record_indicator", value), ("record_stop_indicator", stop_value)):
                if profile in options[oid].profiles and chosen != options[oid].default:
                    self.assertEqual(getattr(args, oid), chosen)
                else:
                    self.assertIsNone(getattr(args, oid))
            if dict(manifest.profiles[profile].inputs)["startup_wav"] == "forbidden":
                self.assertIsNone(args.startup_wav)
            combos += 1
        # shutter-feedback (both off only) + xpan-crop x 4 start x 2 stop cues + extras without "both off"
        self.assertEqual(combos, 1 + 2 * len(indicator.values) * len(stop.values) - 1)

    def test_incompatible_option_is_disabled_with_a_reason_and_reset_on_profile_change(self):
        s = state.AssistantState()
        s.set_profile("xpan-crop")
        s.set_option("record_indicator", "ding")
        s.set_option("record_stop_indicator", "dong")
        view, stop_view, shot_view, count_view, ratio_view, *marker_views = s.option_views()
        self.assertEqual((view.id, stop_view.id, shot_view.id, count_view.id, ratio_view.id),
                         ("record_indicator", "record_stop_indicator", "screenshot", "shutter_count", "crop_ratio"))
        self.assertEqual([(v.id, v.enabled) for v in marker_views], [("marker_lines", False), ("marker_frame", False), ("false_color", False), ("false_color_key", False),
                                                                   ("scopes", False), ("video_menu", False), ("quick_row", False), ("scopes_fast_modes", False), ("histogram", False), ("cie_diagram", False), ("playback_scopes", False)])
        self.assertTrue(shot_view.enabled)
        self.assertEqual(shot_view.value, "off")
        self.assertTrue(stop_view.enabled)
        self.assertEqual(stop_view.value, "dong")
        self.assertTrue(view.enabled)
        self.assertEqual(view.value, "ding")
        ding = next(c for c in view.choices if c.value == "ding")
        self.assertEqual(ding.status_label, "Tested on an R5")
        chirp = next(c for c in view.choices if c.value == "chirp2")
        self.assertEqual(chirp.status_label, "Experimental")
        s.set_profile("shutter-feedback")
        for view in s.option_views():
            self.assertFalse(view.enabled)
            self.assertIn("extras" if view.id.startswith("marker_") or view.id in ("false_color", "false_color_key", "scopes", "video_menu", "quick_row", "scopes_fast_modes", "histogram", "cie_diagram", "playback_scopes") else "xpan-crop", view.reason)
            self.assertEqual(view.value, "off")
        with self.assertRaisesRegex(ValueError, "xpan-crop"):
            s.set_option("record_indicator", "ding")
        with self.assertRaisesRegex(ValueError, "xpan-crop"):
            s.set_option("record_stop_indicator", "dong")
        with self.assertRaises(ValueError):
            s.set_option("record_indicator", "loud")
        with self.assertRaises(ValueError):
            s.set_profile("xpan")

    def test_wav_pickers_follow_the_profile_policy(self):
        s = state.AssistantState()
        self.assertTrue(all(v.enabled for v in s.input_views()))
        s.set_profile("xpan-crop")
        for view in s.input_views():
            self.assertFalse(view.enabled)
            self.assertIn("xpan-crop", view.reason)
        # A WAV picked earlier is not passed to an xpan-crop build.
        ready(s, self.tmp)
        self.assertNotIn("--startup-wav", s.build_argv())

    def test_stale_check_results_are_ignored_and_rechecked(self):
        s = state.AssistantState()
        # R5 builds never check a firmware copy.
        s.set_rom(self.tmp / "rom.bin")
        self.assertNotIn(("rom", None), s.needs_check())
        # In test mode (strict_rom=False), the optional firmware copy is checked and stale results are ignored.
        s.set_strict_rom(False)
        self.assertIn(("rom", None), s.needs_check())
        key = s.begin("rom")
        self.assertEqual(s.rom_check().status, state.CHECKING)
        self.assertNotIn(("rom", None), s.needs_check())
        s.set_rom(self.tmp / "other.bin")
        self.assertFalse(s.finish("rom", key, True, "Saved (not checked)"))
        self.assertEqual(s.rom_check().status, state.UNCHECKED)
        key = s.begin("rom")
        self.assertTrue(s.finish("rom", key, True, "Saved (not checked)"))
        # Toolchain and WAV checks also ignore stale results when paths change.
        s.set_toolchain(self.tmp / "tc1")
        tc_key = s.begin("toolchain")
        s.set_toolchain(self.tmp / "tc2")
        self.assertFalse(s.finish("toolchain", tc_key, True, "old tc"))
        self.assertEqual(s.toolchain_check().status, state.UNCHECKED)
        self.assertIn(("toolchain", None), s.needs_check())

    def test_startup_toolchain_detection_never_replaces_a_picked_toolchain(self):
        s = state.AssistantState()
        self.assertTrue(s.offer_detected_toolchain(self.tmp / "found", "accepted", None, explicit=False))
        self.assertEqual(s.toolchain_check().status, state.OK)
        s.set_toolchain(self.tmp / "picked")
        self.assertFalse(s.offer_detected_toolchain(self.tmp / "found", "accepted", None, explicit=False))
        self.assertEqual(s.toolchain_path, self.tmp / "picked")
        self.assertEqual(s.toolchain_check().status, state.UNCHECKED)  # the picked one still gets its own check
        self.assertTrue(s.offer_detected_toolchain(self.tmp / "found", "accepted", None, explicit=True))
        self.assertEqual(s.toolchain_path, self.tmp / "found")

    def test_blockers_explain_what_is_missing(self):
        s = state.AssistantState()
        s.set_output_dir(None)
        text = " ".join(s.blockers())
        self.assertNotIn("ROM", text)
        for needle in ("Startup sound", "Shutter sound", "toolchain", "output folder"):
            self.assertIn(needle, text)
        with self.assertRaises(ValueError):
            s.build_argv()
        ready(s, self.tmp)
        self.assertEqual(s.blockers(), [])
        self.assertNotIn("--rom", s.build_argv())
        key = s.begin("toolchain")
        s.finish("toolchain", key, False, "wrong GCC version")
        self.assertTrue(any("wrong GCC version" in b for b in s.blockers()))
        key = s.begin("toolchain")
        s.finish("toolchain", key, True, "GCC 15.2.1")
        s.set_output_dir(ROOT / "src" / "out")
        self.assertTrue(any("source directory" in b for b in s.blockers()))
        (self.tmp / "exists").mkdir()
        s.set_output_dir(self.tmp / "exists")
        self.assertTrue(any("already exists" in b for b in s.blockers()))
        s.building = True
        self.assertIn("A build is already running.", s.blockers())

    def test_test_mode_optional_rom_is_never_checked_on_r5_and_never_passed_to_builder(self):
        s = state.AssistantState()
        ready(s, self.tmp)
        s.set_strict_rom(False)
        s.set_rom(self.tmp / "other.bin")
        self.assertIn(("rom", None), s.needs_check())
        key = s.begin("rom")
        s.finish("rom", key, True, "Saved (not checked)", {"verified": False, "bytes": 2 * 1024 * 1024})
        self.assertEqual(s.rom_check().status, state.OK)
        # Switching back to R5 mode drops the ROM check and builds cleanly without --rom.
        s.set_strict_rom(True)
        self.assertNotIn(("rom", None), s.needs_check())
        self.assertEqual(s.blockers(), [])
        self.assertNotIn("--rom", s.build_argv())

    def test_the_firmware_of_the_camera_can_be_chosen(self):
        s = state.AssistantState()
        ready(s, self.tmp)
        self.assertEqual(s.firmware_values(), ("all", *firmware_tables.firmwares()))
        for value in s.firmware_values():
            s.set_firmware(value)
            self.assertEqual(s.blockers(), [])
            args = build_mod.build_parser().parse_args(s.build_argv())
            self.assertEqual((args.rom, args.firmware), (None, None if value == "all" else value))
            self.assertEqual(s.starts_on()[0]["starts_on"],
                             firmware_tables.firmwares() if value == "all" else list(dict.fromkeys(["2.2.1", value])))
        with self.assertRaises(ValueError):
            s.set_firmware("9.9.9")

    def test_xpan_works_on_the_firmware_that_has_canons_tables_for_it_only(self):
        s = state.AssistantState()
        s.set_profile("xpan-crop")
        ready(s, self.tmp)
        for value in ("all", "2.2.1"):
            s.set_firmware(value)
            self.assertEqual((s.starts_on()[0]["starts_on"], s.blockers()), (["2.2.1"], []))
            self.assertNotIn("--rom", s.build_argv())
        # A version chosen before for another mod is refused, by the builder's own words, and not changed in secret.
        s.set_firmware(firmware_tables.firmwares()[-1])
        self.assertTrue(any("Choose 2.2.1 for XPan" in b for b in s.blockers()))
        s.set_profile("extras")
        s.set_option("shutter_count", "total")
        self.assertEqual((s.blockers(), s.starts_on()[0]["starts_on"][-1]), ([], firmware_tables.firmwares()[-1]))

    def test_a_firmware_on_which_a_mod_does_not_work_and_a_damaged_file_block_the_build(self):
        s = state.AssistantState()
        firmware, option = next((f.firmware, o) for f in firmware_tables.known() for o in f.not_yet if not s.manifest.options[o].needs)
        s.set_profile("extras")
        s.set_option(option, next(v for v in s.manifest.options[option].values if v != "off"))
        ready(s, self.tmp)
        self.assertEqual(s.blockers(), [])
        self.assertNotIn(firmware, s.starts_on()[0]["starts_on"], "left out, not refused")
        s.set_firmware(firmware)
        self.assertTrue(any(f"do not work on firmware {firmware} yet" in b for b in s.blockers()))
        s.set_firmware("all")
        self.assertEqual(s.blockers(), [])
        s = state.AssistantState()
        ready(s, self.tmp)
        with mock.patch.object(firmware_tables, "known", side_effect=ValueError("2.0.0.json does not fit its checksum")):
            self.assertTrue(any("2.0.0.json does not fit" in b for b in s.blockers()))
        self.assertEqual(s.blockers(), [], "checked again once the file is right")

    def test_a_damaged_file_blocks_only_the_builds_that_need_it(self):
        """The same through the app: the user can still build for 2.2.1, for another version, and XPan."""
        folder = self.tmp / "firmware" / firmware_tables.CAMERA
        shutil.copytree(firmware_tables.FIRMWARE_DIR / firmware_tables.CAMERA, folder)
        damaged, good = sorted(folder.glob("*.json"))[:2]
        damaged.write_text(damaged.read_text(encoding="utf-8").replace('"0x', '"0xF', 1), encoding="utf-8")
        s = state.AssistantState()
        s.set_profile("shutter-feedback")
        ready(s, self.tmp)
        with mock.patch.object(firmware_tables, "FIRMWARE_DIR", folder.parent):
            for firmware in ("all", damaged.stem):
                s.set_firmware(firmware)
                self.assertTrue(any(damaged.name in b and "does not fit its checksum" in b for b in s.blockers()), firmware)
            for firmware in ("2.2.1", good.stem):
                s.set_firmware(firmware)
                self.assertEqual((s.blockers(), s.starts_on()[0]["starts_on"][-1]), ([], firmware))
            s.set_firmware("all")
            s.set_profile("xpan-crop")
            ready(s, self.tmp)
            self.assertEqual((s.blockers(), s.starts_on()[0]["starts_on"]), ([], ["2.2.1"]))

    def test_default_output_dir_is_under_ignored_build(self):
        m = features.load()
        path = state.default_output_dir("xpan-crop", {"record_indicator": "ding"}, m, datetime(2026, 11, 18, 9, 5, 7))
        self.assertEqual(path, ROOT / "build" / "gui-xpan-crop-ding-20261118-090507")
        path = state.default_output_dir("xpan-crop", {"record_indicator": "ding", "record_stop_indicator": "dong"}, m,
                                        datetime(2026, 11, 18, 9, 5, 7))
        self.assertEqual(path.name, "gui-xpan-crop-ding-dong-20261118-090507")
        self.assertEqual(state.default_output_dir("shutter-feedback", {"record_indicator": "off"}, m,
                                                  datetime(2026, 1, 2, 3, 4, 5)).name,
                         "gui-shutter-feedback-20260102-030405")
        self.assertIn("build/", (ROOT / ".gitignore").read_text())


class CheckTests(unittest.TestCase):
    def test_rom_and_wav_checks_use_the_builder_admission(self):
        manifest, contract, rom = make_synthetic_contract_and_rom()
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            rom_path = tmp / "rom.bin"
            rom_path.write_bytes(bytes(rom))
            real = build_mod.check_rom
            with mock.patch.object(build_mod, "check_rom",
                                   lambda p, **k: real(p, manifest=manifest, target_contract=contract, **k)):
                good = checks.check_rom(rom_path, profile="shutter-feedback", options={})
                self.assertTrue(good.ok, good.message)
                (tmp / "short.bin").write_bytes(b"\0" * 1024)
                bad = checks.check_rom(tmp / "short.bin", profile="shutter-feedback", options={})
                self.assertFalse(bad.ok)
                self.assertIn("exactly", bad.message)
                missing = checks.check_rom(tmp / "nope.bin", profile="xpan-crop", options={})
                self.assertFalse(missing.ok)
                refused = checks.check_rom(rom_path, profile="shutter-feedback",
                                           options={"record_indicator": None, "record_stop_indicator": "dong"})
                self.assertFalse(refused.ok)
                self.assertIn("--record-stop-indicator requires --profile xpan-crop", refused.message)

            wav = tmp / "a.wav"
            wav.write_bytes(build_wav_bytes(struct.pack("<480h", *range(480))))
            result = checks.check_wav(wav)
            self.assertTrue(result.ok, result.message)
            self.assertEqual(result.facts["duration_ms"], 10)
            stereo = bytearray(build_wav_bytes(struct.pack("<480h", *range(480))))
            struct.pack_into("<H", stereo, 22, 2)  # channels = 2
            wav.write_bytes(bytes(stereo))
            self.assertFalse(checks.check_wav(wav).ok)

    def test_toolchain_candidates_and_detection(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            a = home / "tools" / "xpack-arm-none-eabi-gcc-15.2.1-1.1" / "bin"
            b = home / ".local" / "xPacks" / "@xpack-dev-tools" / "arm-none-eabi-gcc" / "15.2.1-1.1.1" / ".content" / "bin"
            for d in (a, b):
                d.mkdir(parents=True)
            (home / "xpack-arm-none-eabi-gcc-14.2.1-1.1" / "bin").mkdir(parents=True)  # wrong version: not listed
            found = checks.toolchain_candidates(home=home, environ={"PATH": ""}, platform="linux")
            self.assertEqual(found, [a, b])
            self.assertEqual(checks.detect_toolchain([home / "nope"])[0], None)
            refused = checks.check_toolchain(a)  # empty folder
            self.assertFalse(refused.ok)
            self.assertIn("missing", refused.message)

    def test_check_bootinfo_reports_enabled_disabled_and_refusals(self):
        manifest, contract, fps, rom_before = make_synthetic_cbasic_rom(0x00000000)
        _, _, _, rom_after = make_synthetic_cbasic_rom(0xFFFFFFFF)
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            p_before = tmp / "gang100.bin"
            p_after = tmp / "gang101.bin"
            p_before.write_bytes(bytes(rom_before))
            p_after.write_bytes(bytes(rom_after))
            real = build_mod.check_rom
            with mock.patch.object(build_mod, "check_rom",
                                   lambda p, **k: real(p, manifest=manifest, target_contract=contract, **k)), \
                    mock.patch.object(cbasic, "WIZARD_FINGERPRINTS", fps):
                res_dis = checks.check_bootinfo(p_before, profile="shutter-feedback")
                self.assertTrue(res_dis.ok, res_dis.message)
                self.assertEqual(res_dis.facts["boot_disk_state"], "disabled")
                self.assertIn("DISABLED", res_dis.message)

                res_en = checks.check_bootinfo(p_after, before_path=p_before, profile="shutter-feedback")
                self.assertTrue(res_en.ok, res_en.message)
                self.assertEqual(res_en.facts["boot_disk_state"], "enabled")
                self.assertTrue(res_en.facts["before_compared"])
                self.assertIn("ENABLED", res_en.message)

                bad = bytearray(rom_after)
                bad[0xE00068C0 - cbasic.ROM_BASE] ^= 1
                p_bad = tmp / "bad.bin"
                p_bad.write_bytes(bytes(bad))
                res_bad = checks.check_bootinfo(p_bad, profile="shutter-feedback")
                self.assertFalse(res_bad.ok)
                self.assertIn("fingerprint", res_bad.message.lower())

    def test_untested_rom_and_bootinfo_checks_never_claim_verified(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            tiny = tmp / "tiny.bin"
            tiny.write_bytes(b"\x00" * 16384)
            self.assertFalse(checks.check_rom_untested(tiny).ok)
            self.assertFalse(checks.check_rom_untested(tmp / "missing.bin").ok)
            self.assertFalse(checks.check_rom_untested(tmp).ok)

            # Even a 64 MiB all-0xFF file (where R5 offset 0x3FF8004 would read 0xFFFFFFFF!) stays unverified.
            dump_a = tmp / "r6ii_a.bin"
            dump_b = tmp / "r6ii_b.bin"
            two_mib = 2 * 1024 * 1024
            dump_a.write_bytes(b"\xFF" * two_mib)
            data_b = bytearray(b"\xFF" * two_mib)
            data_b[0x400:0x404] = b"\x00\x00\x00\x00"
            dump_b.write_bytes(bytes(data_b))

            rom_res = checks.check_rom_untested(dump_a)
            self.assertTrue(rom_res.ok, rom_res.message)
            self.assertIs(rom_res.facts["verified"], False)
            self.assertEqual(rom_res.facts["bytes"], two_mib)
            self.assertIn("not checked", rom_res.message)

            bd_single = checks.check_bootinfo_untested(dump_a)
            self.assertTrue(bd_single.ok, bd_single.message)
            self.assertEqual(bd_single.facts["boot_disk_state"], "unverified")
            self.assertIsNone(bd_single.facts["boot_disk_raw"])
            self.assertIn("Not verified", bd_single.message)

            bd_diff = checks.check_bootinfo_untested(dump_b, before_path=dump_a)
            self.assertTrue(bd_diff.ok, bd_diff.message)
            self.assertEqual(bd_diff.facts["boot_disk_state"], "unverified")
            self.assertEqual(bd_diff.facts["changed_bytes"], 4)
            self.assertEqual(bd_diff.facts["changed_ranges"], 1)
            self.assertEqual(bd_diff.facts["first_diff_offset"], 0x400)
            self.assertIn("4 byte(s) changed in 1 region(s)", bd_diff.message)

    def test_check_bootflag_and_check_bootdisk_file(self):
        manifest, contract, fps, rom_en = make_synthetic_cbasic_rom(0xFFFFFFFF)
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            bf_en = tmp / "BOOTFLAG_EN.TXT"
            bf_en.write_bytes(make_bootflag_bytes(action="enable", boot_disk=0xFFFFFFFF))
            res_en = checks.check_bootflag(bf_en)
            self.assertTrue(res_en.ok, res_en.message)
            self.assertEqual((res_en.facts["evidence"], res_en.facts["boot_disk_state"]), ("bootflag", "enabled"))

            bf_dis = tmp / "BOOTFLAG_DIS.TXT"
            bf_dis.write_bytes(make_bootflag_bytes(action="disable", boot_disk=0x00000000))
            res_dis = checks.check_bootdisk_file(bf_dis)
            self.assertTrue(res_dis.ok, res_dis.message)
            self.assertEqual((res_dis.facts["evidence"], res_dis.facts["boot_disk_state"]), ("bootflag", "disabled"))

            bf_mis = tmp / "BOOTFLAG_MIS.TXT"
            bf_mis.write_bytes(make_bootflag_bytes(action="enable", found_sig=0xE95FEB0E))
            res_mis = checks.check_bootflag(bf_mis)
            self.assertFalse(res_mis.ok)
            self.assertEqual((res_mis.facts["evidence"], res_mis.facts["outcome"]), ("bootflag", "mismatch"))
            self.assertIn("NOT changed", res_mis.message)

            bf_unc = tmp / "BOOTFLAG_UNC.TXT"
            bf_unc.write_bytes(make_bootflag_bytes(action="disable", boot_disk=0xFFFFFFFF))
            res_unc = checks.check_bootflag(bf_unc)
            self.assertFalse(res_unc.ok)
            self.assertEqual(res_unc.facts["outcome"], "unconfirmed_disable")

            bf_bad = tmp / "BOOTFLAG_BAD.TXT"
            bf_bad.write_bytes(b"action: enable\nfw signature: 0x22c94093 (expected 0x22c94093)\nEnableBootDisk() called\n")
            res_bad = checks.check_bootdisk_file(bf_bad)
            self.assertFalse(res_bad.ok)
            self.assertEqual(res_bad.facts["evidence"], "bootflag")
            self.assertIn("BootInfo readback values are missing", res_bad.message)

            res_missing = checks.check_bootdisk_file(tmp / "MISSING.TXT")
            self.assertFalse(res_missing.ok)
            self.assertEqual(res_missing.facts["evidence"], "bootflag")

            # 64 MiB ROM dump still dispatches to strict check_bootinfo.
            rom_path = tmp / "gang101.bin"
            rom_path.write_bytes(bytes(rom_en))
            real = build_mod.check_rom
            with mock.patch.object(build_mod, "check_rom",
                                   lambda p, **k: real(p, manifest=manifest, target_contract=contract, **k)), \
                    mock.patch.object(cbasic, "WIZARD_FINGERPRINTS", fps):
                res_rom = checks.check_bootdisk_file(rom_path, profile="shutter-feedback")
            self.assertTrue(res_rom.ok, res_rom.message)
            self.assertEqual(res_rom.facts["boot_disk_state"], "enabled")
            self.assertNotIn("evidence", res_rom.facts)


class RunnerTests(unittest.TestCase):
    def test_condense_log_lines(self):
        line = json.dumps(["/x/bin/arm-none-eabi-gcc", "-c", "a.c", "-o", "/out/a.o"])
        self.assertEqual(runner.condense_log_line(line), "gcc a.o")
        self.assertEqual(runner.condense_log_line(json.dumps(["/x/arm-none-eabi-nm", "-n", "/o/h.elf"])), "nm h.elf")
        self.assertIsNone(runner.condense_log_line("   \n"))
        self.assertEqual(runner.condense_log_line("warning: x"), "warning: x")

    def test_run_build_streams_and_reports_refusals(self):
        with tempfile.TemporaryDirectory() as tmp:
            lines = []
            outcome = runner.run_build(["--profile", "xpan-crop", "--toolchain", "t",
                                        "--output", str(Path(tmp) / "out"), "--startup-wav", "a.wav"],
                                       Path(tmp) / "out", lines.append, poll_seconds=0.01)
            self.assertEqual(outcome.returncode, 2)
            self.assertIn("forbids --startup-wav", outcome.error_text())
            self.assertTrue(any("forbids" in l for l in lines))
            self.assertFalse((Path(tmp) / "out").exists())

    def test_summary_memory_and_contents_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            image = b"\x01" * 64
            import hashlib
            record = {
                "profile": "crop-only", "build_profile": "xpan-crop",
                "format": {"sha256": hashlib.sha256(image).hexdigest()},
                "record_indicator": {"cue": "ding", "stop_cue": "dong"},
                "reservation": {"remaining_user_bytes": 907256},
                "witness": {"source_manifest_sha256": "ab" * 32},
                "caller_input_hashes": {"rom": {"sha256": "cd" * 32}, "toolchain": {"gcc_version": "15.2.1"}},
            }
            (out / "build.json").write_text(json.dumps(record))
            (out / "autoexec.bin").write_bytes(image)
            s = runner.summarize(out)
            self.assertTrue(s.sha256_matches_build_json)
            self.assertEqual(s.heap_floor, 524304)
            self.assertEqual(s.heap_margin, 907256 - 524304)
            self.assertEqual(s.options, {"record_indicator": "ding", "record_stop_indicator": "dong", "screenshot": "off",
                                         "shutter_count": "off", "crop_ratio": "off"})  # a build from before the options
            self.assertIn("382,952", runner.memory_line(s))
            path = runner.write_contents(s, features.load())
            text = path.read_text()
            for needle in ("still needs a camera test", "xpan-crop", "Ding", "Dong", "Tested on an R5", "ab" * 32,
                           "BootDisk", "earlier versions", "stop cue alone is untested"):
                self.assertIn(needle, text)
            with self.assertRaises(FileExistsError):
                runner.write_contents(s, features.load())
            self.assertIn("Camera: Canon EOS R5 firmware 2.2.1 only.", text)
            (out / "autoexec.bin").write_bytes(b"\x02" * 64)
            self.assertFalse(runner.summarize(out).sha256_matches_build_json)
            # Without a dump, for several firmwares: the file says which ones and that nobody has tried them.
            record["caller_input_hashes"]["rom"] = None
            record["firmware"] = {"starts_on": ["2.2.1", "1.0.1"], "has_run_on_a_camera": ["2.2.1"], "left_out": {"1.0.0": "why"},
                                  "without": {"scopes_fast_modes": {"1.0.1": "not compared"}}}
            (out / "build.json").write_text(json.dumps(record))
            text = runner.contents_text(runner.summarize(out), features.load())
            for needle in ("starts on firmware 2.2.1, 1.0.1", "Nobody has tried 1.0.1 yet", "Left out: 1.0.0 (why)",
                           "On firmware 1.0.1 it works without the diagrams in 8K MP4 and in 4K at 100p and 120p (not compared)",
                           "Built without a firmware copy"):
                self.assertIn(needle, text)
            self.assertNotIn("keep the ROM private", text)

            # Builds made without a firmware copy omit caller_input_hashes.rom (or set it to null).
            for variant, caller_hashes in (
                ("omitted", {"toolchain": {"gcc_version": "15.2.1"}}),
                ("null", {"rom": None, "toolchain": {"gcc_version": "15.2.1"}}),
            ):
                with self.subTest(rom_field=variant):
                    out_norom = Path(tmp) / f"norom-{variant}"
                    out_norom.mkdir()
                    rec = {**record, "caller_input_hashes": caller_hashes}
                    (out_norom / "build.json").write_text(json.dumps(rec))
                    (out_norom / "autoexec.bin").write_bytes(image)
                    sn = runner.summarize(out_norom)
                    self.assertTrue(sn.sha256_matches_build_json)
                    self.assertIsNone(sn.rom_sha256)
                    txt = runner.write_contents(sn, features.load()).read_text()
                    self.assertIn("Built without a firmware copy", txt)
                    self.assertNotIn("None", txt)


class NoTkinterTests(unittest.TestCase):
    def test_logic_modules_do_not_import_tkinter(self):
        for name in ("state", "checks", "runner", "card", "wizard"):
            source = (ROOT / "tools" / "gui" / f"{name}.py").read_text()
            self.assertNotIn("tkinter", source, name)
        self.assertNotIn("tkinter", (ROOT / "tools" / "cardprep" / "cbasic.py").read_text(), "cbasic")


if __name__ == "__main__":
    unittest.main()
