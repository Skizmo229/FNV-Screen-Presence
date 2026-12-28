# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The table of settings, ScreenPresence.ini, the menu and docs/SETTINGS.md say the same."""
from __future__ import annotations

import json
import tempfile
import unittest
from pathlib import Path

from screenpresence.packaging import menu, settings, settings_doc, settings_file

FOLDER_KEYS = set(settings_file.WORKSPACE_FOLDERS)
TESTING_KEYS = {"AudioDir", "PlayKey", "StopKey"}


class SettingsTable(unittest.TestCase):
    """settings.py against ScreenPresence.ini."""

    def test_it_fits_the_file(self) -> None:
        """Both have the same keys, and every usual value is one the menu can show."""
        settings.check(settings_file.values_in(settings_file.read_text()))

    def test_a_missing_setting_is_noticed(self) -> None:
        """A key that only one side has is an error, and the message names it."""
        values = settings_file.usual_values()
        del values["Smoke"]
        values["Mirrors"] = "1"
        with self.assertRaises(ValueError) as caught:
            settings.check(values)
        self.assertIn("Smoke is not in ScreenPresence.ini", str(caught.exception))
        self.assertIn("Mirrors is not in the table", str(caught.exception))

    def test_a_value_the_menu_cant_show_is_noticed(self) -> None:
        """Out of range, between two steps, or not in the list."""
        for key, value in (("Victor", "2"), ("SirenVolume", "205"), ("SirenVolume", "15"), ("SirenSounds", "9"),
                           ("SirenSounds", "0"), ("VictorColor", "5"), ("AllColor", "6"), ("AllBlue", "256")):
            with self.subTest(key=key, value=value), self.assertRaisesRegex(ValueError, key):
                settings.check(settings_file.usual_values() | {key: value})


class SettingsFile(unittest.TestCase):
    """The two kinds of ScreenPresence.ini that are made from the one in the repository."""

    def test_players_get_no_keys_for_testing(self) -> None:
        """Everything else is there, with its value, and no comment about them is left."""
        text = settings_file.for_players(settings_file.read_text())
        usual = settings_file.usual_values()
        expected = {key: value for key, value in usual.items() if key not in TESTING_KEYS}
        self.assertEqual(settings_file.values_in(text), expected)
        self.assertNotIn("Only for testing", text)
        self.assertNotIn("F10", text)

    def test_other_comments_stay(self) -> None:
        """Only the comment right above a setting for testing goes."""
        text = "; about one\nOne=1\n; about the key\n; more about it\nPlayKey=121\nStopKey=122\n; about two\nTwo=2\n"
        self.assertEqual(settings_file.for_players(text), "; about one\nOne=1\n; about two\nTwo=2\n")

    def test_tests_get_the_folders_of_the_workspace(self) -> None:
        """All settings in the same order; only the folders and the keys for testing are different."""
        folders = settings_file.workspace_folders(Path("X:/material"))
        text = settings_file.for_testing(settings_file.read_text(), folders)
        usual = settings_file.usual_values()
        values = settings_file.values_in(text)
        self.assertEqual(list(values), list(usual))
        self.assertEqual({key for key in values if values[key] != usual[key]}, FOLDER_KEYS | TESTING_KEYS)
        self.assertEqual(Path(values["DamClipDir"]), Path("X:/material/house/dam/clips"))

    def test_no_folder_of_a_computer(self) -> None:
        """The folders of the videos are inside the mod."""
        for key, value in settings_file.usual_values().items():
            if key in FOLDER_KEYS and value:
                self.assertTrue(value.startswith("ScreenPresence\\"), key)


