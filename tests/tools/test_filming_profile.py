# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The settings files of the profile in which it is filmed."""
from __future__ import annotations

import tempfile
import unittest
import unittest.mock
from pathlib import Path

from screenpresence.filming import profile
from screenpresence.filming.profile import with_switches, with_values
from screenpresence.packaging import NotReady, settings_file
from screenpresence.packaging.mod_organizer import ModOrganizer


class GameSettings(unittest.TestCase):
    """with_values, for fallout.ini and its like."""

    LINES = ["[General]", "sName=a", "[Display]", "iSize W=800", "bFull Screen = 1", "fGamma=1", "[Audio]", "iSize W=3"]

    def test_values_are_replaced(self) -> None:
        """Only in their section; the old ones are gone, whatever their spaces, and the rest stays in its order."""
        changed = with_values(self.LINES, "display", {"bFull Screen": 0, "iSize W": 2560})
        self.assertEqual(changed[:3], self.LINES[:3])
        self.assertCountEqual(changed[3:5], ["bFull Screen=0", "iSize W=2560"])
        self.assertEqual(changed[5:], ["fGamma=1", "[Audio]", "iSize W=3"])

    def test_a_section_that_is_missing(self) -> None:
        """It comes at the end."""
        self.assertEqual(with_values(["[A]", "x=1"], "B", {"y": 2}), ["[A]", "x=1", "[B]", "y=2"])


class ModSettings(unittest.TestCase):
    """with_switches, for the settings of Screen Presence."""

    def test_the_way_a_file_is_written_stays(self) -> None:
        """The plugin's file has no spaces, the menu's has."""
        self.assertEqual(with_switches(["; One=1", "One=1", "Two=1"], ("One",), "0"), ["; One=1", "One=0", "Two=1"])
        self.assertEqual(with_switches(["One = 1"], ("One",), "0"), ["One = 0"])

    def test_a_setting_that_is_missing(self) -> None:
        """Then the filming doesn't know this version of the mod."""
        with self.assertRaisesRegex(NotReady, "One is 0 times"):
            with_switches(["Two=1"], ("One",), "0")

    def test_everything_but_the_glitches_is_as_usual(self) -> None:
        """What somebody has chosen in the menu doesn't get into the trailer."""
        files = profile.usual_settings()
        in_plugin = settings_file.values_in(files[profile.PLUGIN_SETTINGS])
        usual = settings_file.usual_values()
        self.assertGreater(len(in_plugin), 50)
        for key, value in in_plugin.items():
            self.assertEqual(value, "0" if key in profile.OWN_GLITCHES else usual[key], key)
        self.assertIn(f"\nScanLines = {usual['ScanLines']}\n", files[profile.MENU_SETTINGS])
        self.assertIn("\nScreenGlitches = 0\n", files[profile.MENU_SETTINGS])


class InstalledMod(unittest.TestCase):
    """check_installed: is Screen Presence there at all?"""

    def _check(self, *mods: str) -> None:
        """Two mods; only "My mod 12 (2)" has the plugin."""
        with tempfile.TemporaryDirectory() as folder:
            organizer = ModOrganizer(Path(folder))
            organizer.mod("Screen Presence Videos").mkdir(parents=True)
            plugin = organizer.mod("My mod 12 (2)") / profile.PLUGIN
            plugin.parent.mkdir(parents=True)
            plugin.touch()
            with unittest.mock.patch.object(profile.settings, "profile", lambda: "Mine"):
                profile.check_installed(organizer, list(mods))

    def test_any_name_will_do(self) -> None:
        """People install it from an archive, whose name has numbers in it."""
        self._check("# a comment", "+Screen Presence Videos", "+My mod 12 (2)")

    def test_it_has_to_be_on(self) -> None:
        """The videos alone aren't enough."""
        with self.assertRaisesRegex(NotReady, "Mine"):
            self._check("+Screen Presence Videos", "-My mod 12 (2)")


if __name__ == "__main__":
    unittest.main()
