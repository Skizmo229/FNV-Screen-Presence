# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Puts the mod together in build/mod, laid out as it is installed: its contents belong in the game's Data folder.

    NVSE/Plugins/   the plugin, its settings, the face files and the camera pictures
    MCM/, Config/   the settings menu; its scripts are in NVSE/user_defined_functions/
    textures/       the two still pictures of Mr. House that are seen where no video plays
    ScreenPresence/ when he may rest between two sentences; his videos, which are a download of their own, go there, too

A mod manager can use the folder as it is (install.py links it into Mod Organizer), so putting it together again leaves
the settings alone that were changed in there. package.py makes a clean one in a folder of its own.

    python tools/sp.py mod                      the settings stay if there are any, otherwise a player's
    python tools/sp.py mod --settings player    a player's settings
    python tools/sp.py mod --settings testing   with the keys for testing, and with the videos of the workspace
"""
from __future__ import annotations

import argparse
import shutil
from collections.abc import Iterator, Sequence
from dataclasses import dataclass
from pathlib import Path

from .. import config
from ..faces.characters import CHARACTERS
from ..house import folders
from ..house.clip_names import PAUSE_FILE
from . import NotReady, cameras, menu, settings_file

PLUGINS = Path("NVSE") / "Plugins"
PLUGIN = "ScreenPresence.dll"
TEXTURES = Path("textures")
PAUSES = Path("ScreenPresence") / "clips" / PAUSE_FILE
PICTURES = (            # where the game has what they replace
    Path("creatures/securitron/mrhouse_neutral.dds"),
    Path("dungeons/nvlucky38/nvpenthousemetalconsolescreenhouse.dds"),
)
FACE_FILES = tuple(character.face_file for character in CHARACTERS.values()) + (cameras.NAME,)


@dataclass(frozen=True)
class Sources:
    """Where the parts of the mod are before they are put together."""

    plugin: Path        # the .dll itself
    face_files: Path    # their folder
    pictures: Path      # the folder that has what goes into textures/
    pauses: Path        # the list of Mr. House's pauses

    def parts(self) -> Iterator[tuple[Path, Path, str]]:
        """(where it is, where it goes in the mod, how to make it) of every file that is only copied."""
        yield self.plugin, PLUGINS / PLUGIN, "python tools/sp.py build"
        for name in FACE_FILES:
            command = "cameras" if name == cameras.NAME else "faces all"
            yield self.face_files / name, PLUGINS / name, f"python tools/sp.py {command}"
        for picture in PICTURES:
            yield self.pictures / picture, TEXTURES / picture, "see docs/WORKSPACE.md"
        yield self.pauses, PAUSES, "python tools/sp.py house pauses"


def built() -> Sources:
    """What the other tools have made."""
    plugin = config.BUILD / "plugin" / PLUGIN
    return Sources(plugin, config.FACE_FILES, folders.mod_textures(), folders.clips() / PAUSE_FILE)


def put_together(mod: Path, sources: Sources, settings: str | None) -> None:
    """Fills the mod's folder. settings: the text of its settings file, or None to keep the one that is there."""
    parts = list(sources.parts())
    missing = [f"  {source}  ({command})" for source, _, command in parts if not source.is_file()]
    if missing:
        raise NotReady("These parts of the mod are missing:\n" + "\n".join(missing))
    for source, place, _ in parts:
        target = mod / place
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source, target)
    if settings is not None:
        settings_file.write(mod / PLUGINS / settings_file.NAME, settings)
    menu.write(mod)


def _settings_for(who: str) -> str | None:
    """The text of the settings file that the command line asks for; None: the one that is there stays."""
    text = settings_file.read_text()
    if who == "testing":
        return settings_file.for_testing(text, settings_file.workspace_folders(config.workspace()))
    if who == "player" or not (config.MOD / PLUGINS / settings_file.NAME).exists():
        return settings_file.for_players(text)
    return None


def main(arguments: Sequence[str] | None = None) -> None:
    """Puts the mod together in build/mod."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py mod", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--settings", choices=("keep", "player", "testing"), default="keep", help="which settings it gets (usual: keep)"
    )
    options = parser.parse_args(arguments)
    settings = _settings_for(options.settings)
    put_together(config.MOD, built(), settings)
    print(f"{config.MOD}: the mod is complete, its settings " + ("are new" if settings else "stay as they were"))
