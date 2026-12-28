# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How the files in a folder of clips are called; the plugin finds them by these names (docs/ARCHITECTURE.md).

    <voice file>.mp4        he says a line
    <voice file>_rest.mp4   what he does after it while he waits for an answer, as a loop
    _idle.mp4               the loop for when nobody talks to him
    _order.txt              which clips follow each other in a speech (script.py)
    _late.txt               clips that begin with his eyes shut (eyes.py)
    _lead.txt               how long the game waits before each voice (leads.py)
    _pause.txt              when he may rest between two sentences (pauses.py)
    _portrait.bmp           the first picture of the idle (still_picture.py)
"""
from __future__ import annotations

from pathlib import Path

IDLE = "_idle.mp4"
ORDER_FILE = "_order.txt"
PAUSE_FILE = "_pause.txt"
REST_ENDING = "_rest"


def rest_clip(folder: Path, line: str) -> Path:
    """The clip of his rest after a line."""
    return folder / f"{line}{REST_ENDING}.mp4"


def is_line_clip(path: Path) -> bool:
    """Whether he says a line in this clip."""
    return path.suffix == ".mp4" and not path.name.startswith("_") and not path.stem.endswith(REST_ENDING)
