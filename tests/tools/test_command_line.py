# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The command line, and the list of the plugin's tests."""
from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from screenpresence import cli, config
from screenpresence.packaging import menu, mod_folder, settings_file
from screenpresence.testing import run_tests
from screenpresence.testing.plugin_tests import TESTS, PluginTest


class CommandLine(unittest.TestCase):
    """cli.py."""

    def run_command(self, *arguments: str) -> str:
        """Runs a command; what it said."""
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            cli.main(arguments)
        return output.getvalue()

    def test_help_names_every_command(self) -> None:
        """Without arguments it is the same as with --help."""
        said = self.run_command("--help")
        for name in cli.COMMANDS:
            self.assertRegex(said, rf"(?m)^    {name} ")
        self.assertEqual(self.run_command(), said)

    def test_an_unknown_command(self) -> None:
        """It is named, and the list follows."""
        with self.assertRaisesRegex(SystemExit, "There is no command fly"):
            self.run_command("fly")

    def test_arguments_are_handed_over(self) -> None:
        """The part of the package gets everything after the command."""
        module = mock.Mock()
        with mock.patch("importlib.import_module", return_value=module) as load:
            self.run_command("menu", "docs", "--check")
        load.assert_called_once_with("screenpresence.packaging.menu")
        module.main.assert_called_once_with(["docs", "--check"])

    def test_what_is_missing_is_said_without_a_traceback(self) -> None:
        """local.toml is missing, for example."""
        module = mock.Mock()
        module.main.side_effect = config.NotConfigured("the game is not known")
        with mock.patch("importlib.import_module", return_value=module):
            with self.assertRaisesRegex(SystemExit, "the game is not known"):
                self.run_command("cameras")

    def failure_of(self, problem: Exception, found: str | None = None) -> str:
        """What the command line says when a command fails with this. found: where every program is."""
        module = mock.Mock()
        module.main.side_effect = problem
        with (
            mock.patch("shutil.which", return_value=found),
            mock.patch("importlib.import_module", return_value=module),     # the last one: patching imports, too
            self.assertRaises(SystemExit) as stopped,
        ):
            self.run_command("faces")
        return str(stopped.exception)

    def test_a_missing_package(self) -> None:
        """Its name is said; a missing module of our own is a mistake in the code."""
        self.assertIn("package torch ", self.failure_of(ModuleNotFoundError("no", name="torch.nn")))
        with self.assertRaises(ModuleNotFoundError):
            self.failure_of(ModuleNotFoundError("no", name="screenpresence.fly"))

    def test_a_missing_program(self) -> None:
        """Only if ffmpeg is really missing; a file that isn't there is something else."""
        self.assertIn("ffmpeg and ffprobe", self.failure_of(FileNotFoundError(2, "no such file")))
        with self.assertRaises(FileNotFoundError):
            self.failure_of(FileNotFoundError(2, "no such file"), found="C:/ffmpeg.exe")
        with self.assertRaises(FileNotFoundError):
            self.failure_of(FileNotFoundError(2, "no such file", "moods.txt"))


class PluginTests(unittest.TestCase):
    """plugin_tests.py and run_tests.py, with a small Python program in place of the plugin's."""

    def test_names_are_different(self) -> None:
        """Each test has a folder for its results."""
        self.assertEqual(len({test.name for test in TESTS}), len(TESTS))

    def test_all_folders_are_filled_in(self) -> None:
        """No argument keeps a name in braces."""
        for test in TESTS:
            command = run_tests.command_line(test, Path("X:/here"), Path("X:/workspace"))
            self.assertFalse([part for part in command if "{" in part], test.name)

    def test_what_the_programs_read_is_put_beside_them(self) -> None:
        """The face files as they are now, and settings with the folders of the workspace."""
        with tempfile.TemporaryDirectory() as folder:
            build = Path(folder, "build")
            faces = Path(folder, "faces")
            faces.mkdir()
            for name in mod_folder.FACE_FILES:
                (faces / name).write_bytes(b"first")
            with (
                mock.patch.object(config, "BUILD", build),
                mock.patch.object(config, "FACE_FILES", faces),
                mock.patch.object(run_tests, "PROGRAMS", build / "tests"),
            ):
                run_tests.prepare(Path("X:/workspace"))
                (faces / "new").write_bytes(b"second")
                (faces / "new").replace(faces / mod_folder.FACE_FILES[0])
                run_tests.prepare(Path("X:/workspace"))
            self.assertEqual((build / "tests" / mod_folder.FACE_FILES[0]).read_bytes(), b"second")
            self.assertEqual((build / "tests" / mod_folder.FACE_FILES[1]).read_bytes(), b"first")
            for_tests = settings_file.values_in((build / "tests" / settings_file.NAME).read_text())
            delivered = settings_file.values_in((build / settings_file.NAME).read_text())
            self.assertEqual(Path(for_tests["ClipDir"]), Path("X:/workspace/house/clips"))
            self.assertEqual(delivered, settings_file.usual_values())
            self.assertTrue((build / menu.VALUES_FILE).is_file())

    def result_of(self, code: int, *lines: str) -> run_tests.Result:
        """How a test is judged whose program prints these lines and ends with this code."""
        test = PluginTest("made-up", "", "none.exe", ())
        with tempfile.TemporaryDirectory() as folder:
            with (
                mock.patch.object(run_tests, "RESULTS", Path(folder)),
                mock.patch.object(run_tests, "_run", return_value=(code, 1.0, list(lines))),
            ):
                return run_tests.run_plugin_test(test, None)

    def test_a_test_that_passes(self) -> None:
        """Its checks are counted."""
        result = self.result_of(0, "ok    one", "      a remark", "ok    two", "ALL OK")
        self.assertTrue(result.passed)
        self.assertEqual(result.checks, 2)

    def test_a_check_that_fails(self) -> None:
        """What the program said about it is kept."""
        result = self.result_of(1, "ok    one", "FAIL  two", "SOMETHING FAILED")
        self.assertFalse(result.passed)
        self.assertEqual(result.failures, ["FAIL  two"])

    def test_a_program_that_stops_too_early(self) -> None:
        """All its checks were good, but it never came to its end."""
        for code, lines in ((0, ("ok    one",)), (3, ("ok    one", "ALL OK"))):
            with self.subTest(code=code):
                self.assertFalse(self.result_of(code, *lines).passed)


if __name__ == "__main__":
    unittest.main()
