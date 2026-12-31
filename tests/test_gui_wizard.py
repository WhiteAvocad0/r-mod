"""The setup wizard's step logic, without a display: gating, resume, the short path, blocked steps."""
from dataclasses import replace
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import firmware_tables
from gui import runner, wizard as wz
from gui.state import AssistantState


class FakeSummary:
    def __init__(self, out: Path, profile="xpan-crop", options=None, sha="ab" * 32, ok=True, firmware=None, wanted="all"):
        self.output_dir, self.profile, self.sha256 = out, profile, sha
        self.options = {"record_indicator": "off", "record_stop_indicator": "off", "screenshot": "off",
                        "shutter_count": "off", "crop_ratio": "off"} if options is None else options
        self.sha256_matches_build_json = ok
        self.firmware = {"wanted": wanted, "starts_on": ["2.2.1"] if firmware is None else firmware}


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="wizard-"))
        self.addCleanup(shutil.rmtree, self.tmp)
        self.file = self.tmp / "wizard.json"
        self.a = AssistantState()
        self.a.set_profile("xpan-crop")
        self.w = wz.Wizard(self.a, state_file=self.file)

    def toolchain_ok(self, ok=True):
        self.a.set_toolchain(self.tmp / "bin")
        self.a.finish("toolchain", self.a.toolchain_key(), ok, "GCC 15.2.1" if ok else "wrong GCC version")

    def one_time(self):
        self.w.set_camera_confirmed(True)
        self.w.set_bootdisk("confirmed")

    def walk(self, *steps):
        for step in steps:
            self.assertEqual(self.w.current, step)
            self.assertTrue(self.w.next(), (step, self.w.next_blockers()))


class Steps(Base):
    def test_seven_steps_in_order_with_no_placeholders(self):
        self.assertEqual([s.id for s in wz.STEPS], [wz.CAMERA, wz.BOOTDISK, wz.FEATURES, wz.BUILD,
                                                    wz.CARD, wz.TEST, wz.REPORT])
        self.assertEqual([s.number for s in wz.STEPS], list(range(1, 8)))
        self.assertEqual([s.id for s in wz.STEPS if s.camera_visit], [wz.BOOTDISK, wz.TEST])
        self.assertEqual([s.group for s in wz.STEPS], [wz.START, wz.CAMERA_SETUP, wz.MAKE,
                                                       wz.MAKE, wz.PUT_ON, wz.PUT_ON, wz.FEEDBACK])
        self.assertEqual([s.id for s in wz.STEPS if s.placeholder], [])
        self.assertIn("EnableBootDisk", wz.GUIDE[wz.BOOTDISK].details)
        self.assertIn("SaveAllRomImageToFile", wz.TEST_MODE_GUIDE[wz.ROM].details)
        self.assertEqual(set(wz.GUIDE), set(wz.STEP_BY_ID))

    def test_card_size_and_numbered_steps(self):
        cards = {step: wz.GUIDE[step].card for step in wz.STEP_BY_ID}
        self.assertEqual(cards, {wz.CAMERA: None, wz.BOOTDISK: wz.SMALL_CARD,
                                 wz.FEATURES: None, wz.BUILD: None, wz.CARD: wz.ANY_CARD, wz.TEST: wz.ANY_CARD,
                                 wz.REPORT: None})
        overview = {n.card for n in wz.GUIDE[wz.CAMERA].needs if n.card}
        self.assertEqual(overview, {wz.SMALL_CARD, wz.ANY_CARD}, "step 1 names both card sizes")
        for step in (wz.CAMERA, wz.FEATURES, wz.BUILD, wz.CARD, wz.TEST):
            todo = wz.GUIDE[step].todo
            self.assertIsInstance(todo, tuple, step)
            self.assertGreaterEqual(len(todo), 3, step)

    def test_initial_statuses(self):
        st = {k: v.status for k, v in self.w.statuses().items()}
        self.assertEqual(st[wz.CAMERA], wz.NEEDS_ACTION)
        self.assertEqual(st[wz.BUILD], wz.BLOCKED)
        self.assertEqual(st[wz.CARD], wz.BLOCKED)
        self.assertEqual(st[wz.TEST], wz.BLOCKED)
        self.assertEqual(self.w.current, wz.CAMERA)


