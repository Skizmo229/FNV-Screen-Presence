# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The mod's folder, the checks before packing, and the archives, with made-up parts in a temporary folder."""
from __future__ import annotations

import contextlib
import io
import json
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest import mock

from screenpresence.packaging import (
    NotReady, mod_folder, package, private_names, settings_file, videos
)


class TemporaryFolder(unittest.TestCase):
    """A test with a folder of its own."""

    def setUp(self) -> None:
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.folder = Path(temporary.name).resolve()

    def write(self, name: str, contents: bytes = b"") -> Path:
        """Makes a file in it."""
        path = self.folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(contents)
        return path


class ModFolder(TemporaryFolder):
    """mod_folder.py."""

    def setUp(self) -> None:
        super().setUp()
        self.sources = mod_folder.Sources(
            self.write("built/ScreenPresence.dll", b"plugin"), self.folder / "faces", self.folder / "pictures",
            self.write("clips/_pause.txt", b"a_line_1 2100\n"),
        )
        for name in mod_folder.FACE_FILES:
            self.write(f"faces/{name}", name.encode())
        for picture in mod_folder.PICTURES:
            self.write(f"pictures/{picture.as_posix()}", b"picture")
        self.mod = self.folder / "mod"

    def test_everything_is_in_it(self) -> None:
        """The plugin with its settings, ten files of pictures, the menu with two scripts, two textures, one list."""
        mod_folder.put_together(self.mod, self.sources, "[ScreenPresence]\n")
        files = {path.relative_to(self.mod).as_posix() for path in self.mod.rglob("*") if path.is_file()}
        plugins = "NVSE/Plugins/"
        self.assertEqual(len([name for name in files if name.endswith(".dat")]), 10)
        self.assertLessEqual(
            {plugins + "ScreenPresence.dll", plugins + "ScreenPresence.ini", "MCM/ScreenPresence.json",
             "Config/ScreenPresenceMenu.ini", "NVSE/user_defined_functions/ScreenPresence/OnMenu.gek",
             "textures/creatures/securitron/mrhouse_neutral.dds", "ScreenPresence/clips/_pause.txt"},
            files,
        )
        self.assertEqual(len(files), 19)

    def test_settings_can_stay(self) -> None:
        """Putting the mod together again doesn't undo what was changed in the game."""
        mod_folder.put_together(self.mod, self.sources, "[ScreenPresence]\n")
        settings = self.mod / mod_folder.PLUGINS / settings_file.NAME
        settings.write_text("changed")
        mod_folder.put_together(self.mod, self.sources, None)
        self.assertEqual(settings.read_text(), "changed")

    def test_the_message_names_all_that_is_missing(self) -> None:
        """And says how to make it."""
        self.sources.plugin.unlink()
        (self.folder / "faces" / mod_folder.FACE_FILES[0]).unlink()
        with self.assertRaises(NotReady) as caught:
            mod_folder.put_together(self.mod, self.sources, None)
        self.assertIn("ScreenPresence.dll  (python tools/sp.py build)", str(caught.exception))
        self.assertIn(f"{mod_folder.FACE_FILES[0]}  (python tools/sp.py faces all)", str(caught.exception))
        self.assertFalse(self.mod.exists())


class PrivateNames(TemporaryFolder):
    """private_names.py."""

    NAMES = ("X:\\Secret Folder", "X:/Secret Folder")

    def assert_found(self, name: str, contents: bytes) -> None:
        """The check finds one of the names in a file."""
        with self.assertRaisesRegex(NotReady, name):
            private_names.check([self.write(name, contents)], self.NAMES)

    def test_names_are_found(self) -> None:
        """In any case, with either kind of slash, and in Windows' two-byte letters."""
        self.assert_found("a.txt", b"made in x:/secret folder/build")
        self.assert_found("b.dll", b"\1\2" + "X:\\Secret Folder".encode("utf-16-le"))
        self.assert_found("c.dll", b"\1" + "X:\\Secret Folder".encode("utf-16-le"))

    def test_notes_of_a_video(self) -> None:
        """They are at its beginning or at its end."""
        self.assert_found("a.mp4", b"X:\\Secret Folder" + bytes(200_000))
        self.assert_found("b.mp4", bytes(200_000) + b"X:\\Secret Folder")

    def test_other_files_pass(self) -> None:
        """Nothing is wrong with them."""
        private_names.check([self.write("a.txt", b"X:\\Another Folder"), self.write("empty.mp4")], self.NAMES)

    def test_this_computer_is_known(self) -> None:
        """Its names are the folders of the repository and of the user."""
        self.assertIn(str(Path.home()), private_names.names_of_this_computer())