class Menu(unittest.TestCase):
    """What MCM Extender reads."""

    def setUp(self) -> None:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.mod = Path(folder.name)
        menu.write(self.mod)
        self.values = settings_file.usual_values()

    def lines(self) -> dict[str, dict]:
        """{key: line of the menu} from the file."""
        contents = json.loads((self.mod / menu.MENU_FILE).read_text(encoding="ascii"))
        found = {}
        for page in contents["submenus"].values():
            for line in page["options"].values():
                if "vars" in line:
                    found[line["vars"][0]["configINI"].removeprefix("ScreenPresence:")] = line
        return found

    def test_every_setting_has_a_line(self) -> None:
        """With its usual value; the list of sirens counts from 0."""
        lines = self.lines()
        self.assertEqual(list(lines), [setting.keys[0] for setting in settings.all_settings()])
        for setting, line in zip(settings.all_settings(), lines.values()):
            offset = 1 if setting.key == "SirenSounds" else 0
            expected = [
                {"configINI": f"ScreenPresence:{key}", "default": int(self.values[key]) - offset}
                for key in setting.keys
            ]
            self.assertEqual(line["vars"], expected)

    def test_kinds_of_lines(self) -> None:
        """A switch, a slider and a list, as MCM Extender numbers them."""
        lines = self.lines()
        self.assertEqual(lines["Victor"]["type"], menu.SWITCH_TYPE)
        self.assertEqual(lines["SirenSounds"]["type"], menu.CHOICE_TYPE)
        self.assertEqual(len(lines["SirenSounds"]["strings"]), 8)
        self.assertEqual(lines["VictorColor"]["type"], menu.CHOICE_TYPE)
        self.assertEqual(lines["VictorColor"]["strings"], ["As in the game", "Amber", "Green", "Blue", "Custom"])
        self.assertEqual(lines["VictorRed"]["type"], menu.COLOR_TYPE)

    def test_lines_that_depend_on_others(self) -> None:
        """The color box is there once its line says Custom; that line is grey while all have one color."""
        lines = self.lines()
        custom = lines["VictorColor"]["strings"].index("Custom")
        self.assertEqual(
            lines["VictorRed"]["state"], {"configINI": "ScreenPresence:VictorColor", "default": 0, "value": custom}
        )
        self.assertEqual(
            lines["VictorColor"]["state"],
            {"configINI": "ScreenPresence:AllColor", "default": 0, "value": 0, "disable": 1},
        )
        self.assertNotIn("state", lines["AllColor"])
        for line in lines.values():
            if "state" in line:
                key = line["state"]["configINI"].removeprefix("ScreenPresence:")
                self.assertEqual(int(self.values[key]), line["state"]["default"])

    def test_scripts_are_there(self) -> None:
        """Those that the lines call, with the name of the values file in them."""
        lines = self.lines()
        self.assertEqual(lines["SirenSounds"]["call"], {"type": "file", "value": "ScreenPresence\\OnSiren.gek"})
        for line in lines.values():
            if "call" in line:
                script = self.mod / "NVSE" / "user_defined_functions" / line["call"]["value"].replace("\\", "/")
                self.assertIn(f'SaveCachedIniFile "{menu.VALUES_FILE.name}"', script.read_text(encoding="ascii"))
        slider = lines["GlitchFrom"]
        self.assertEqual(slider["type"], menu.NUMBER_TYPE)
        self.assertEqual(
            slider["scale"],
            {"valueDecimal": 0, "valueIncrement": 1, "valueMin": 1, "valueMax": 300, "suffix": " s"},
        )

    def test_values_file(self) -> None:
        """The menu's own file has the same values as the lines, in Windows' line ends."""
        contents = (self.mod / menu.VALUES_FILE).read_bytes().decode("ascii")
        self.assertTrue(contents.startswith("[ScreenPresence]\r\n"))
        values = dict(line.split(" = ") for line in contents.splitlines()[1:])
        defaults = {
            variable["configINI"].removeprefix("ScreenPresence:"): str(variable["default"])
            for line in self.lines().values() for variable in line["vars"]
        }
        self.assertEqual(values, defaults)


class SettingsPage(unittest.TestCase):
    """docs/SETTINGS.md."""

    def test_it_is_up_to_date(self) -> None:
        """If this fails: python tools/sp.py menu docs."""
        self.assertEqual(settings_doc.PAGE.read_text(encoding="utf-8"), settings_doc.text())

    def test_every_setting_is_on_it(self) -> None:
        """Each has a row of its own."""
        text = settings_doc.text()
        for key in settings_file.usual_values():
            names = text.count(f"| `{key}`") + text.count(f", `{key}`")
            self.assertGreaterEqual(names, 1, key)


if __name__ == "__main__":
    unittest.main()
