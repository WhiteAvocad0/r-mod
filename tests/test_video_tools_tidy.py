# SPDX-License-Identifier: GPL-2.0-or-later
"""tidy.py, which shows what clang-tidy finds in the video tools: what it reads, and that findings are no error. clang-tidy itself is played here."""
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
VIDEO_TOOLS = ROOT / "src" / "experimental" / "video_tools"
SPEC = importlib.util.spec_from_file_location("video_tools_tidy", VIDEO_TOOLS / "tests" / "tidy.py")
tidy = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(tidy)


class Tidy(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.build = Path(folder.name).resolve()
        # The three C files that the tests name, empty: only whether they are there counts
        self.tools = self.build / "video_tools"
        (self.tools / "src").mkdir(parents=True)
        for name in ("live_table.c", "markers.c", "scopes.c"):
            (self.tools / "src" / name).touch()
        places = mock.patch.multiple(tidy, VIDEO_TOOLS=self.tools, TESTS=self.tools / "tests")
        places.start()
        self.addCleanup(places.stop)
        self.header = self.build / "cmake_pch.hxx"
        self.header.write_text("#include <gtest/gtest.h>\n", encoding="utf-8")
        self.commands = []
        self.answers = {}  # name of the file: (text, exit code) of clang-tidy
        self.asked = []
        self.changed = []  # what git says that has changed

    def compiled(self, file, *words):
        """One line of what CMake writes down."""
        path = (self.tools / file).as_posix()
        command = " ".join(["/usr/bin/cc", *words, "--coverage", "-Werror", "-g1", "-o", "x.o", "-c", path])
        self.commands.append({"directory": self.build.as_posix(), "command": command, "file": path})

    def clang_tidy(self, command, **_):
        if command[0] == "git":
            self.assertEqual(command[-1], "0123456789")
            return subprocess.CompletedProcess(command, 0, "".join(f"{path}\n" for path in self.changed), "")
        if command[1] == "--version":
            return subprocess.CompletedProcess(command, 0, "LLVM version 18.1.3\n", "")
        self.asked.append(command)
        text, code = self.answers.get(Path(command[3]).name, ("", 0))
        if callable(text):
            text = text(command)
        return subprocess.CompletedProcess(command, code, text, "")

    def run_it(self, *files):
        (self.build / "compile_commands.json").write_text(json.dumps(self.commands), encoding="utf-8")
        out = io.StringIO()
        summary = self.build / "summary.md"
        summary.unlink(missing_ok=True)
        with mock.patch.object(tidy.subprocess, "run", self.clang_tidy), \
                mock.patch.object(tidy.shutil, "which", return_value="clang-tidy"), mock.patch.dict(os.environ, GITHUB_STEP_SUMMARY=str(summary)), \
                contextlib.redirect_stdout(out):
            code = tidy.main([str(self.build), *files, "--jobs", "1"])
        self.assertEqual(summary.read_text(encoding="utf-8"), out.getvalue())
        return code, out.getvalue()

    def test_a_c_file_is_read_for_the_pc_and_for_the_camera_once_for_each_set_of_options(self):
        self.compiled("src/scopes.c", "-DR5_VIDEO_MENU=1", "-std=gnu11")
        self.compiled("src/scopes.c", "-DR5_VIDEO_MENU=1", "-std=gnu11")
        self.compiled("src/scopes.c", "-std=gnu11")
        self.assertEqual(self.run_it()[0], 0)
        self.assertEqual(len(self.asked), 4)
        camera = [command for command in self.asked if "--target=arm-none-eabi" in command]
        self.assertEqual(["-DR5_VIDEO_MENU=1" in command for command in camera], [True, False])
        for command in camera:
            self.assertIn("-DOBSERVER_FIRMWARE", command)
        for command in self.asked:
            self.assertIn(f"--config-file={self.tools / '.clang-tidy'}", command)
            self.assertFalse({"--coverage", "-Werror", "-g1"} & set(command))

    def test_a_file_in_access_stands_for_the_c_file_that_it_includes(self):
        self.compiled("tests/access/live_table.c")
        self.run_it()
        self.assertEqual({Path(command[3]) for command in self.asked}, {self.tools / "src" / "live_table.c"})

    def test_a_c_file_that_only_the_tests_have_is_read_where_it_stands_and_not_for_the_camera(self):
        self.compiled("tests/access/other_number.c")
        self.compiled("tests/support/only_for_tests.c")
        self.assertEqual(self.run_it()[0], 0)
        self.assertEqual([Path(command[3]) for command in self.asked],
                         [self.tools / "tests" / "access" / "other_number.c", self.tools / "tests" / "support" / "only_for_tests.c"])
        for command in self.asked:
            self.assertNotIn("--target=arm-none-eabi", command)
            self.assertIn(f"--config-file={self.tools / '.clang-tidy'}", command)

    def test_a_test_is_read_once_with_its_own_rules_and_the_common_headers_as_text(self):
        self.compiled("tests/test_scopes.cpp", "-include", self.header.as_posix())
        self.run_it()
        (command,) = self.asked
        self.assertIn(f"--config-file={self.tools / 'tests' / '.clang-tidy'}", command)
        copy = Path(command[command.index("-include") + 1])
        self.assertNotEqual(copy, self.header)  # beside this one lies the compiled one of GCC
        self.assertEqual(copy.read_text(encoding="utf-8"), self.header.read_text(encoding="utf-8"))

    def test_only_the_named_files_are_read(self):
        self.compiled("src/scopes.c")
        self.compiled("src/markers.c")
        self.run_it("markers.c")
        self.assertEqual({Path(command[3]).name for command in self.asked}, {"markers.c"})

    def written(self, file, text=""):
        """A file of the video tools, with its text."""
        path = self.tools / file
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path.as_posix()

    def read_since(self):
        """The files that are read when "changed" has changed, and what is said."""
        self.asked = []
        code, text = self.run_it("--since", "0123456789")
        self.assertEqual(code, 0)
        return {Path(command[3]).name for command in self.asked}, text

    def some_files(self):
        """scopes.c takes one.h through two.h, markers.c takes nothing, and there is a test for each."""
        self.written("inc/one.h")
        self.written("src/two.h", '#include "one.h"\n')
        self.written("src/scopes.c", '#include "two.h"\n')
        self.written("tests/support/help.h", '#include "two.h"\n')
        self.written("tests/test_scopes.cpp", '#include <vector>\n#include "support/help.h"\n')
        self.written("tests/test_markers.cpp")
        for file in ("src/scopes.c", "src/markers.c", "tests/test_scopes.cpp", "tests/test_markers.cpp"):
            self.compiled(file)

    def test_since_a_commit_only_the_changed_files_are_read(self):
        self.some_files()
        self.changed = [(self.tools / "src" / "markers.c").as_posix(), "docs/usage.md", "src/no_longer_there.c"]
        files, text = self.read_since()
        self.assertEqual(files, {"markers.c"})
        self.assertIn("Read: 1 of 4 files, those that changed after 0123456 and those that include them.", text)

    def test_a_changed_header_reads_the_files_that_include_it_also_through_another_one(self):
        """But no test for a header outside tests/, because the rules of the tests say nothing about it."""
        self.some_files()
        self.changed = [(self.tools / "inc" / "one.h").as_posix()]
        self.assertEqual(self.read_since()[0], {"scopes.c"})
        self.changed = [(self.tools / "tests" / "support" / "help.h").as_posix()]
        self.assertEqual(self.read_since()[0], {"test_scopes.cpp"})

    def test_when_nothing_of_it_has_changed_nothing_is_read_and_that_is_no_error(self):
        self.some_files()
        self.changed = ["README.md"]
        files, text = self.read_since()
        self.assertEqual(files, set())
        self.assertIn("Read: 0 of 4 files", text)

    def test_other_rules_read_everything(self):
        self.some_files()
        for file in (".clang-tidy", "tests/.clang-tidy", "tests/tidy.py", "tests/CMakeLists.txt"):
            with self.subTest(file):
                self.changed = [(self.tools / file).as_posix()]
                files, text = self.read_since()
                self.assertEqual(files, {"scopes.c", "markers.c", "test_scopes.cpp", "test_markers.cpp"})
                self.assertNotIn("Read:", text)

    def test_findings_are_counted_once_and_are_no_error(self):
        place = self.tools / "src" / "scopes.c"
        self.answers["scopes.c"] = (f"{place}:7:3: warning: a | b [bugprone-one,cert-same]\n{place}:7:3: note: here\n"
                                    f"{self.build / 'stdint.h'}:1:1: warning: not ours [bugprone-one]\n", 0)
        self.compiled("src/scopes.c")
        code, text = self.run_it()
        self.assertEqual(code, 0)
        self.assertIn("1 findings", text)
        self.assertIn("| bugprone-one | 1 | 0 |", text)
        self.assertIn("| bugprone-one | src/scopes.c | 7 | a \\| b |", text)
        self.assertNotIn("not ours", text)

    def test_the_rules_of_the_tests_say_nothing_about_a_c_file(self):
        self.answers["test_scopes.cpp"] = (f"{self.tools / 'src' / 'scopes.h'}:9:1: warning: text [bugprone-one]\n", 0)
        self.compiled("tests/test_scopes.cpp")
        self.assertIn("\n0 findings", self.run_it()[1])

    def test_what_only_some_images_use_is_not_unused(self):
        """A constant that is used only with the menu, and one that nobody uses."""
        place = self.tools / "tests" / "test_scopes.cpp"
        found = {"SOME": f"{place}:2:1: warning: SOME [clang-diagnostic-unused-const-variable]\n",
                 "NOBODY": f"{place}:3:1: warning: NOBODY [clang-diagnostic-unused-const-variable]\n"}
        self.answers["test_scopes.cpp"] = (lambda command: found["NOBODY"] + ("" if "-DR5_VIDEO_MENU=1" in command else found["SOME"]), 0)
        self.compiled("tests/test_scopes.cpp")
        self.compiled("tests/test_scopes.cpp", "-DR5_VIDEO_MENU=1")
        _, text = self.run_it()
        self.assertIn("| 3 | NOBODY |", text)
        self.assertNotIn("SOME", text)

    def test_a_file_that_cannot_be_read_is_named_and_the_others_are_still_shown(self):
        self.answers["scopes.c"] = (f"{self.tools / 'src' / 'scopes.c'}:1:1: error: 'x.h' file not found [clang-diagnostic-error]\n", 1)
        self.answers["markers.c"] = (f"{self.tools / 'src' / 'markers.c'}:2:1: warning: text [bugprone-one]\n", 0)
        self.compiled("src/scopes.c")
        self.compiled("src/markers.c")
        code, text = self.run_it()
        self.assertEqual(code, 1)
        self.assertIn("- scopes.c for the camera: scopes.c:1: 'x.h' file not found", text)
        self.assertIn("| bugprone-one | src/markers.c | 2 | text |", text)

    def test_a_clang_tidy_that_ends_early_is_no_file_without_findings(self):
        self.answers["scopes.c"] = ("", -11)
        self.compiled("src/scopes.c")
        code, text = self.run_it()
        self.assertEqual(code, 1)
        self.assertIn("clang-tidy ended with -11", text)


class Rules(unittest.TestCase):
    def test_each_check_that_is_off_has_its_reason_beside_it(self):
        for file in (VIDEO_TOOLS / ".clang-tidy", VIDEO_TOOLS / "tests" / ".clang-tidy"):
            off = re.findall(r"^  - '-([^']+)'(.*)$", file.read_text(encoding="utf-8"), re.M)
            self.assertGreater(len(off), 10)
            for check, reason in off:
                if check != "*":
                    self.assertRegex(reason, r"^ +# .", f"{file}: {check}")


class Job(unittest.TestCase):
    """The job on GitHub that runs it, .github/workflows/host-tests.yml."""

    def test_it_never_stops_a_request(self):
        """Whatever fails in it, also the step that fetches the sources: the whole job may fail, and no other job may."""
        text = (ROOT / ".github" / "workflows" / "host-tests.yml").read_text(encoding="utf-8")
        jobs = dict(re.findall(r"^  ([\w-]+):\n((?:(?:   .*)?\n)+)", text.split("\njobs:\n", 1)[1] + "\n", re.M))
        self.assertLessEqual({"host-tests", "video-tools-unit-tests", "video-tools-clang-tidy"}, set(jobs))
        for name, job in jobs.items():
            with self.subTest(job=name):
                self.assertEqual("\n    continue-on-error: true" in job, name == "video-tools-clang-tidy")


if __name__ == "__main__":
    unittest.main()