class Gating(Base):
    def test_new_r5_user_walks_all_seven_steps_without_firmware_copy(self):
        self.assertFalse(self.w.next())
        self.assertIn("Choose your camera", self.w.next_blockers()[0])
        self.w.set_camera_confirmed(True)
        self.walk(wz.CAMERA)
        # Step 2 is BootDisk directly (no firmware copy step).
        self.assertEqual(self.w.current, wz.BOOTDISK)
        self.assertFalse(self.w.next())
        bf = self.tmp / "bootflag-enable.txt"
        self.w.set_bootdisk("verified", rom_path=bf, rom_sha256="11" * 32, evidence="bootflag")
        self.assertIn("BOOTFLAG.TXT readback", self.w.status(wz.BOOTDISK).message)
        self.walk(wz.BOOTDISK)
        self.assertEqual(self.w.status(wz.FEATURES).status, wz.NEEDS_ACTION, "not confirmed yet")
        self.assertEqual(self.w.next_blockers(), [], "Next is what confirms the choice")
        self.walk(wz.FEATURES)
        self.assertTrue(self.w.saved.features_confirmed)
        self.assertIn("compiler", self.w.status(wz.BUILD).message, "the build step asks for the compiler itself")
        self.toolchain_ok()
        self.a.set_output_dir(self.tmp / "out")
        self.assertEqual(self.a.blockers(), [])
        self.assertNotIn("--rom", self.a.build_argv())
        self.assertIsNone(self.a.rom_path)
        self.assertEqual(self.w.status(wz.BUILD).status, wz.NEEDS_ACTION)
        self.w.set_build(FakeSummary(self.tmp / "out"))
        self.walk(wz.BUILD)
        self.assertEqual(self.w.next_blockers(), ["Choose your SD card and get it ready."])
        self.w.set_card_prepared("elsewhere")
        self.assertEqual(self.w.next_blockers(), ["Now put the mod on the card."])
        with self.assertRaises(ValueError):
            self.w.set_copied("cd" * 32)  # not the current build
        self.w.set_copied("ab" * 32)
        self.walk(wz.CARD)
        for i in range(len(wz.TEST_CHECKLIST)):
            self.w.set_test_item(i, True)
        self.assertEqual(self.w.status(wz.TEST).status, wz.DONE)
        self.walk(wz.TEST)
        self.assertTrue(self.w.is_last())
        self.assertEqual(self.w.status(wz.REPORT).status, wz.NEEDS_ACTION)
        self.assertEqual(self.w.next_blockers(), [], "the report is optional: Finish can be pressed")
        self.assertFalse(self.w.next(), "the last step has no next")
        self.assertEqual(self.w.current, wz.REPORT)
        facts = self.w.report_facts()
        self.assertEqual(facts.steps["rom"], "skipped")
        self.assertEqual(facts.steps["bootdisk"], "ok")
        self.assertIsNone(facts.rom_size)
        self.assertIsNone(facts.rom_sha256)
        self.w.set_report_sent("RM-ABCDEFGH")
        self.assertEqual(self.w.status(wz.REPORT).status, wz.DONE)
        self.assertTrue(self.w.back())
        self.assertEqual(self.w.current, wz.TEST)
        self.assertTrue(self.w.back())
        self.assertEqual(self.w.current, wz.CARD)

    def test_blocked_step_when_a_check_fails(self):
        self.one_time()
        self.assertEqual(self.w.status(wz.BUILD).status, wz.BLOCKED)
        self.assertIn(wz.STEP_BY_ID[wz.FEATURES].title, self.w.status(wz.BUILD).message)
        self.assertFalse(self.w.can_goto(wz.BUILD))
        self.w.confirm_features()
        self.toolchain_ok(False)
        build = self.w.status(wz.BUILD)
        self.assertEqual(build.status, wz.NEEDS_ACTION, "a refused compiler is fixed on the build step")
        self.assertIn("compiler was refused", build.message)
        self.assertTrue(self.w.can_goto(wz.BUILD))
        self.assertFalse(self.w.goto(wz.CARD))
        self.toolchain_ok()
        self.assertTrue(self.w.goto(wz.BUILD))

    def test_no_mod_waits_for_a_firmware_copy(self):
        self.one_time()
        self.toolchain_ok()
        self.walk(wz.CAMERA, wz.BOOTDISK, wz.FEATURES)
        for profile, option in (("xpan-crop", None), ("extras", "screenshot")):
            self.a.set_profile(profile)
            if option:
                self.a.set_option(option, "rate")
            self.assertEqual(self.w.status(wz.BUILD).message, "Press Build my mod.", profile)

    def test_a_build_of_the_extras_counts_though_it_cannot_have_every_option(self):
        self.a.set_profile("extras")
        self.a.set_option("screenshot", "rate")
        built = {o: v for o, v in self.a.options.items() if "extras" in self.a.manifest.options[o].profiles}
        self.assertNotIn("crop_ratio", built)
        image = b"\x01" * 64
        for trigger, done in (("rate", True), ("off", False)):
            (self.tmp / "autoexec.bin").write_bytes(image)
            (self.tmp / "build.json").write_text(json.dumps({
                "profile": "extras", "format": {"sha256": hashlib.sha256(image).hexdigest()}, "screenshot": {"trigger": trigger},
                "firmware": self.a.starts_on()[0], "reservation": {"remaining_user_bytes": 907256},
                "witness": {"source_manifest_sha256": "ab" * 32}, "caller_input_hashes": {"toolchain": {"gcc_version": "15.2.1"}}}))
            summary = runner.summarize(self.tmp)  # as the app reads it from a real build
            self.assertEqual(summary.options, {**built, "screenshot": trigger})
            self.w.set_build(summary)
            self.assertEqual(self.w.status(wz.BUILD).status == wz.DONE, done)
        self.w.set_build(FakeSummary(self.tmp / "out", profile="extras", options=built))
        self.assertEqual(self.w.status(wz.BUILD).status, wz.DONE)
        self.w.saved.no_mods = True
        self.assertNotEqual(self.w.status(wz.BUILD).status, wz.DONE, "every mod was unticked")

    def test_a_build_counts_only_for_the_chosen_firmware(self):
        self.a.set_profile("extras")
        self.a.set_option("screenshot", "rate")
        build = lambda firmware: FakeSummary(self.tmp / "out", profile="extras", options=dict(self.a.options), firmware=firmware)
        other = firmware_tables.firmwares()[1]
        self.w.set_build(build(["2.2.1"]))  # the builder may leave out more than the app foresees
        self.w.features_changed()
        self.assertIsNotNone(self.w.build_summary)
        self.w.set_camera("EOS R5", other)
        self.assertNotEqual(self.w.status(wz.BUILD).status, wz.DONE, "it would not start on this camera")
        self.w.set_build(build(["2.2.1", other]))
        self.assertEqual(self.w.status(wz.BUILD).status, wz.DONE)
        self.a.set_firmware("2.2.1")
        self.w.features_changed()
        self.assertIsNone(self.w.build_summary)
        self.w.save()
        a = AssistantState()
        wz.Wizard(a, state_file=self.file).load()
        self.assertEqual(a.firmware, "2.2.1", "kept for the next start")
        self.file.write_text(self.file.read_text().replace('"firmware": "2.2.1"', '"firmware": "9.9.9"'))
        wz.Wizard(a, state_file=self.file).load()
        self.assertEqual(a.firmware, "all", "a version whose file is gone")

    def test_a_build_from_an_app_without_the_firmware_choice_stays_good(self):
        self.w.set_build(FakeSummary(self.tmp / "out", wanted="2.2.1"))
        self.w.save()
        data = json.loads(self.file.read_text())
        del data["firmware"]
        for build_dir, firmware, status in ((data["build_dir"], "2.2.1", wz.DONE), (None, "all", wz.NEEDS_ACTION)):
            self.file.write_text(json.dumps({**data, "build_dir": build_dir}))
            a = AssistantState()
            w = wz.Wizard(a, state_file=self.file)
            w.load(verify_build=lambda out: (FakeSummary(out, wanted="2.2.1"), None))
            self.assertEqual(a.firmware, firmware)
            self.assertEqual(w.status(wz.BUILD).status == wz.DONE, status == wz.DONE)

    def test_changing_features_invalidates_build_copy_and_test(self):
        self.one_time()
        self.w.confirm_features()
        self.toolchain_ok()
        self.w.set_build(FakeSummary(self.tmp / "out"))
        self.w.set_copied("ab" * 32)
        self.w.set_test_item(0, True)
        self.a.set_option("record_indicator", "ding")
        self.w.features_changed()
        self.assertEqual(self.w.status(wz.FEATURES).status, wz.NEEDS_ACTION)
        self.assertEqual(self.w.status(wz.BUILD).status, wz.BLOCKED, "features must be confirmed again")
        self.assertIsNone(self.w.build_summary, "the old build is for other features")
        self.assertEqual(self.w.status(wz.CARD).status, wz.BLOCKED)
        self.assertEqual(self.w.saved.test_checked, [])

    def test_wav_inputs_gate_features_for_custom_sounds(self):
        self.a.set_profile("shutter-feedback")
        self.w.confirm_features()
        self.assertEqual(self.w.status(wz.FEATURES).status, wz.NEEDS_ACTION)
        self.assertIn("Pick the", self.w.status(wz.FEATURES).message)
        self.w.saved.no_mods = True
        self.assertEqual(self.w.status(wz.FEATURES).message, "Tick at least one mod.")
        self.w.saved.no_mods = False
        for input_id in self.a.input_paths:
            self.a.set_input(input_id, self.tmp / f"{input_id}.wav")
            self.a.finish("input", self.a.input_key(input_id), True, "WAV accepted", input_id=input_id)
        self.assertEqual(self.w.status(wz.FEATURES).status, wz.DONE)

    def test_bootdisk_verified_disabled_and_rechecked_on_resume(self):
        with self.assertRaises(ValueError):
            self.w.set_bootdisk("verified")
        with self.assertRaises(ValueError):
            self.w.set_bootdisk("verified", rom_path=self.tmp / "gang101.bin", rom_sha256="ab" * 32, evidence="rom")
        with self.assertRaises(ValueError):
            self.w.set_bootdisk("hacked")

        self.w.set_bootdisk("disabled")
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.NEEDS_ACTION)
        self.assertIn("0x00000000", self.w.status(wz.BOOTDISK).message)
        self.assertFalse(self.w.next())

        bf_en = self.tmp / "bootflag-enable.txt"
        self.w.set_bootdisk("verified", rom_path=bf_en, rom_sha256="11" * 32, evidence="bootflag")
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.DONE)
        self.assertIn("BOOTFLAG.TXT readback", self.w.status(wz.BOOTDISK).message)
        self.assertEqual(self.w.saved.bootdisk_rom_path, str(bf_en))

        # Resume trusts verified state only if verify_bootdisk confirms BOOTFLAG.TXT.
        w_ok = wz.Wizard(AssistantState(), state_file=self.file)
        w_ok.load(verify_bootdisk=lambda p, sha: (p == bf_en and sha == "11" * 32))
        self.assertEqual((w_ok.saved.bootdisk, w_ok.saved.bootdisk_evidence), ("verified", "bootflag"))

        w_bad = wz.Wizard(AssistantState(), state_file=self.file)
        w_bad.load(verify_bootdisk=lambda _p, _sha: False)
        self.assertEqual(w_bad.saved.bootdisk, "unknown")
        self.assertIsNone(w_bad.saved.bootdisk_rom_path)
        self.assertIsNone(w_bad.saved.bootdisk_rom_sha256)

        # Turning off via BOOTFLAG.TXT records disabled state and re-checks on resume.
        bf_dis = self.tmp / "bootflag-disable.txt"
        self.w.set_bootdisk("disabled", rom_path=bf_dis, rom_sha256="22" * 32, evidence="bootflag")
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.NEEDS_ACTION)
        self.assertIn("BOOTFLAG.TXT readback", self.w.status(wz.BOOTDISK).message)
        self.assertIn("Mods will not start", self.w.status(wz.BOOTDISK).message)

        w_dis_ok = wz.Wizard(AssistantState(), state_file=self.file)
        w_dis_ok.load(verify_bootdisk_disabled=lambda p, sha: (p == bf_dis and sha == "22" * 32))
        self.assertEqual((w_dis_ok.saved.bootdisk, w_dis_ok.saved.bootdisk_evidence), ("disabled", "bootflag"))

        w_dis_bad = wz.Wizard(AssistantState(), state_file=self.file)
        w_dis_bad.load(verify_bootdisk_disabled=lambda _p, _sha: False)
        self.assertEqual(w_dis_bad.saved.bootdisk, "unknown")

        # Missing path/hash in saved JSON is also downgraded to unknown on load.
        self.file.write_text(json.dumps({"version": 1, "bootdisk": "verified", "bootdisk_evidence": "bootflag"}))
        w_incomplete = wz.Wizard(AssistantState(), state_file=self.file)
        w_incomplete.load()
        self.assertEqual(w_incomplete.saved.bootdisk, "unknown")


