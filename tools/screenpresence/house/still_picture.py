# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The still pictures that belong to the idle, so that the game's own picture of him never shows.

The first picture of the idle is written twice for the big screen: as _portrait.bmp beside the clips, from which the
plugin starts and to which it goes back, and as the texture of his screen, for the moment before the plugin takes over.
The robot at Hoover Dam gets the first picture of the square idle as its texture. Make them again whenever the idle has
been made again.
"""
from __future__ import annotations

import struct
from pathlib import Path

from PIL import Image

from ..ffmpeg import run_ffmpeg
from . import folders
from .clip_names import IDLE

SIDE = 1024                 # of the textures: square as the game's own; the big screen stretches it to 16:10
BIG_SCREEN_TEXTURE = Path("dungeons", "nvlucky38", "nvpenthousemetalconsolescreenhouse.dds")
DAM_ROBOT_TEXTURE = Path("creatures", "securitron", "mrhouse_neutral.dds")
PORTRAIT = "_portrait.bmp"

# Of the header of a .dds file
HEADER_SIZE, FORMAT_SIZE = 124, 32
HAS = 0x2100F               # caps, height, width, pitch, pixel format, number of mipmaps
RGB_WITH_ALPHA = 0x41
MASKS = (0xFF0000, 0xFF00, 0xFF, 0xFF000000)
TEXTURE_WITH_MIPMAPS = 0x401008


def write_dds(path: Path, picture: Image.Image) -> None:
    """Writes a square picture as an uncompressed texture of 32 bits, with all its smaller copies (mipmaps)."""
    copies = []
    side = picture.width
    while side:
        copies.append(picture.resize((side, side), Image.BOX).convert("RGBA").tobytes("raw", "BGRA"))
        side //= 2
    size = picture.width
    header = struct.pack("<7I44x", HEADER_SIZE, HAS, size, size, size * 4, 0, len(copies))
    pixel_format = struct.pack("<8I", FORMAT_SIZE, RGB_WITH_ALPHA, 0, 32, *MASKS)
    capabilities = struct.pack("<5I", TEXTURE_WITH_MIPMAPS, 0, 0, 0, 0)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b"DDS " + header + pixel_format + capabilities + b"".join(copies))
    print(f"wrote {path}")


def make_for_big_screen(clips: Path, textures: Path) -> None:
    """The two pictures for the big screen, from the idle in this folder of clips."""
    bitmap = clips / PORTRAIT
    filters = "scale=in_color_matrix=bt709:in_range=tv:out_range=pc,format=bgr24"
    run_ffmpeg(["-i", clips / IDLE, "-vf", filters, "-frames:v", "1", bitmap])
    print(f"wrote {bitmap}")
    picture = Image.open(bitmap).convert("RGB").resize((SIDE, SIDE), Image.LANCZOS)
    write_dds(textures / BIG_SCREEN_TEXTURE, picture)


def make_for_dam_robot(clips: Path, textures: Path) -> None:
    """The texture for the robot at Hoover Dam, from the square idle in this folder of clips."""
    size = ["-frames:v", "1", "-vf", f"scale={SIDE}:{SIDE}:flags=lanczos"]
    raw = run_ffmpeg(["-i", clips / IDLE, *size, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"])
    write_dds(textures / DAM_ROBOT_TEXTURE, Image.frombytes("RGB", (SIDE, SIDE), raw))


def run(for_dam: bool, clips: Path | None = None, textures: Path | None = None) -> None:
    """The step "still"."""
    textures = textures or folders.mod_textures()
    if for_dam:
        make_for_dam_robot(clips or folders.dam_clips(), textures)
    else:
        make_for_big_screen(clips or folders.clips(), textures)
