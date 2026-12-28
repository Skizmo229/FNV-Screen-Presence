# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Makes the Mod Organizer profile in which it is filmed, as a copy of the one that local.toml names.

What is different in it: the helper mod is on, the game runs in a window of the trailer's size and goes on while another
window is in front, and Screen Presence has its usual settings, whatever somebody has chosen in the menu, except that it
plays no glitches of its own accord. So every take looks the same. What comes from an alarm, a hit or a death stays. The
profile and the mod in Mod Organizer are both called NAME; they are made anew each time, and nothing else is touched.
"""
from __future__ import annotations

import shutil
from collections.abc import Mapping
from pathlib import Path

from .. import config
from ..packaging import NotReady, menu, mod_folder, mod_organizer, settings_file
from ..packaging.mod_organizer import ModOrganizer
from . import HEIGHT, WIDTH, settings
from .progress import report

NAME = "Screen Presence Filming"
START_SAVE = "FilmingStart"                         # what the save is called in the profile
SAVE_FILES = (".fos", ".nvse")                      # the save, and what xNVSE keeps beside it
GAME_SETTINGS = ("fallout.ini", "falloutprefs.ini", "falloutcustom.ini")
HELPER_MOD = Path(__file__).with_name("game_scripts")

# Switched off for filming, in the plugin's own settings and in those of its menu.
OWN_GLITCHES = ("ScreenGlitches", "BigScreenRolls", "JumpGlitches")
PLUGIN = mod_folder.PLUGINS / mod_folder.PLUGIN
PLUGIN_SETTINGS = mod_folder.PLUGINS / settings_file.NAME
MENU_SETTINGS = menu.VALUES_FILE


def with_values(lines: list[str], section: str, values: Mapping[str, object]) -> list[str]:
    """The lines of an .ini file with these values in this section."""
    new = [f"{key}={value}" for key, value in values.items()]
    heading = f"[{section.lower()}]"
    start = next((number for number, line in enumerate(lines) if line.strip().lower() == heading), None)
    if start is None:
        return [*lines, f"[{section}]", *new]
    end = next((number for number in range(start + 1, len(lines)) if lines[number].startswith("[")), len(lines))
    changed = {key.lower() for key in values}
    others = [line for line in lines[start + 1:end] if line.split("=", 1)[0].strip().lower() not in changed]
    return lines[:start + 1] + new[::-1] + others + lines[end:]


def with_switches(lines: list[str], keys: tuple[str, ...], value: str) -> list[str]:
    """The lines of a settings file with this value for each of these keys, which have to be there once."""
    lines = list(lines)
    for key in keys:
        places = [number for number, line in enumerate(lines) if "=" in line and line.split("=", 1)[0].strip() == key]
        if len(places) != 1:
            raise NotReady(f"{key} is {len(places)} times in the settings of Screen Presence")
        name, old_value = lines[places[0]].split("=", 1)
        space = " " if old_value.startswith(" ") else ""        # the menu writes "key = value"
        lines[places[0]] = f"{name}={space}{value}"
    return lines


def _organizer() -> ModOrganizer:
    """The Mod Organizer that local.toml names."""
    organizer = ModOrganizer(config.mod_organizer())
    if not organizer.is_complete():
        raise NotReady(f"{organizer.folder} is no Mod Organizer with its mods and profiles in it")
    return organizer


def check_installed(organizer: ModOrganizer, mods: list[str]) -> None:
    """Whether Screen Presence is on in the profile. The mod may have any name: people install it from an archive."""
    names = [line[1:] for line in mods if line.startswith(mod_organizer.ON) and line[1:] != NAME]
    if not any((organizer.mod(name) / PLUGIN).is_file() for name in names):
        raise NotReady(f'the profile "{settings.profile()}" has no Screen Presence that is on')


def usual_settings() -> dict[Path, str]:
    """{file in the mod: its text}: the usual settings of Screen Presence and of its menu, without its own glitches."""
    files = {
        PLUGIN_SETTINGS: settings_file.for_players(settings_file.read_text()),
        MENU_SETTINGS: menu.menu_values(settings_file.usual_values()),
    }
    return {
        file: "\n".join(with_switches(text.splitlines(), OWN_GLITCHES, "0")) + "\n" for file, text in files.items()
    }


def _install_mod(organizer: ModOrganizer) -> None:
    """The helper mod, with settings for Screen Presence in it. It stands above that mod, so its files count."""
    mod = organizer.mod(NAME)
    if mod.exists():
        shutil.rmtree(mod)
    shutil.copytree(HELPER_MOD, mod)
    about = "[General]\nmodid=0\nversion=\ncomments=Only for filming (tools/screenpresence/filming)\n"
    (mod / "meta.ini").write_text(about, encoding="utf-8")
    for file, text in usual_settings().items():
        (mod / file).parent.mkdir(parents=True, exist_ok=True)
        mod_organizer.write_lines(mod / file, text.splitlines())


def _install_profile(source: Path, target: Path, mods: list[str]) -> None:
    """The copy of the profile, with the save in its own folder of saves."""
    (target / "saves").mkdir(parents=True, exist_ok=True)
    for file in source.iterdir():
        if file.is_file() and not any(mark in file.name for mark in mod_organizer.BACKUPS):
            shutil.copy2(file, target / file.name)
    mod_organizer.write_lines(target / mod_organizer.MODLIST, mod_organizer.with_mod(mods, NAME, lambda _: False))
    switches = mod_organizer.read_lines(source / mod_organizer.PROFILE_SETTINGS)
    mod_organizer.write_lines(target / mod_organizer.PROFILE_SETTINGS, mod_organizer.switches_of_copy(switches))
    window = {"bFull Screen": 0, "iSize W": WIDTH, "iSize H": HEIGHT}
    for name in GAME_SETTINGS:
        lines = with_values(mod_organizer.read_lines(target / name), "Display", window)
        mod_organizer.write_lines(target / name, with_values(lines, "General", {"bAlwaysActive": 1}))
    for ending in SAVE_FILES:
        save = source / "saves" / (settings.save() + ending)        # a full path in local.toml stays as it is
        if save.is_file():
            shutil.copy2(save, target / "saves" / (START_SAVE + ending))
        elif ending == SAVE_FILES[0]:
            raise NotReady(f"{save} isn't there: set save under [filming] in local.toml")


def install() -> None:
    """Makes the profile and the helper mod. Only while nobody has the game (shared_game.to_ourselves)."""
    organizer = _organizer()
    source = organizer.profile(settings.profile())
    if not (source / mod_organizer.MODLIST).is_file():
        raise NotReady(f'there is no profile "{settings.profile()}": set profile under [filming] in local.toml')
    mods = mod_organizer.read_lines(source / mod_organizer.MODLIST)
    check_installed(organizer, mods)
    _install_mod(organizer)
    _install_profile(source, organizer.profile(NAME), mods)
    report(f'installed: mod and profile "{NAME}", from "{settings.profile()}"')


def switch_glitches(on: bool) -> None:
    """The mod's own glitches in the profile: off for the trailer, on for the checks that look at them."""
    mod = _organizer().mod(NAME)
    for file in (PLUGIN_SETTINGS, MENU_SETTINGS):
        if not (mod / file).is_file():
            raise NotReady(f"{mod / file} isn't there: python tools/sp.py film install")
        lines = with_switches(mod_organizer.read_lines(mod / file), OWN_GLITCHES, "1" if on else "0")
        mod_organizer.write_lines(mod / file, lines)
    report(f"the glitches are {'on' if on else 'off'} in \"{NAME}\"")
