# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Mr. House's videos for the second download: which files belong to it, and whether they are complete and up to date.

The download has the small copies that house/small_copies.py makes of his clips. Here nothing is changed: files() lists
them, and check() compares them with the clips in full quality.
"""
from __future__ import annotations

import json
from collections.abc import Iterable
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

from .. import config
from ..house import folders
from ..house.clip_names import ORDER_FILE, is_line_clip
from ..house.small_copies import AS_IT_IS, CLIP_FOLDERS, RECORD, SMALLER_FOLDER, has_sound
from . import NotReady, mod_folder

IN_THE_MOD = Path("ScreenPresence")         # as the usual settings say, see ScreenPresence.ini
LEADS = "_lead.txt"                         # how long the game waits before each line
NOTES = (ORDER_FILE, "_late.txt", LEADS, "_portrait.bmp")   # what the plugin reads besides, see house/clip_names.py
# Mod managers look for a folder of the game that they know, and don't know IN_THE_MOD: without this file, which lies in
# one, they say that the videos aren't a mod.
SIGN = "ScreenPresence_Videos.txt"
PROBES_AT_ONCE = 4
EXAMPLES = 3                                # so many names a message shows


@dataclass(frozen=True)
class VideoFolders:
    """The clips in full quality, and their small copies."""

    full: Path
    small: Path


def of_workspace() -> VideoFolders:
    """Where the workspace has them."""
    return VideoFolders(folders.videos(), folders.small_copies())


def _some(names: Iterable[str]) -> str:
    """A few names for a message."""
    names = sorted(names)
    more = f" and {len(names) - EXAMPLES} more" if len(names) > EXAMPLES else ""
    return ", ".join(names[:EXAMPLES]) + more


def _clip_names(folder: Path) -> set[str]:
    """The videos in a folder."""
    return {path.name for path in folder.glob("*.mp4")}


def files(small: Path) -> dict[Path, Path]:
    """{its place in the mod: where it is} of every file of the download."""
    found = {mod_folder.PLUGINS / SIGN: config.PLUGIN / SIGN}
    for name in CLIP_FOLDERS:
        folder = small / name
        for file in sorted(_clip_names(folder)) + [note for note in NOTES if (folder / note).exists()]:
            found[IN_THE_MOD / name / file] = folder / file
    return found


def _check_names(full: Path, small: Path) -> None:
    """Both folders have the same videos."""
    different = _clip_names(full) ^ _clip_names(small)
    if different:
        raise NotReady(f"{small} doesn't have the same videos as {full}: {_some(different)}")


def _check_copies(full: Path, small: Path, record: Path) -> None:
    """Each small copy was made from the clip as it is now, and nothing was wrong with it."""
    entries = json.loads(record.read_text(encoding="utf-8"))
    outdated = []
    for name in _clip_names(small) - set(AS_IT_IS):
        state = (full / name).stat()
        entry = entries.get(name, {})
        if entry.get("of") != [state.st_size, int(state.st_mtime)] or entry.get("problems"):
            outdated.append(name)
    if outdated:
        raise NotReady(f"the clips of these small copies have changed, or the copies aren't right: {_some(outdated)}")


def _check_leads(small: Path) -> None:
    """For every line it is known how long the game waits before it."""
    lines = (small / LEADS).read_text().splitlines()
    known = {line.split()[0] + ".mp4" for line in lines if line.strip()}
    spoken = {name for name in _clip_names(small) if is_line_clip(small / name)}
    if spoken - known:
        raise NotReady(f"{small / LEADS} lacks these lines: {_some(spoken - known)}")


def _check_notes(full: Path, small: Path) -> None:
    """What the plugin reads besides the videos hasn't changed since the copies were made."""
    def contents(path: Path) -> bytes | None:
        """What is in a file; None if it isn't there."""
        return path.read_bytes() if path.exists() else None

    outdated = [note for note in NOTES if contents(small / note) != contents(full / note)]
    if outdated:
        raise NotReady(f"these files in {small} are not the same as in {full}: {_some(outdated)}")


def _check_silence(videos: list[Path]) -> None:
    """No video has a sound track: his voice is the game's, and must not be given away."""
    with ThreadPoolExecutor(PROBES_AT_ONCE) as pool:
        loud = [video.name for video, sound in zip(videos, pool.map(has_sound, videos)) if sound]
    if loud:
        raise NotReady(f"these videos still have their sound: {_some(loud)}")


def check(where: VideoFolders) -> None:
    """Raises NotReady unless the small copies are complete, up to date and silent."""
    for name in CLIP_FOLDERS:
        full = where.full / name
        small = where.small / name
        _check_names(full, small)
        if name == SMALLER_FOLDER:
            _check_copies(full, small, where.small / RECORD)
        _check_leads(small)
        _check_notes(full, small)
    _check_silence([path for path in files(where.small).values() if path.suffix == ".mp4"])