class Resume(Base):
    def test_progress_survives_and_is_rechecked_without_rom(self):
        self.one_time()
        self.w.confirm_features()
        self.toolchain_ok()
        out = self.tmp / "out"
        self.w.set_build(FakeSummary(out))
        self.w.set_copied("ab" * 32)
        self.w.goto(wz.CARD)
        saved = json.loads(self.file.read_text())
        self.assertEqual(saved["current"], wz.CARD)
        self.assertIsNone(saved["rom_path"])
        # Reopen: toolchain and build are re-checked; no firmware copy check runs.
        a2 = AssistantState()
        w2 = wz.Wizard(a2, state_file=self.file)
        w2.load(verify_build=lambda p: (FakeSummary(p), None))
        self.assertTrue(w2.saved.camera_confirmed)
        self.assertIsNone(a2.rom_path)
        self.assertNotIn(("rom", None), a2.needs_check())
        self.assertIn(("toolchain", None), a2.needs_check())
        self.assertEqual(w2.saved.copied_sha256, "ab" * 32, "the same build was copied")
        a2.finish("toolchain", a2.toolchain_key(), True, "GCC 15.2.1")
        self.assertEqual(w2.status(wz.CARD).status, wz.DONE)
        self.assertEqual(w2.current, wz.CARD)

    def test_old_saved_progress_with_and_without_firmware_copy_reopens_cleanly(self):
        # 1. Old saved progress stopped at removed step "rom" with a real user file on disk:
        #    reopens on BootDisk, ignores the old path, runs no ROM check, never deletes the file.
        user_rom = self.tmp / "my-private-gang100.bin"
        user_rom.write_bytes(b"keep-user-firmware-file-untouched")
        self.file.write_text(json.dumps({
            "version": wz.STATE_VERSION,
            "camera_model": "EOS R5",
            "camera_firmware": "2.2.1",
            "camera_confirmed": True,
            "current": "rom",
            "rom_path": str(user_rom),
        }))
        a1 = AssistantState()
        w1 = wz.Wizard(a1, state_file=self.file)
        w1.load(verify_bootdisk=lambda _p, _sha: (_ for _ in ()).throw(AssertionError("must not check old ROM")))
        self.assertEqual(w1.current, wz.BOOTDISK)
        self.assertIsNone(a1.rom_path)
        self.assertIsNone(w1.saved.rom_path)
        self.assertNotIn(("rom", None), a1.needs_check())
        self.assertTrue(user_rom.is_file())
        self.assertEqual(user_rom.read_bytes(), b"keep-user-firmware-file-untouched")

        # 2. Old saved progress halfway through (on Build) with an old ROM path AND legacy ROM-verified BootDisk:
        #    never opens the old ROM file, keeps the user on Build, migrates BootDisk to confirmed, Update my card works.
        self.file.write_text(json.dumps({
            "version": wz.STATE_VERSION,
            "camera_model": "EOS R5",
            "camera_firmware": "2.2.1",
            "camera_confirmed": True,
            "current": "build",
            "profile": "xpan-crop",
            "features_confirmed": True,
            "rom_path": str(user_rom),
            "bootdisk": "verified",
            "bootdisk_rom_path": str(user_rom),
            "bootdisk_rom_sha256": "ab" * 32,
        }))
        a2 = AssistantState()
        w2 = wz.Wizard(a2, state_file=self.file)
        w2.load(verify_bootdisk=lambda _p, _sha: (_ for _ in ()).throw(AssertionError("must not check old ROM")))
        self.assertEqual(w2.current, wz.BUILD)
        self.assertIsNone(a2.rom_path)
        self.assertEqual(w2.saved.bootdisk, "confirmed")
        self.assertIsNone(w2.saved.bootdisk_rom_path)
        self.assertEqual(w2.status(wz.BOOTDISK).status, wz.DONE)
        self.assertNotEqual(w2.status(wz.BUILD).status, wz.BLOCKED)
        self.assertEqual(w2.start_update(), [])
        self.assertTrue(user_rom.is_file())
        self.assertEqual(user_rom.read_bytes(), b"keep-user-firmware-file-untouched")

        # 3. Old saved progress WITHOUT any firmware copy (e.g. halfway on Features): reopens cleanly and can update.
        self.file.write_text(json.dumps({
            "version": wz.STATE_VERSION,
            "camera_model": "EOS R5",
            "camera_firmware": "2.2.1",
            "camera_confirmed": True,
            "current": "features",
            "bootdisk": "confirmed",
        }))
        a3 = AssistantState()
        w3 = wz.Wizard(a3, state_file=self.file)
        w3.load()
        self.assertEqual(w3.current, wz.FEATURES)
        self.assertIsNone(a3.rom_path)
        self.assertEqual(w3.start_update(), [])

    def test_progress_saved_on_a_merged_step_reopens_on_its_new_home(self):
        for old, new in (("rom", wz.BOOTDISK), ("toolchain", wz.BUILD), ("bootcard", wz.CARD), ("copy", wz.CARD)):
            self.file.write_text(json.dumps({"version": 1, "current": old}))
            w2 = wz.Wizard(AssistantState(), state_file=self.file)
            w2.load()
            self.assertEqual(w2.saved.current, new, old)

    def test_a_changed_build_is_not_trusted(self):
        self.one_time()
        self.w.set_build(FakeSummary(self.tmp / "out"))
        self.w.set_copied("ab" * 32)
        w2 = wz.Wizard(AssistantState(), state_file=self.file)
        w2.load(verify_build=lambda p: (None, "The previous build no longer matches its build.json; build again."))
        self.assertIsNone(w2.build_summary)
        self.assertIsNone(w2.saved.copied_sha256)
        self.assertIn("no longer matches", w2.status(wz.BUILD).message + (w2.build_note or ""))

    def test_missing_or_damaged_state_file_starts_fresh(self):
        w2 = wz.Wizard(AssistantState(), state_file=self.tmp / "none.json")
        w2.load()
        self.assertEqual(w2.current, wz.CAMERA)
        self.file.write_text("{not json")
        w3 = wz.Wizard(AssistantState(), state_file=self.file)
        w3.load()
        self.assertFalse(w3.saved.camera_confirmed)
        self.file.write_text(json.dumps({"version": 99, "camera_confirmed": True}))
        w3.load()
        self.assertFalse(w3.saved.camera_confirmed)
        self.file.write_text(json.dumps({"version": 1, "current": "nonsense", "bootdisk": "hacked"}))
        w3.load()
        self.assertEqual((w3.current, w3.saved.bootdisk), (wz.CAMERA, "unknown"))


