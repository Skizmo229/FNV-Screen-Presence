# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Installs the mod into the Mod Organizer 2 that local.toml names, to try it out in the game.

    python tools/sp.py install              the mod as it is built: a link to build/mod, so a change is there at once
    python tools/sp.py install --release    the mod as a player has it: the downloads from dist/, unpacked

It only says what it would do; add --apply to do it. It needs no plugin file (.esp) and no place in the load order: in
Mod Organizer, tick the mod "Screen Presence (development)" or "Screen Presence <version>" in a profile of yours.

It can also make a profile for the tests, as a copy of another one with a saves folder of its own:

    --profile "Screen Presence test" --copy-of Default              the same mods, and Screen Presence
    --profile "Screen Presence alone" --copy-of Default --alone     only the game, xNVSE and Screen Presence
    --profile ... --copy-of ... --without "Some Mod"                the same mods but this one (as often as needed)

Another mod or profile is never touched, a profile that exists stays as it is, and nothing is done while Mod Organizer
or the game is running.
"""
from __future__ import annotations

import argparse
import os
import shutil
import zipfile
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from pathlib import Path

from .. import config
from . import NotReady, mod_folder, mod_organizer, package
from .mod_organizer import ModOrganizer

DEVELOPMENT_MOD = "Screen Presence (development)"
RELEASE_MOD = f"Screen Presence {package.VERSION}"
NEEDED_FILES = (mod_organizer.MODLIST, *mod_organizer.PLUGIN_LISTS, mod_organizer.PROFILE_SETTINGS)


@dataclass(frozen=True)
class Step:
    """Something to be done: what is said about it, and how it is done."""

    text: str
    do: Callable[[], object]


@dataclass(frozen=True)
class NewProfile:
    """A profile that is to be made."""

    name: str
    copy_of: str
    alone: bool = False             # no other mods, and only the plugins of the game itself
    without: tuple[str, ...] = ()   # mods that are switched off in it

    def leaves_out(self, mod: str) -> bool:
        """Whether a mod is off in it. Only one Screen Presence can be on."""
        return self.alone or mod in self.without or mod in (DEVELOPMENT_MOD, RELEASE_MOD)


def link_built_mod(organizer: ModOrganizer, built: Path) -> list[Step]:
    """What is to be done for the mod as it is built: nothing if the link is there."""
    if not (built / mod_folder.PLUGINS / mod_folder.PLUGIN).is_file():
        raise NotReady(f"{built} has no plugin: python tools/sp.py mod --settings testing")
    link = organizer.mod(DEVELOPMENT_MOD)
    if not os.path.lexists(link):
        return [Step(f'link the mod "{DEVELOPMENT_MOD}" to {built}', lambda: mod_organizer.make_link(link, built))]
    if link.resolve() != built.resolve():
        raise NotReady(f"{link} is there already, but it isn't a link to {built}")
    return []


def _unpack_anew(mod: Path, archives: Sequence[Path]) -> None:
    """Unpacks the downloads into the mod's folder, in place of what was unpacked there before."""
    if mod.exists():
        shutil.rmtree(mod)          # fails if it is a link
    for archive in archives:
        with zipfile.ZipFile(archive) as source:
            source.extractall(mod)


def unpack_downloads(organizer: ModOrganizer, main: Path, videos: Path) -> list[Step]:
    """What is to be done for the mod as a player has it."""
    if not main.is_file():
        raise NotReady(f"{main} isn't there: python tools/sp.py package")
    mod = organizer.mod(RELEASE_MOD)
    if mod.exists() and not (mod / mod_folder.PLUGINS / mod_folder.PLUGIN).is_file():
        raise NotReady(f"{mod} is there already, but it isn't Screen Presence")
    archives = [archive for archive in (main, videos) if archive.is_file()]
    names = " and ".join(archive.name for archive in archives)
    without = "" if len(archives) == 2 else f" ({videos.name} isn't there: Mr. House keeps his still picture)"
    again = ", in place of the one that is there" if mod.exists() else ""
    return [Step(f'make the mod "{RELEASE_MOD}" from {names}{without}{again}', lambda: _unpack_anew(mod, archives))]


