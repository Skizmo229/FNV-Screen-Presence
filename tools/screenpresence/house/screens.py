# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The screens that show videos, the pieces that are made for each of them, and the portraits they show.

A piece is the sound of one generated video: several speeches with silence between them, up to about a minute. For
every screen its speeches can be packed into pieces automatically (speeches.py). For Mr. House a table made by hand
does it better, as it puts together what belongs together in story and mood (grouping.py).
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

from . import folders, script
from .tables import CUT_LIST

SCREEN_ASPECT = 1.6         # the big screen shows its texture this much wider than high (measured on the model: 1.613)
SQUARE = 1.0


@dataclass(frozen=True)
class EyePlaces:
    """Where the eyes are in somebody's picture, measured by hand on a small copy of it."""

    width: int                                      # of that copy
    height: int
    corners: tuple[tuple[int, int], ...]            # (top, left) of each eye
    eye_height: int
    eye_width: int


@dataclass(frozen=True)
class Portrait:
    """A face that the generator animates. Files are named from the workspace's folder of inputs on."""

    picture: str                    # what the generator gets: grey, 16:9, with black at the sides
    description: str                # how a request to the generator begins
    aspect: float                   # width of the part between the black sides, against its height
    body: str                       # the folder with head_zone.png and body_still.png (hands.py)
    eyes: EyePlaces


@dataclass(frozen=True)
class Screen:
    """A screen, or a group of screens that show the same clips. Folders are below the workspace's folder of videos."""

    name: str
    title: str
    voice: str                      # whose script: one of script.VOICES
    target: str                     # what the script calls this screen
    packed: str                     # the folder of its automatic pieces
    prefix: str                     # what their names begin with
    directions: str                 # the table that says how he feels in each of them
    generated: str                  # the folder for the videos
    portrait: Portrait
    tint: str                       # the table that puts the colour back
    recordings: str = ""            # one recording for each speech: what the hand-made table's numbers count
    grouping: str = ""              # that table
    grouped: str = ""               # the folder of the pieces that were put together by hand
    comes_first: bool = True        # its pieces are worth more than those of the screens where this is False
    clip_height: int = 0            # clips are made smaller, down to this height; 0 = as large as the video
    has_waits: bool = True          # he waits for an answer on this screen

    def cut_lists(self) -> list[Path]:
        """The cut lists whose pieces may be cut for this screen."""
        if self.voice == "elijah":
            return [folders.videos() / self.packed / CUT_LIST]
        return sorted(folders.videos().glob(f"*/{CUT_LIST}"))


HOUSE = Portrait(
    picture="house_16x9_grey.png",
    description="Head-and-shoulders portrait.",
    aspect=SCREEN_ASPECT,
    body="",
    eyes=EyePlaces(432, 270, ((114, 168), (114, 220)), 20, 34),
)
ELIJAH = Portrait(
    picture="elijah/elijah_16x9_grey.png",
    description="Head-and-shoulders portrait of an old man in a high-collared robe.",
    aspect=SQUARE,
    body="elijah",
    eyes=EyePlaces(270, 270, ((85, 107), (85, 139)), 14, 24),
)
# Mr. House in the clips of the square screens, after square_screens.py has made him smaller
SQUARE_HOUSE_EYES = EyePlaces(512, 512, ((234, 191), (234, 274)), 32, 54)

_HOUSE_TINT = "house_green_tint.cube"

SCREENS = {
    screen.name: screen
    for screen in (
        Screen(
            name="lucky38",
            title="Mr. House, big screen",
            voice="house",
            target=script.PENTHOUSE_SCREEN,
            packed="chunks_1min",
            prefix="g",
            directions="directions_lucky38.csv",
            generated="generated",
            portrait=HOUSE,
            tint=_HOUSE_TINT,
            recordings="chunks",
            grouping="pieces_lucky38.csv",
            grouped="chunks_short",
        ),
        Screen(
            name="hoover_dam",
            title="Mr. House, Hoover Dam",
            voice="dam",
            target=script.DAM_ROBOT_SCREEN,
            packed="dam",
            prefix="d",
            directions="directions_hoover_dam.csv",
            generated="generated",
            portrait=HOUSE,
            tint=_HOUSE_TINT,
            recordings="dam",
            grouping="pieces_hoover_dam.csv",
            grouped="dam_short",
            has_waits=False,
        ),
        Screen(
            name="power_plant",
            title="Mr. House, power plant",
            voice="house",
            target=script.POWER_PLANT_SCREEN,
            packed="panel",
            prefix="p",
            directions="directions_power_plant.csv",
            generated="generated",
            portrait=HOUSE,
            tint=_HOUSE_TINT,
            grouped="panel_short",  # a single piece, made without a table
            has_waits=False,
        ),
        Screen(
            name="elijah_fountain",
            title="Elijah, fountain",
            voice="elijah",
            target=script.FOUNTAIN_HOLOGRAM,
            packed="elijah/fountain",
            prefix="ef",
            directions="directions_elijah.csv",
            generated="elijah/generated",
            portrait=ELIJAH,
            tint="elijah/fountain_cyan_tint.cube",
            comes_first=False,
            clip_height=720,
        ),
        Screen(
            name="elijah_vault",
            title="Elijah, vault",
            voice="elijah",
            target=script.VAULT_SCREEN,
            packed="elijah/vault",
            prefix="ev",
            directions="directions_elijah.csv",
            generated="elijah/generated",
            portrait=ELIJAH,
            tint="elijah/vault_green_tint.cube",
            comes_first=False,
            clip_height=720,
        ),
    )
}