class ReturningUser(Base):
    def test_update_path_needs_the_one_time_steps(self):
        reasons = self.w.start_update()
        self.assertTrue(reasons)
        self.assertEqual(self.w.saved.mode, "full")
        self.one_time()
        self.assertEqual(self.w.start_update(), [])
        self.assertEqual(self.w.path(), [wz.FEATURES, wz.BUILD, wz.CARD])
        self.assertEqual(self.w.current, wz.FEATURES)

    def test_update_path_walks_to_the_card(self):
        self.one_time()
        self.toolchain_ok()
        self.w.set_card_prepared("prepared")
        self.w.start_update()
        self.assertEqual(self.w.path(), [wz.FEATURES, wz.BUILD, wz.CARD])
        self.assertFalse(self.w.saved.features_confirmed, "features must be looked at again")
        self.walk(wz.FEATURES)
        self.w.set_build(FakeSummary(self.tmp / "out"))
        self.walk(wz.BUILD)
        # A format in the camera removes the markers, so the card is got ready again.
        self.assertEqual(self.w.status(wz.CARD).status, wz.NEEDS_ACTION)
        self.assertIn("Formatting the card in the camera", self.w.status(wz.CARD).message)
        self.assertFalse(self.w.next())
        self.w.set_card_prepared("prepared")
        self.assertEqual(self.w.current, wz.CARD)
        self.assertTrue(self.w.is_last())
        self.assertEqual(self.w.next_blockers(), ["Now put the mod on the card."])
        self.w.set_copied("ab" * 32)
        self.assertEqual(self.w.next_blockers(), [], "Finish can be pressed")
        self.assertFalse(self.w.goto(wz.CAMERA), "one-time steps are not on the short path")

    def test_the_short_path_can_be_left_from_any_step(self):
        self.one_time()
        self.assertIsNone(self.a.rom_path)
        self.w.start_update()
        self.w.confirm_features()
        self.assertTrue(self.w.goto(wz.BUILD))
        self.w.start_full()
        self.assertEqual(self.w.saved.mode, "full")
        self.assertEqual(len(self.w.path()), 7)
        self.assertEqual(self.w.current, wz.BUILD, "switching keeps the current step")
        self.assertTrue(self.w.goto(wz.CAMERA))
        saved = json.loads(self.file.read_text())
        self.assertEqual(saved["mode"], "full")

    def test_features_need_their_wav_files_before_next(self):
        self.a.set_profile("shutter-feedback")
        self.w.saved.current = wz.FEATURES
        self.assertIn("Pick the", self.w.next_blockers()[0])
        self.assertFalse(self.w.next())
        self.assertFalse(self.w.saved.features_confirmed)


