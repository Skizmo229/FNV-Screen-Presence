# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes the whole file of a face: its drawings, and then its lines. docs/FACE-FILES.md describes it.

    python tools/sp.py faces <face> [<face> ...]        (or all)

The files go to build/faces. All cores are busy for a while, about half a minute for a face.
"""
from __future__ import annotations

import argparse
from collections.abc import Sequence
from pathlib import Path

from ... import config
from ..characters import CHARACTERS
from .drawings import drawings_of
from .lines import check_approved, pack_lines

ALL = "all"


def write_face_file(who: str, path: Path) -> None:
    """Draws a face, lets it act all its lines, and writes both into a file for the plugin.

    Stops with an error, before anything is drawn, if a line that was judged good would act differently.
    """
    character = CHARACTERS[who]
    check_approved(character)
    data = drawings_of(who) + pack_lines(character)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    print(f"{path.name}: {len(data) / 1e6:.1f} MB")


def main(arguments: Sequence[str] | None = None) -> None:
    """Writes the files of the faces on the command line."""
    parser = argparse.ArgumentParser(
        prog="python tools/sp.py faces", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("faces", nargs="+", metavar="face", choices=[ALL, *CHARACTERS],
                        help=f"{', '.join(CHARACTERS)}, or {ALL}")
    faces = parser.parse_args(arguments).faces
    for who in CHARACTERS if ALL in faces else faces:
        write_face_file(who, config.FACE_FILES / CHARACTERS[who].face_file)