class Videos(TemporaryFolder):
    """videos.py; no real videos are needed for what isn't about their sound."""

    def setUp(self) -> None:
        super().setUp()
        self.where = videos.VideoFolders(self.folder / "full", self.folder / "small")
        record = {}
        for folder in videos.CLIP_FOLDERS:
            for clip in ("_idle", "a_line_1", "a_line_1_rest"):
                full = self.write(f"full/{folder}/{clip}.mp4", b"large")
                self.write(f"small/{folder}/{clip}.mp4", b"small")
                if folder == videos.SMALLER_FOLDER:
                    record[full.name] = {"of": [5, int(full.stat().st_mtime)], "problems": []}
            for where in ("full", "small"):
                self.write(f"{where}/{folder}/_lead.txt", b"a_line_1 160\n")
        self.record = record
        self.write_record()
        patch = mock.patch.object(videos, "has_sound", lambda video: b"sound" in video.read_bytes())
        patch.start()
        self.addCleanup(patch.stop)

    def write_record(self) -> None:
        """Writes what the small copies were made from."""
        self.write("small/checked.json", json.dumps(self.record).encode())

    def assert_refused(self, reason: str) -> None:
        """The check fails for this reason."""
        with self.assertRaisesRegex(NotReady, reason):
            videos.check(self.where)

    def test_complete(self) -> None:
        """Nothing is wrong; the list has the videos and their notes, but not the record."""
        videos.check(self.where)
        files = videos.files(self.where.small)
        self.assertEqual(len(files), 13)
        self.assertIn(Path("ScreenPresence/dam/screens/_lead.txt"), files)

    def test_mod_managers_know_it(self) -> None:
        """There is a folder that Mod Organizer looks for; without one it says that the mod may be broken."""
        files = videos.files(self.where.small)
        self.assertIn("NVSE", {place.parts[0] for place in files})
        self.assertTrue(all(source.exists() for source in files.values()))

    def test_a_missing_clip(self) -> None:
        """A clip without a small copy."""
        self.write("full/clips/another_line_1.mp4")
        self.assert_refused("another_line_1.mp4")

    def test_a_changed_clip(self) -> None:
        """A small copy of a clip that was made again since."""
        self.write("full/clips/a_line_1.mp4", b"larger")
        self.assert_refused("have changed")

    def test_a_bad_copy(self) -> None:
        """A small copy that was found to look different."""
        self.record["a_line_1.mp4"]["problems"] = ["looks different"]
        self.write_record()
        self.assert_refused("a_line_1.mp4")

    def test_a_line_without_its_lead(self) -> None:
        """The plugin has to know how long the game waits before it."""
        for where in ("full", "small"):
            self.write(f"{where}/dam/clips/_lead.txt", b"another_line_1 160\n")
        self.assert_refused("lacks these lines: a_line_1.mp4")

    def test_changed_notes(self) -> None:
        """The leads were measured again after the copies were made."""
        self.write("full/clips/_lead.txt", b"a_line_1 170\n")
        self.assert_refused("_lead.txt")

    def test_a_video_with_sound(self) -> None:
        """His voice must not be given away."""
        self.write("small/dam/screens/a_line_1.mp4", b"small with sound")
        self.assert_refused("still have their sound: a_line_1.mp4")


class Archives(TemporaryFolder):
    """package.py."""

    def test_the_layout_of_an_archive(self) -> None:
        """Slashes in the names, and videos are not compressed."""
        files = {
            Path("NVSE/Plugins/a.ini"): self.write("a.ini", b"a" * 1000),
            Path("ScreenPresence/clips/b.mp4"): self.write("b.mp4", b"b" * 1000),
        }
        archive = self.folder / "dist" / "test-1.0.zip"
        with contextlib.redirect_stdout(io.StringIO()):
            package.write_archive(files, archive)
        with zipfile.ZipFile(archive) as written:
            sizes = {entry.filename: entry.compress_size for entry in written.infolist()}
            self.assertEqual(written.read("NVSE/Plugins/a.ini"), b"a" * 1000)
        self.assertLess(sizes["NVSE/Plugins/a.ini"], 100)
        self.assertEqual(sizes["ScreenPresence/clips/b.mp4"], 1000)
        self.assertEqual([path.name for path in archive.parent.iterdir()], [archive.name])


if __name__ == "__main__":
    unittest.main()