if __name__ == "__main__":
    unittest.main()


class TestMode(Base):
    """Any camera can go through the setup steps as a test, after the person agrees."""

    def test_an_untested_camera_asks_for_consent_then_takes_the_short_test_path(self):
        self.w.set_camera("EOS R6 Mark II", "1.5.0")
        self.assertTrue(self.w.test_mode)
        self.assertFalse(self.a.strict_rom)
        self.assertEqual(self.w.path(), list(wz.TEST_PATH))
        self.assertNotIn(wz.ROM, self.w.path(), "firmware copy is an optional extra, not a required step")
        self.assertEqual((self.w.number(wz.REPORT), self.w.total()), (4, 4))
        self.assertIn("Read the note about your camera", self.w.next_blockers()[0])
        self.w.set_consent(True)
        self.assertEqual(self.w.status(wz.CAMERA).status, wz.DONE)
        self.assertIn("no mods yet", self.w.status(wz.CAMERA).message)
        self.walk(wz.CAMERA)
        # Step 2 is BootDisk; ROM copy is optional and can be done via the optional extra.
        self.assertEqual(self.w.current, wz.BOOTDISK)
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.NEEDS_ACTION)
        rom = self.tmp / "r6ii.bin"
        rom.write_bytes(b"\x00" * 1024)
        self.a.set_rom(rom)
        self.a.finish("rom", self.a.rom_key(), True, "Saved (not checked)", {"verified": False, "bytes": 1024})
        self.assertEqual(self.w.status(wz.ROM).status, wz.DONE)
        self.w.set_bootdisk("unverified", rom_path=rom, rom_sha256="cd" * 32)
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.DONE)
        self.assertIn("could not be verified", self.w.status(wz.BOOTDISK).message)
        self.walk(wz.BOOTDISK)
        self.assertEqual(self.w.status(wz.FEATURES).status, wz.SKIPPED)
        self.walk(wz.FEATURES)
        self.assertEqual(self.w.current, wz.REPORT)
        self.assertTrue(self.w.is_last())
        self.assertEqual(self.w.status(wz.BUILD).status, wz.BLOCKED)
        self.assertTrue(self.w.start_update(), "there is no card to update")
        self.assertEqual(self.w.saved.mode, "full")
        facts = self.w.report_facts()
        self.assertEqual(facts.steps["rom"], "ok")
        self.assertEqual(facts.steps["bootdisk"], "unknown")
        self.assertEqual(facts.rom_size, 1024)
        self.assertIsNone(facts.rom_sha256)

    def test_switching_back_to_r5_clears_optional_rom_and_unverified_bootdisk_without_deleting_file(self):
        self.w.set_camera("EOS R6 Mark II", "1.5.0")
        self.w.set_consent(True)
        rom = self.tmp / "r6ii.bin"
        rom.write_bytes(b"\x00" * 1024)
        self.a.set_rom(rom)
        self.a.finish("rom", self.a.rom_key(), True, "Saved (not checked)", {"verified": False, "bytes": 1024})
        self.w.set_bootdisk("unverified", rom_path=rom, rom_sha256="cd" * 32)
        self.assertEqual(self.w.status(wz.ROM).status, wz.DONE)
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.DONE)

        self.w.set_camera("EOS R5", "2.2.1")
        self.assertFalse(self.w.test_mode)
        self.assertTrue(self.a.strict_rom)
        self.assertIsNone(self.a.rom_path)
        self.assertTrue(rom.is_file(), "never delete the user's file")
        self.assertEqual(self.w.status(wz.ROM).status, wz.SKIPPED)
        self.assertEqual(self.w.saved.bootdisk, "unknown")
        self.assertEqual(self.w.status(wz.BOOTDISK).status, wz.NEEDS_ACTION)

    def test_unverified_bootdisk_is_rechecked_on_resume_and_refused_on_r5(self):
        self.w.set_camera("EOS R6 Mark II", "1.5.0")
        self.w.set_consent(True)
        rom = self.tmp / "r6ii.bin"
        self.w.set_bootdisk("unverified", rom_path=rom, rom_sha256="ef" * 32)

        w_ok = wz.Wizard(AssistantState(), state_file=self.file)
        w_ok.load(verify_bootdisk_untested=lambda p, sha: (p == rom and sha == "ef" * 32))
        self.assertEqual(w_ok.saved.bootdisk, "unverified")
        self.assertFalse(w_ok.a.strict_rom)

        w_bad = wz.Wizard(AssistantState(), state_file=self.file)
        w_bad.load(verify_bootdisk_untested=lambda _p, _sha: False)
        self.assertEqual(w_bad.saved.bootdisk, "unknown")

        # An R5 verified BootDisk in saved JSON is downgraded if the camera is untested.
        self.file.write_text(json.dumps({
            "version": wz.STATE_VERSION, "camera_model": "EOS R6 Mark II", "camera_firmware": "1.5.0",
            "bootdisk": "verified", "bootdisk_rom_path": str(rom), "bootdisk_rom_sha256": "ab" * 32,
        }))
        w_cross = wz.Wizard(AssistantState(), state_file=self.file)
        w_cross.load(verify_bootdisk=lambda _p, _sha: True)
        self.assertEqual(w_cross.saved.bootdisk, "unknown")

    def test_test_mode_guides_omit_r5_fixed_addresses_and_sizes(self):
        self.w.set_camera("EOS R6 Mark II", "1.5.0")
        rom_guide = self.w.guide_for(wz.ROM)
        bd_guide = self.w.guide_for(wz.BOOTDISK)
        self.assertIn("not checked", rom_guide.details)
        self.assertIn("Optional extra", rom_guide.details)
        self.assertNotIn("67,108,864", rom_guide.details)
        self.assertNotIn("0x3FF8004", bd_guide.details)
        self.assertNotIn("0xE0B38D62", bd_guide.details)
        self.assertIn("unverified", bd_guide.details)

        self.w.set_camera("EOS R5", "2.2.1")
        self.assertEqual(self.w.guide_for(wz.BOOTDISK), wz.GUIDE[wz.BOOTDISK])

    def test_another_camera_or_firmware_asks_again(self):
        self.w.set_camera("EOS R8", "1.3.0")
        self.w.set_consent(True)
        self.w.set_camera("EOS R8", "1.4.0")
        self.assertIsNone(self.w.saved.test_consent)
        self.w.set_camera("EOS R5", "2.2.1")
        self.assertFalse(self.w.test_mode)
        self.assertTrue(self.w.saved.camera_confirmed)
        self.assertEqual(self.w.status(wz.CAMERA).status, wz.DONE)
        self.w.set_camera("EOS R5", "2.1.0")  # the R5 on another firmware is untested too
        self.assertTrue(self.w.test_mode)
        self.w.set_camera("Nikon Z8", "1.0")
        self.assertEqual(self.w.saved.camera_model, "", "only listed models")

    def test_the_firmware_must_look_like_a_version(self):
        self.w.set_camera("EOS R7", "")
        self.assertIn("firmware version", self.w.next_blockers()[0])
        for bad in ("abc", "1", "1..2", "1.2.3.4.5", "12345.1"):
            self.assertFalse(wz.firmware_looks_valid(bad), bad)
        for good in ("2.2.1", "1.0", "1.10.2"):
            self.assertTrue(wz.firmware_looks_valid(good), good)

    def test_older_progress_means_the_tested_camera(self):
        self.file.write_text(json.dumps({"version": wz.STATE_VERSION, "camera_confirmed": True, "current": "rom"}))
        self.w.load()
        self.assertEqual((self.w.saved.camera_model, self.w.saved.camera_firmware), ("EOS R5", "2.2.1"))
        self.assertFalse(self.w.test_mode)
        self.assertEqual(self.w.current, wz.BOOTDISK)

    def open_steps(self, **ready):
        """Open camera steps to untested cameras for this test."""
        patch = mock.patch.dict(wz.OTHER_CAMERA_READY, ready)
        patch.start()
        self.addCleanup(patch.stop)

    def test_both_camera_steps_are_open_to_other_cameras(self):
        """Both camera steps are open in test mode with unchecked ROM and unverified BootDisk handling."""
        self.assertEqual(wz.OTHER_CAMERA_READY, {wz.ROM: True, wz.BOOTDISK: True})

    def test_each_camera_step_has_its_own_switch(self):
        self.w.set_camera("EOS R6", "1.8.2")
        self.open_steps(rom=True, bootdisk=False)
        self.w.set_consent(True)
        self.assertFalse(self.w.pending(wz.ROM))
        self.assertEqual(self.w.status(wz.ROM).status, wz.NEEDS_ACTION)
        self.assertTrue(self.w.pending(wz.BOOTDISK))
        self.assertEqual(self.w.status(wz.BOOTDISK).message, "This step isn’t ready for your camera yet.")
        self.w.set_camera("EOS R5", "2.2.1")
        self.assertFalse(self.w.pending(wz.BOOTDISK), "the tested camera always has both")

    def test_an_open_camera_step_can_be_skipped_on_another_camera(self):
        self.open_steps(rom=True, bootdisk=True)
        self.w.set_camera("EOS R6", "1.8.2")
        self.w.set_consent(True)
        self.assertFalse(self.w.can_skip(), "not a camera step")
        self.walk(wz.CAMERA)
        self.assertEqual(self.w.current, wz.BOOTDISK)
        self.assertFalse(self.w.next(), "it isn't done")
        self.assertTrue(self.w.skip())
        self.assertEqual((self.w.status(wz.BOOTDISK).status, self.w.status(wz.BOOTDISK).message),
                         (wz.SKIPPED, "You skipped this step."))
        self.walk(wz.FEATURES)
        self.assertEqual(self.w.current, wz.REPORT)
        self.assertEqual({self.w.report_facts().steps[k] for k in ("rom", "bootdisk")}, {"skipped"})
        self.w.load()
        self.assertEqual(self.w.saved.skipped_setup, [wz.BOOTDISK], "kept for the next start")
        self.w.goto(wz.BOOTDISK)
        self.assertFalse(self.w.can_skip(), "already skipped: Continue works")
        self.assertTrue(self.w.next())
        self.w.set_camera("EOS R7", "1.6.0")
        self.assertEqual(self.w.saved.skipped_setup, [], "another camera starts over")

    def test_the_tested_camera_cannot_skip(self):
        self.open_steps(bootdisk=True)
        self.w.set_camera("EOS R5", "2.2.1")
        self.walk(wz.CAMERA)
        self.assertEqual((self.w.can_skip(), self.w.skip(), self.w.current), (False, False, wz.BOOTDISK))

    def test_an_r5_with_another_firmware_that_has_its_file_gets_the_mods(self):
        """The camera steps stay the ones of an untested camera; choosing, building and the card are open too."""
        firmware = firmware_tables.firmwares()[1]
        self.w.set_camera("EOS R5", firmware)
        self.assertEqual((self.w.test_mode, self.w.has_mods, self.w.total()), (True, True, len(wz.STEPS)))
        self.assertEqual(self.w.status(wz.CAMERA).status, wz.NEEDS_ACTION, "it still asks for consent")
        self.assertEqual([s for s in self.w.path() if self.w.can_goto(s)], [wz.CAMERA], "no way round the consent")
        self.assertFalse(self.w.goto(wz.BOOTDISK))
        for mode, step in (("full", wz.BOOTDISK), ("update", wz.BUILD)):
            self.w.saved.mode, self.w.saved.current = mode, step
            self.w.save()
            self.w.load()
            self.assertEqual((self.w.saved.mode, self.w.current), ("full", wz.CAMERA), "nor through saved progress")
        self.assertIn("2.2.1 only", wz.consent_points(True)[0])
        self.w.set_consent(True)
        self.assertIn("nobody has started them", self.w.status(wz.CAMERA).message)
        self.walk(wz.CAMERA)
        self.assertFalse(self.w.a.strict_rom)
        self.w.set_bootdisk("confirmed")
        self.assertEqual(self.w.status(wz.BOOTDISK).message, "Card startup marked done by you (not verified by the app).")
        self.walk(wz.BOOTDISK)
        self.assertIn("XPan works on firmware 2.2.1 only", self.w.next_blockers()[0])
        self.toolchain_ok()
        self.a.set_output_dir(self.tmp / "out")
        self.assertEqual(self.a.blockers(), [], "the builder itself would make an image for 2.2.1")
        self.assertIn("XPan works on firmware 2.2.1 only", self.w.build_blockers()[0])
        self.a.set_profile("extras")
        self.a.set_option("shutter_count", "total")
        self.a.set_firmware(firmware_tables.firmwares()[2])
        self.assertIn(f"would not start on your camera’s firmware {firmware}", self.w.next_blockers()[0])
        self.a.set_firmware("all")
        self.assertEqual(self.w.build_blockers(), [])
        self.w.saved.no_mods = True
        self.assertEqual(self.w.build_blockers(), ["Tick at least one mod."], "the kind of build stays chosen")
        self.w.saved.no_mods = False
        self.walk(wz.FEATURES)
        self.w.set_build(FakeSummary(self.tmp / "out", profile="extras", options={o: v for o, v in self.a.options.items() if o != "crop_ratio"},
                                     firmware=self.a.starts_on()[0]["starts_on"]))
        self.walk(wz.BUILD)
        self.assertEqual(self.w.current, wz.CARD)
        self.assertEqual(self.w.report_facts().mode, "test")
        for camera in (("EOS R5", "9.9.9"), ("EOS R6", firmware)):
            self.w.set_camera(*camera)
            self.assertFalse(self.w.has_mods)
            self.assertEqual(self.w.path(), list(wz.TEST_PATH))

    def test_opening_a_step_asks_for_consent_again(self):
        self.open_steps(rom=False, bootdisk=False)
        self.w.set_camera("EOS R6", "1.8.2")
        self.w.set_consent(True)
        self.assertTrue(self.w.consented)
        self.open_steps(rom=True, bootdisk=False)
        self.assertFalse(self.w.consented, "they agreed to a report, not to a camera step")
        self.assertEqual(self.w.status(wz.CAMERA).status, wz.NEEDS_ACTION)
        self.w.set_consent(True)
        self.assertTrue(self.w.consented)
        self.open_steps(rom=True, bootdisk=True)
        self.assertFalse(self.w.consented)

    def test_the_note_says_only_what_the_app_does(self):
        self.open_steps(rom=False, bootdisk=False)
        closed = " ".join(wz.consent_points())
        self.assertIn("Nothing runs on your camera", closed)
        self.assertNotIn("freeze", closed)
        self.open_steps(rom=True, bootdisk=False)
        rom = " ".join(wz.consent_points())
        self.assertNotIn("Nothing runs", rom)
        self.assertIn("What happens is unknown", rom)
        self.assertNotIn("permanent", rom)
        self.open_steps(rom=True, bootdisk=True)
        self.assertIn("permanent change inside the camera", " ".join(wz.consent_points()))

    def test_the_note_is_translated(self):
        from gui.i18n import LANGUAGES, Translator
        self.open_steps(rom=False, bootdisk=False)
        texts = set(wz.consent_points())
        self.open_steps(rom=True, bootdisk=True)
        texts |= {
            *wz.consent_points(), *wz.consent_points(True),
            "All supported versions", "Firmware of the camera", "The firmware choice was refused: {reason}",
            "XPan works on firmware 2.2.1 only. Untick it to build the other mods for your camera.",
            "XPan works on firmware 2.2.1 only. On any other version the mods do not start.",
            "This build would not start on your camera’s firmware {firmware}. Choose that version to see why.",
            "EOS R5 with firmware {firmware}: mods can be built, but nobody has started them on this version yet.",
            "Mods can be built for this firmware, but nobody has started them on it yet. They have run on firmware 2.2.1 only.",
            "The camera finds out by itself which version it has. Tested on a camera: {tested}. Compared with Canon’s code on a "
            "computer only, never started on a camera: {untested}.",
            "Tested on a camera: {tested}. On any other version the mods do not start.",
            "Canon’s update to {versions} brings no boot loader, the program that starts the camera. If yours has another one "
            "than {loaders}, the mods do not start and the camera shows S3 if it can.",
            "Skip this step", "You skipped this step.", "I understand, and I want to help.",
            "This step isn’t ready for your camera yet.", "No mods for your camera yet",
            wz.TEST_MODE_GUIDE[wz.ROM].why, wz.TEST_MODE_GUIDE[wz.ROM].details,
            wz.TEST_MODE_GUIDE[wz.BOOTDISK].why, wz.TEST_MODE_GUIDE[wz.BOOTDISK].details,
            "Copy your camera’s firmware, choose an existing file, or skip this step.",
            "Returned firmware copy saved (card startup could not be verified on this camera).",
            "Card startup marked done by you (not verified by the app).",
            "Run this step, confirm it yourself, or skip this step.",
            "Import firmware copy (not checked)…",
            "Import returned card (not verified)…",
            "Compare an existing firmware copy…",
            "Firmware copy saved (not checked)",
            "Firmware copy saved (not verified)",
            wz.GUIDE[wz.CAMERA].details,
            wz.GUIDE[wz.BOOTDISK].why, wz.GUIDE[wz.BOOTDISK].details,
            "BootDisk is enabled (verified by BOOTFLAG.TXT readback: BootInfo +0x04 = 0xFFFFFFFF).",
            "BootDisk is disabled (verified by BOOTFLAG.TXT readback: BootInfo +0x04 = 0x00000000). Mods will not start until you turn it on again.",
            "Continue once card startup is verified with BOOTFLAG.TXT or you confirm a previous check.",
            "Turn card startup off (not tested on a camera yet)",
            "Prepare card to turn card startup off (not tested)…",
            "Use a card already marked for scripts (turn off)…",
            "Check a BOOTFLAG.TXT file…",
            "Choose a BOOTFLAG.TXT file",
            "I previously confirmed that card startup is enabled on this camera.",
            "Copy camera firmware (optional)",
            "Optional: copy your camera’s firmware to help testing",
            "Optional  ·  For testing",
            "Optional for testing",
            "Bootable cards",
            "Wrong camera firmware",
            "Card startup enabled",
            "Card startup turned off",
            "Card startup not confirmed",
        }
        for language in LANGUAGES:
            if language != "en":
                self.assertEqual(texts - set(Translator(language).catalog), set(), language)

    def test_damaged_progress_forgets_skips(self):
        self.file.write_text(json.dumps({"version": wz.STATE_VERSION, "camera_model": "EOS R6", "camera_firmware": "1.8.2",
                                         "skipped_setup": ["build", 3, "rom"], "test_consent_steps": "rom"}))
        self.w.load()
        self.assertEqual((self.w.saved.skipped_setup, self.w.saved.test_consent_steps), ([wz.ROM], []))

    def test_the_report_holds_no_fingerprint_of_the_software_copy(self):
        self.a.set_option("record_indicator", "ding")
        self.a.set_option("screenshot", "rate")
        self.one_time()
        self.w.set_build(FakeSummary(self.tmp / "out", options={"record_indicator": "ding",
                                                                "record_stop_indicator": "off", "screenshot": "rate",
                                                                "shutter_count": "off", "crop_ratio": "off"}))
        facts = self.w.report_facts()
        self.assertEqual((facts.mode, facts.model, facts.firmware), ("supported", "EOS R5", "2.2.1"))
        self.assertIsNone(facts.rom_sha256)
        self.assertIsNone(facts.build_sha256)
        self.assertIsNone(facts.rom_size)
        self.assertEqual(facts.steps["rom"], "skipped")
        self.assertEqual(facts.mods, ("xpan-crop", "record_indicator:ding", "screenshot:rate"))
        self.w.set_camera("EOS R10", "1.6.0")
        facts = self.w.report_facts()
        self.assertEqual(facts.mode, "test")
        self.assertEqual({facts.steps[k] for k in ("build", "card", "test")}, {"skipped"})
