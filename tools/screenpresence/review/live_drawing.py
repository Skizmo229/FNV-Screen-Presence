# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Has the plugin draw a line of a face without the game, and hands the pictures to ffmpeg.

The program for that is tools/draw_face, which has the same code that draws in the game. So what is judged is what is
played. This is the only module that knows how that program is called.
"""
from __future__ import annotations

import hashlib
import subprocess
from collections.abc import Sequence
from pathlib import Path

from .. import config
from ..faces.acting.vocabulary import STEP_SECONDS
from ..faces.drawing.layer import PICTURE_SIZE
from ..packaging import NotReady

PROGRAM = config.BUILD / "tools" / "draw_face.exe"
ON_A_ROBOT = "robot"    # not on the big screen in the penthouse
EVERY_PICTURE = "1"
KEEPS_STILL = ">"       # before the command for the pictures: he doesn't blink and look around of his own accord
SENT_PICTURES = (
    "-f", "rawvideo", "-pix_fmt", "bgr0", "-s", f"{PICTURE_SIZE}x{PICTURE_SIZE}", "-r", f"{1 / STEP_SECONDS:g}",
    "-i", "-",
)


def program_digest() -> str:
    """Changes when the program is built from other sources."""
    if not PROGRAM.exists():
        raise NotReady(f"{PROGRAM} is missing: python tools/sp.py build")
    return hashlib.md5(PROGRAM.read_bytes()).hexdigest()


def _in_quotes(argument: str | Path) -> str:
    """An argument as cmd.exe hands it on unchanged."""
    return f'"{argument}"'


def draw_line(
    face_file: Path, line_name: str, starts_at_s: float, seconds: float, output: Sequence[str | Path]
) -> None:
    """Draws `seconds` of a face that begins to say this line after starts_at_s; before and after it, it waits.

    output: ffmpeg's options for the pictures, and the file to write.
    """
    command = " ".join(["ffmpeg", "-v error -y", *map(_in_quotes, (*SENT_PICTURES, *output))])
    arguments = [face_file, EVERY_PICTURE, KEEPS_STILL + command, f"{seconds:.2f}", line_name, f"{starts_at_s}"]
    result = subprocess.run([PROGRAM, ON_A_ROBOT, *arguments], capture_output=True, text=True, check=False)
    if result.returncode or not Path(output[-1]).exists():
        raise RuntimeError(f"{line_name} could not be drawn: {result.stdout} {result.stderr}")
