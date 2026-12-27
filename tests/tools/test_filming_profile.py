# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The settings files of the profile in which it is filmed."""
from __future__ import annotations

import unittest

from screenpresence.filming.profile import with_switches, with_values
from screenpresence.packaging import NotReady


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


if __name__ == "__main__":
    unittest.main()
