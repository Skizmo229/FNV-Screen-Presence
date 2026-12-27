# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""_lead.txt: how many milliseconds the game takes from listing a voice of his until it can be heard.

The game starts the lip movements of a line before its sound. How long before is in the line's .lip file: the number of
its first frame, at 30 a second, is zero or below. From being listed to being heard takes 5 such frames, and one more
for each below zero. This was measured in the game and is right to within two of the game's pictures; only the first
line of a conversation can be sooner. The plugin uses it to have him on his way into a line's first pose for just that
long, instead of getting there at once and standing still.

A .lip file has a header of 12 bytes, then data in which 00 nn nn stands for nn zero bytes. The data begins with the
number of frames and the number of the first frame.
"""
from __future__ import annotations

import struct
from collections.abc import Iterable, Sequence
from pathlib import Path

from .. import config
from ..fnv import bsa
from . import folders
from .clip_names import is_line_clip

LEAD_FILE = "_lead.txt"
LIP_HEADER = 12             # bytes
LIP_FRAMES_PER_S = 30
FRAMES_BEFORE_SOUND = 5     # from being listed to being heard, if the first frame's number is 0


def first_frame(lip: bytes) -> int:
    """The number of the first frame in a .lip file: zero or below."""
    unpacked = bytearray()
    position = LIP_HEADER
    while len(unpacked) < 8:
        if lip[position]:
            unpacked.append(lip[position])
            position += 1
        else:
            unpacked += bytes(struct.unpack_from("<H", lip, position + 1)[0])
            position += 3
    _, first = struct.unpack_from("<Ii", unpacked)
    return first


def lead_ms(lip: bytes) -> int:
    """How long the game waits with the sound of the line that this .lip file belongs to."""
    return round((FRAMES_BEFORE_SOUND - first_frame(lip)) * 1000 / LIP_FRAMES_PER_S)


def read_leads(names: Iterable[str]) -> dict[str, int]:
    """The leads of these lines, from the game's archives of voices; the first archive that has a line counts."""
    wanted = set(names)
    leads: dict[str, int] = {}
    for path in sorted(config.game_data().iterdir()):
        if path.suffix.lower() != ".bsa" or "voices" not in path.name.lower():
            continue
        with bsa.Archive(path) as archive:
            for entry in archive.entries:
                name, _, kind = entry.path.rsplit("\\", 1)[-1].lower().rpartition(".")
                if kind == "lip" and name in wanted and name not in leads:
                    leads[name] = lead_ms(archive.read(entry))
    return leads


def write_leads(folder: Path, names: Iterable[str], leads: dict[str, int]) -> None:
    """Writes the leads of a folder's clips, sorted by name."""
    known = sorted(name for name in names if name in leads)
    with open(folder / LEAD_FILE, "w", encoding="utf-8", newline="\n") as file:
        file.writelines(f"{name} {leads[name]}\n" for name in known)
    values = [leads[name] for name in known]
    print(f"{folder}: {len(known)} lines, {min(values)} to {max(values)} ms")


def run(clip_folders: Sequence[Path]) -> None:
    """The step "leads": writes _lead.txt into these folders of clips, or into those of the three screens."""
    clip_folders = clip_folders or [folders.clips(), folders.dam_clips(), folders.dam_screens()]
    names = {folder: [path.stem for path in folder.iterdir() if is_line_clip(path)] for folder in clip_folders}
    wanted = {name for clips in names.values() for name in clips}
    leads = read_leads(wanted)
    for folder, clips in names.items():
        write_leads(folder, clips, leads)
    missing = sorted(wanted - set(leads))
    if missing:
        raise SystemExit(f"no .lip file for {len(missing)} lines: {', '.join(missing[:8])}")
