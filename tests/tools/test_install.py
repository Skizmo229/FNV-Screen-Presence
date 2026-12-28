# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""install.py, on a made-up Mod Organizer in a temporary folder."""
from __future__ import annotations

import contextlib
import io
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

from screenpresence import config
from screenpresence.packaging import NotReady, install, mod_folder, mod_organizer, package

MODLIST = ["# made by Mod Organizer", "+Some Mod", "-An Unused Mod", f"+{install.RELEASE_MOD}", "*DLC: Something"]
PLUGINS = ["# made by Mod Organizer", "Game.esm", "Some Mod.esp"]
SETTINGS = ["[General]", "LocalSaves=false", "LocalSettings=true", "", "[custom_overwrites]", "GECK=Some Mod"]
PLUGIN_IN_MOD = mod_folder.PLUGINS / mod_folder.PLUGIN


class Install(unittest.TestCase):
    """What the command does to Mod Organizer's folder."""

    def setUp(self) -> None:
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        folder = Path(temporary.name).resolve()
        self.organizer = mod_organizer.ModOrganizer(folder / "MO2")
        profile = self.organizer.profile("Default")
        (profile / "saves").mkdir(parents=True)
        (self.organizer.folder / "mods").mkdir()
        for name, lines in ((mod_organizer.MODLIST, MODLIST), ("plugins.txt", PLUGINS), ("loadorder.txt", PLUGINS),
                            (mod_organizer.PROFILE_SETTINGS, SETTINGS)):
            mod_organizer.write_lines(profile / name, lines)
        (profile / "fallout.ini").write_bytes(b"[Display]\r\n")
        (profile / "fallout.ini.bak").write_bytes(b"old")
        (profile / "saves" / "a save.fos").write_bytes(b"save")

        data = folder / "Game" / "Data"
        data.mkdir(parents=True)
        (data / "Game.esm").touch()
        self.built = folder / "build" / "mod"
        (self.built / PLUGIN_IN_MOD).parent.mkdir(parents=True)
        (self.built / PLUGIN_IN_MOD).write_bytes(b"built")
        self.main_archive = folder / "dist" / "main.zip"
        self.main_archive.parent.mkdir()
        with zipfile.ZipFile(self.main_archive, "w") as archive:
            archive.writestr(PLUGIN_IN_MOD.as_posix(), b"packed")

        for target, value in (
            ((config, "MOD"), self.built),
            ((config, "mod_organizer"), lambda: self.organizer.folder),
            ((config, "game_data"), lambda: data),
            ((package, "MAIN_ARCHIVE"), self.main_archive),
            ((package, "VIDEO_ARCHIVE"), folder / "dist" / "videos.zip"),
            ((mod_organizer, "running_programs"), list),
        ):
            patch = mock.patch.object(*target, value)
            patch.start()
            self.addCleanup(patch.stop)

    def install(self, *arguments: str) -> str:
        """Runs the command; what it said."""
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            install.main(arguments)
        return output.getvalue()

    def files(self) -> set[str]:
        """Everything in Mod Organizer's folder."""
        return {path.relative_to(self.organizer.folder).as_posix() for path in self.organizer.folder.rglob("*")}

    def test_without_apply_nothing_is_changed(self) -> None:
        """It only says what it would do."""
        before = self.files()
        said = self.install("--release", "--profile", "Test", "--copy-of", "Default")
        self.assertIn("would make the mod", said)
        self.assertIn("would make the profile", said)
        self.assertEqual(self.files(), before)

    def test_the_built_mod_is_linked(self) -> None:
        """What is built afterwards is in the mod at once; a second time there is nothing to do."""
        self.install("--apply")
        (self.built / PLUGIN_IN_MOD).write_bytes(b"built again")
        mod = self.organizer.mod(install.DEVELOPMENT_MOD)
        self.assertEqual((mod / PLUGIN_IN_MOD).read_bytes(), b"built again")
        self.assertIn("nothing to do", self.install("--apply"))

    def test_another_folder_of_that_name_stays(self) -> None:
        """What isn't the link is not replaced."""
        self.organizer.mod(install.DEVELOPMENT_MOD).mkdir()
        with self.assertRaises(NotReady):
            self.install("--apply")

    def test_the_downloads_are_unpacked_anew(self) -> None:
        """What was there before is gone, and the missing videos are mentioned."""
        self.assertIn("videos.zip isn't there", self.install("--release", "--apply"))
        mod = self.organizer.mod(install.RELEASE_MOD)
        (mod / "left over.txt").touch()
        self.install("--release", "--apply")
        self.assertEqual((mod / PLUGIN_IN_MOD).read_bytes(), b"packed")
        self.assertFalse((mod / "left over.txt").exists())

    def test_another_mod_of_that_name_stays(self) -> None:
        """A mod without the plugin isn't deleted."""
        mod = self.organizer.mod(install.RELEASE_MOD)
        mod.mkdir()
        (mod / "something.esp").touch()
        with self.assertRaises(NotReady):
            self.install("--release", "--apply")
        self.assertTrue((mod / "something.esp").exists())

    def test_a_new_profile(self) -> None:
        """The same mods and Screen Presence above them, its own saves, and nothing of the backups."""
        self.install("--apply", "--profile", "Test", "--copy-of", "Default", "--without", "Some Mod")
        profile = self.organizer.profile("Test")
        mods = [f"+{install.DEVELOPMENT_MOD}", "-Some Mod", "-An Unused Mod", f"-{install.RELEASE_MOD}"]
        self.assertEqual(
            mod_organizer.read_lines(profile / mod_organizer.MODLIST), [MODLIST[0], *mods, MODLIST[4]]
        )
        self.assertEqual(
            mod_organizer.read_lines(profile / mod_organizer.PROFILE_SETTINGS),
            ["[General]", "LocalSaves=true", "LocalSettings=true"],
        )
        self.assertEqual(mod_organizer.read_lines(profile / "plugins.txt"), PLUGINS)
        self.assertEqual((profile / "fallout.ini").read_bytes(), b"[Display]\r\n")
        self.assertFalse((profile / "fallout.ini.bak").exists())
        self.assertEqual(list((profile / "saves").iterdir()), [])

    def test_a_profile_without_other_mods(self) -> None:
        """All other mods are off, and only the game's own plugins are left."""
        self.install("--apply", "--release", "--profile", "Alone", "--copy-of", "Default", "--alone")
        profile = self.organizer.profile("Alone")
        mods = mod_organizer.read_lines(profile / mod_organizer.MODLIST)
        self.assertEqual([line for line in mods if line.startswith("+")], [f"+{install.RELEASE_MOD}"])
        self.assertEqual(mod_organizer.read_lines(profile / "loadorder.txt"), PLUGINS[:2])

    def test_a_profile_that_exists_stays(self) -> None:
        """Even if the command says to make it."""
        before = mod_organizer.read_lines(self.organizer.profile("Default") / mod_organizer.MODLIST)
        said = self.install("--apply", "--profile", "Default", "--copy-of", "Default")
        self.assertIn("stays as it is", said)
        self.assertEqual(mod_organizer.read_lines(self.organizer.profile("Default") / mod_organizer.MODLIST), before)

    def test_not_while_it_runs(self) -> None:
        """Mod Organizer would write its lists over the new ones when it closes."""
        before = self.files()
        with mock.patch.object(mod_organizer, "running_programs", lambda: ["ModOrganizer.exe"]):
            with self.assertRaisesRegex(NotReady, "ModOrganizer.exe is running"):
                self.install("--apply")
        self.assertEqual(self.files(), before)


class ProfileFiles(unittest.TestCase):
    """The text files of a profile."""

    def test_letters_of_any_code_page_survive(self) -> None:
        """A name that isn't UTF-8 is written as it was read."""
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder, "plugins.txt")
            path.write_bytes("Müll.esp\r\n".encode("cp1252"))
            mod_organizer.write_lines(path, mod_organizer.read_lines(path))
            self.assertEqual(path.read_bytes(), "Müll.esp\r\n".encode("cp1252"))


if __name__ == "__main__":
    unittest.main()
