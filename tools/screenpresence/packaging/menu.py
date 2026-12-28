# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes the settings menu that the game shows under Mod Configuration, and the values it starts with.

MCM Extender reads the menu from MCM/ScreenPresence.json and keeps its values in Config/ScreenPresenceMenu.ini. Both are
made from the table in settings.py and the values in ScreenPresence.ini. ScreenPresence.ini stays the place where the
settings are: each time the game starts, the plugin (src/, class SettingsMenu) brings the menu's values up to date from
it, and it writes back what is changed in the menu. So the values file can be written anew at any time.

    python tools/sp.py menu             writes both into build/mod
    python tools/sp.py menu --check     only checks the table against ScreenPresence.ini
    python tools/sp.py menu docs        writes docs/SETTINGS.md
"""
from __future__ import annotations

import argparse
import json
from collections.abc import Mapping, Sequence
from pathlib import Path

from .. import config
from . import settings, settings_doc, settings_file

SCRIPTS = config.PLUGIN / "menu_scripts"
SCRIPT_FOLDER = "ScreenPresence"                            # in the folder where xNVSE looks for scripts
SCRIPTS_IN_MOD = Path("NVSE") / "user_defined_functions" / SCRIPT_FOLDER
MENU_FILE = Path("MCM") / "ScreenPresence.json"             # in the mod's folder
VALUES_FILE = Path("Config") / "ScreenPresenceMenu.ini"

# what MCM Extender calls the kinds of lines
HEADING_TYPE = 0
CHOICE_TYPE = 1
NUMBER_TYPE = 2
SWITCH_TYPE = 5
COLOR_TYPE = 9
LINE_TYPES = {
    settings.Choice: CHOICE_TYPE, settings.CustomColor: COLOR_TYPE, settings.Number: NUMBER_TYPE,
    settings.Switch: SWITCH_TYPE,
}


def _variable(key: str, default: int) -> dict:
    """A value in the menu's own file."""
    return {"configINI": f"{settings_file.SECTION}:{key}", "default": default}


def _line(line: settings.Heading | settings.Setting, values: Mapping[str, str]) -> dict:
    """One line of a page, as MCM Extender reads it."""
    if isinstance(line, settings.Heading):
        return {"title": line.title, "enable": 1, "type": HEADING_TYPE}
    entry = {
        "title": line.title,
        "enable": 1,
        "type": LINE_TYPES[type(line)],
        "mouse": line.text,
        "vars": [_variable(key, line.menu_value(int(values[key]))) for key in line.keys],
    }
    if line.script:
        entry["call"] = {"type": "file", "value": f"{SCRIPT_FOLDER}\\{line.script}"}
    if line.only_if:
        # a line that isn't usable is hidden, unless "disable" says that it is only grey
        usual = 0       # of every setting that others depend on
        entry["state"] = _variable(line.only_if.key, usual) | {"value": line.only_if.value}
        if not line.only_if.else_hidden:
            entry["state"]["disable"] = 1
    if isinstance(line, settings.Number):
        entry["scale"] = {
            "valueDecimal": 0,
            "valueIncrement": line.step,
            "valueMin": line.least,
            "valueMax": line.most,
            "suffix": " " + line.unit,
        }
    if isinstance(line, settings.Choice):
        entry["strings"] = list(line.names)
    return entry


def menu(values: Mapping[str, str]) -> dict:
    """The whole menu, as MCM Extender reads it. Pages and lines are numbered from 1."""
    pages = {}
    for number, page in enumerate(settings.PAGES, 1):
        pages[str(number)] = {
            "listTitle": page.title,
            "pageTitle": f"Screen Presence: {page.title}",
            "columns": page.columns,
            "enable": 1,
            "options": {str(place): _line(line, values) for place, line in enumerate(page.lines, 1)},
        }
    pages["1"]["active"] = 1
    return {
        "modName": "ScreenPresence",
        "displayName": "Screen Presence",
        "description": "Animated Mr. House and Securitrons.",
        "saveFile": VALUES_FILE.name,
        "minMCMVersion": 1.0,
        "minModVersion": 1.0,
        "requirements": [{"type": "dll", "file": "ScreenPresence", "version": 1}],
        "submenus": pages,
    }


def menu_values(values: Mapping[str, str]) -> str:
    """The menu's own file with its values."""
    lines = [f"[{settings_file.SECTION}]\n"]
    for setting in settings.all_settings():
        for key in setting.keys:
            lines.append(f"{key} = {setting.menu_value(int(values[key]))}\n")
    return "".join(lines)


def write(mod: Path) -> None:
    """Writes the menu, its values and its scripts into the mod's folder."""
    values = settings_file.usual_values()
    files = {MENU_FILE: json.dumps(menu(values), indent="\t") + "\n", VALUES_FILE: menu_values(values)}
    for script in sorted(SCRIPTS.glob("*.gek")):
        files[SCRIPTS_IN_MOD / script.name] = script.read_text(encoding="ascii")
    for name, text in files.items():
        path = mod / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="ascii", newline="\r\n")


def main(arguments: Sequence[str] | None = None) -> None:
    """Writes the menu or the page about the settings, or only checks the table."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py menu", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("what", nargs="?", choices=("game", "docs"), default="game", help="which one (usual: game)")
    parser.add_argument("--check", action="store_true", help="write nothing, only check the table of settings")
    options = parser.parse_args(arguments)
    settings_file.usual_values()
    if options.check:
        written = "nothing written"
    elif options.what == "docs":
        settings_doc.write()
        written = str(settings_doc.PAGE)
    else:
        write(config.MOD)
        written = f"{config.MOD / MENU_FILE}, {config.MOD / VALUES_FILE}"
    count = len(settings.all_settings())
    print(f"{count} settings on {len(settings.PAGES)} pages, all of them in ScreenPresence.ini: {written}")