def _changed_files(source: Path, profile: NewProfile, mod: str) -> dict[str, list[str]]:
    """{file: its lines} of what is different in the new profile."""
    lines = {name: mod_organizer.read_lines(source / name) for name in NEEDED_FILES}
    mods = mod_organizer.with_mod(lines[mod_organizer.MODLIST], mod, profile.leaves_out)
    switches = mod_organizer.switches_of_copy(lines[mod_organizer.PROFILE_SETTINGS])
    changed = {mod_organizer.MODLIST: mods, mod_organizer.PROFILE_SETTINGS: switches}
    if profile.alone:
        of_the_game = {path.name.lower() for path in config.game_data().iterdir()}
        for name in mod_organizer.PLUGIN_LISTS:
            changed[name] = mod_organizer.only_plugins(lines[name], of_the_game)
    return changed


def _write_profile(source: Path, target: Path, changed: dict[str, list[str]]) -> None:
    """Copies the files of a profile, except for the saves and the ones that are different."""
    (target / "saves").mkdir(parents=True)
    for path in sorted(source.iterdir()):
        if not path.is_file() or any(mark in path.name for mark in mod_organizer.BACKUPS):
            continue
        if path.name in changed:
            mod_organizer.write_lines(target / path.name, changed[path.name])
        else:
            shutil.copy2(path, target / path.name)


def make_profile(organizer: ModOrganizer, profile: NewProfile, mod: str) -> list[Step]:
    """What is to be done for a profile with this mod: nothing if there is one of that name."""
    target = organizer.profile(profile.name)
    if target.exists():
        print(f'there is a profile "{profile.name}" already: it stays as it is')
        return []
    source = organizer.profile(profile.copy_of)
    missing = [name for name in NEEDED_FILES if not (source / name).is_file()]
    if missing:
        raise NotReady(f'the profile "{profile.copy_of}" isn\'t there, or lacks {", ".join(missing)}')
    changed = _changed_files(source, profile, mod)
    mods = sum(line.startswith(mod_organizer.ON) for line in changed[mod_organizer.MODLIST])
    text = f'make the profile "{profile.name}" from "{profile.copy_of}" (mods that are on: {mods})'
    return [Step(text, lambda: _write_profile(source, target, changed))]


def _options(arguments: Sequence[str] | None) -> argparse.Namespace:
    """Reads the command line."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py install", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("--release", action="store_true", help="the downloads, not the mod as it is built")
    parser.add_argument("--apply", action="store_true", help="do it, don't only say it")
    parser.add_argument("--profile", metavar="NAME", help="make a profile with the mod in it")
    parser.add_argument("--copy-of", metavar="NAME", help="the profile it is copied from")
    parser.add_argument("--alone", action="store_true", help="no other mods in it")
    parser.add_argument("--without", metavar="MOD", action="append", default=[], help="a mod that is off in it")
    options = parser.parse_args(arguments)
    if bool(options.profile) != bool(options.copy_of):
        parser.error("--profile and --copy-of belong together")
    if (options.alone or options.without) and not options.profile:
        parser.error("--alone and --without are about a new profile: say --profile and --copy-of too")
    return options


def main(arguments: Sequence[str] | None = None) -> None:
    """Says what is to be done, and does it with --apply."""
    options = _options(arguments)
    organizer = ModOrganizer(config.mod_organizer())
    if not organizer.is_complete():
        raise NotReady(f"{organizer.folder} is no Mod Organizer with its mods and profiles in it")
    if options.release:
        mod = RELEASE_MOD
        steps = unpack_downloads(organizer, package.MAIN_ARCHIVE, package.VIDEO_ARCHIVE)
    else:
        mod = DEVELOPMENT_MOD
        steps = link_built_mod(organizer, config.MOD)
    if options.profile:
        profile = NewProfile(options.profile, options.copy_of, options.alone, tuple(options.without))
        steps += make_profile(organizer, profile, mod)
    running = mod_organizer.running_programs()
    if running and options.apply and steps:
        raise NotReady(f"{' and '.join(running)} is running: close it first")
    for step in steps:
        print(step.text if options.apply else f"would {step.text}")
        if options.apply:
            step.do()
    if not steps:
        print("nothing to do")
    elif not options.apply:
        print("Nothing was changed: add --apply to do it.")
