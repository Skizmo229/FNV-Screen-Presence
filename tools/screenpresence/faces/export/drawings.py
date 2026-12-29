# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Packs the drawings of a face: the first part of its ScreenPresence_<Name>.dat, which the plugin reads.

docs/FACE-FILES.md describes the format. In short: tables for the colours, the wall and its grain, and then every part
of the face as a sprite, in an order that depends on the kind of the file. Victor, Jane, Marilyn, the police robot and
the soldier each have a kind of their own; all others share one.
"""
from __future__ import annotations

import struct
from collections.abc import Callable, Iterable, Mapping
from concurrent.futures import ThreadPoolExecutor
from typing import TypeVar

import numpy as np

from ..acting.vocabulary import BROW_TURNS, MOUTH_FORMS, MOUTHS, Brow, EyePose
from ..characters import CHARACTERS
from ..drawing.all_faces import FACE_CLASSES
from ..drawing.army import cigar
from ..drawing.army.face import Army
from ..drawing.common_face import CommonFace
from ..drawing.drawn_face import GRAIN_FULL_FROM, GRAIN_STRENGTH, SIDES, DrawnFace, Point
from ..drawing.jane.face import Jane
from ..drawing.layer import Layer, reduced
from ..drawing.marilyn.face import Marilyn
from ..drawing.police.face import Police
from ..drawing.victor.cigarette import HOLDS, draw_cigarette, draw_lip_in_front, hold_of, rest_of
from ..drawing.victor.face import Victor

THREADS = 4
BRIGHTNESSES = np.arange(2048) / 8          # what the colour tables have an entry for
TONE_SCALE = 256                            # brightness 1 in a sprite and in the wall
COVER_SCALE = 65535                         # full cover in a sprite
FULL_GRAIN = 65536                          # the plugin multiplies the grain and divides by this
SEEN = 0.0005                               # points with less cover are left out at the edges of a sprite
CHANGED = 0.01                              # brightness by which a mouth has to change Victor's head to be part of it
NO_SPRITE = struct.pack("<4i", 0, 0, 0, 0)
HANG_DEGREES = range(-5, 25)                # a cigarette or cigar is drawn for each of these angles

Eyes = Mapping[str, EyePose]
Box = tuple[int, int, int, int]
Item = TypeVar("Item")

EVERY_MOUTH = [(name, form == "smile") for form in MOUTH_FORMS for name in MOUTHS]


def drawings_of(who: str) -> bytes:
    """Draws a face, and packs all that comes before its lines."""
    face = FACE_CLASSES[who]()
    pack = _PACK_OF_KIND.get(type(face), _pack_common)
    return b"".join(pack(face, CHARACTERS[who].eyes))


# ---------------------------------------------------------------- pieces that all kinds have

def _in_parallel(pack: Callable[[Item], bytes], items: Iterable[Item]) -> list[bytes]:
    """Packs several drawings at once; the results keep the order of the items."""
    with ThreadPoolExecutor(THREADS) as pool:
        return list(pool.map(pack, items))


def _unsigned(values: np.ndarray, scale: float) -> np.ndarray:
    """Numbers of two bytes, in units of 1 / scale."""
    return (values * scale).round().clip(0, 65535).astype("<u2")


def _colours(face: DrawnFace) -> bytes:
    """The colour of every brightness."""
    return face.colours(BRIGHTNESSES).astype("<f4").tobytes()


def _wall_and_grain(face: DrawnFace) -> list[bytes]:
    """The wall, and the grain of the paper: grain * min(brightness, 90) is added to a brightness."""
    wall = _unsigned(reduced(face.wall / face.gain), TONE_SCALE)
    factor = face.grain * GRAIN_STRENGTH * TONE_SCALE * FULL_GRAIN / (GRAIN_FULL_FROM * TONE_SCALE)
    return [wall.tobytes(), factor.round().clip(-32768, 32767).astype("<i2").tobytes()]


def _box_around(is_seen: np.ndarray) -> Box:
    """The smallest box that holds all these points of the picture: left, top, right, bottom."""
    rows, columns = np.nonzero(is_seen)
    return int(columns.min()), int(rows.min()), int(columns.max()) + 1, int(rows.max()) + 1


def _sprite(face: DrawnFace, layer: Layer | None, box: Box | None = None) -> bytes:
    """A cut-out of the picture: where it is, how large, and tone and cover of each point. box: else what is seen."""
    if layer is None or not layer.cover.any():
        return NO_SPRITE
    tone, cover = reduced(layer.tone / face.gain), reduced(layer.cover)
    left, top, right, bottom = box or _box_around(cover > SEEN)
    region = np.s_[top:bottom, left:right]
    points = np.stack([_unsigned(tone[region], TONE_SCALE), _unsigned(cover[region], COVER_SCALE)], -1)
    x, y = left + face.shift[0], top + face.shift[1]
    return struct.pack("<4i", x, y, right - left, bottom - top) + points.tobytes()


def _place(face: DrawnFace, point: Point) -> bytes:
    """A point of the drawing, where it is on the glass."""
    return struct.pack("<2f", point[0] + face.shift[0], point[1] + face.shift[1])


def _eyes(face: DrawnFace, eyes: Eyes) -> list[bytes]:
    """Both eyes in every way that the face can use them."""
    return _in_parallel(lambda pose: _sprite(face, face.eyes(*pose)), eyes.values())


def _single_brows(face: DrawnFace) -> list[bytes]:
    """Every turn of the left brow, and then of the right one."""
    every = [(side, Brow(0, turn)) for side in SIDES for turn in BROW_TURNS]
    return _in_parallel(lambda item: _sprite(face, face.brow(*item)), every)


# ---------------------------------------------------------------- the kinds

def _pack_victor(face: Victor, eyes: Eyes) -> list[bytes]:
    """Kind VICTOR03."""
    parts = [b"VICTOR03", _colours(face), *_wall_and_grain(face), _sprite(face, face.neckerchief)]
    parts.append(_sprite(face, face.head))

    def mouth(item: tuple[str, bool]) -> bytes:
        """His face from the nose down with the jaw where it belongs, and what is in front of the cigarette."""
        name, smile = item
        head = face.head_with_mouth(name, smile)
        change = np.abs(head.tone - face.head.tone) + 90 * np.abs(head.cover - face.head.cover)
        box = _box_around(reduced(change) > CHANGED)
        return _sprite(face, head, box) + _sprite(face, draw_lip_in_front(head, name, smile))

    parts += _in_parallel(mouth, EVERY_MOUTH)
    parts += _eyes(face, eyes)
    parts += _single_brows(face)
    cigarettes = [(hold, hang) for hold in HOLDS for hang in HANG_DEGREES]
    parts += _in_parallel(lambda item: _sprite(face, draw_cigarette(*item)), cigarettes)
    for name, smile in EVERY_MOUTH:
        rest = rest_of(name, smile)
        parts.append(struct.pack("<3if", rest.dx, rest.dy, HOLDS.index(hold_of(name)), rest.hang_deg))
    return parts


def _pack_jane(face: Jane, eyes: Eyes) -> list[bytes]:
    """Kind JANE0002."""
    parts = [b"JANE0002", _colours(face), *_wall_and_grain(face), _place(face, face.lean_point)]
    parts.append(_sprite(face, face.hair))
    for earring in face.earrings:
        parts += [_place(face, earring.hook), _sprite(face, earring.layer)]
    parts += [_sprite(face, layer) for layer in (face.skin, face.front_hair, face.flower)]
    parts += _in_parallel(lambda item: _sprite(face, face.mouth(*item)), EVERY_MOUTH)
    return parts + _eyes(face, eyes) + _single_brows(face)


def _pack_marilyn(face: Marilyn, eyes: Eyes) -> list[bytes]:
    """Kind MARILYN2."""
    parts = [b"MARILYN2", _colours(face), face.alert_colours(BRIGHTNESSES).astype("<f4").tobytes()]
    parts += [*_wall_and_grain(face), _place(face, face.lean_point)]
    for hanging in (*face.flips, *face.earrings, face.curl):
        parts += [_place(face, hanging.hook), _sprite(face, hanging.layer)]
    parts += [_sprite(face, layer) for layer in (face.hair, face.skin, face.front)]
    parts += _in_parallel(lambda item: _sprite(face, face.mouth(*item)), EVERY_MOUTH)
    return parts + _eyes(face, eyes) + _single_brows(face)


def _pack_police(face: Police, eyes: Eyes) -> list[bytes]:
    """Kind POLICE02."""
    parts = [b"POLICE02", _colours(face), *_wall_and_grain(face), _place(face, face.lean_point)]
    parts += [_sprite(face, face.head), _sprite(face, face.nose)]
    parts += _in_parallel(lambda item: _sprite(face, face.jaw(*item)), EVERY_MOUTH)
    parts += _eyes(face, eyes)
    parts += _in_parallel(lambda turn: _sprite(face, face.brows(Brow(0, turn))), BROW_TURNS)
    return parts + _in_parallel(lambda turn: _sprite(face, face.turned_hat(turn)), BROW_TURNS)


def _pack_army(face: Army, eyes: Eyes) -> list[bytes]:
    """Kind ARMY0002."""
    parts = [b"ARMY0002", _colours(face), *_wall_and_grain(face), _place(face, face.lean_point)]
    parts += [_sprite(face, face.head), _sprite(face, face.nose)]
    for strap in face.straps:
        # where its hook is for each turn of the helmet
        parts += [_place(face, face.with_helmet(strap.hook, Brow(0, turn))) for turn in BROW_TURNS]
        parts += [_place(face, strap.hook), _sprite(face, strap.layer)]
    parts += [_place(face, cigar.LIP_POINT), _place(face, cigar.EMBER)]
    parts += _in_parallel(lambda item: _sprite(face, face.jaw(*item)), EVERY_MOUTH)
    parts += _eyes(face, eyes)
    parts += _in_parallel(lambda turn: _sprite(face, face.brows(Brow(0, turn))), BROW_TURNS)
    parts.append(_sprite(face, face.wrinkles()))
    for part in (face.helmet, face.helmet_inside):
        parts += _in_parallel(lambda turn: _sprite(face, face.turned_helmet(part, Brow(0, turn))), BROW_TURNS)
    parts += _in_parallel(lambda hang: _sprite(face, cigar.draw_cigar(hang)), HANG_DEGREES)
    for name, smile in EVERY_MOUTH:
        rest = cigar.rest_of(name, smile)
        parts.append(struct.pack("<3if", 0, rest.dy, 0, rest.hang_deg))
    return parts


HAS_STEAM, HAS_BIG_SCREEN = 1, 2            # flags


def _pack_common(face: CommonFace, eyes: Eyes) -> list[bytes]:
    """Kind FACE0002, for all other faces."""
    parts = [b"FACE0002", _colours(face), face.alert_colours(BRIGHTNESSES).astype("<f4").tobytes()]
    parts += _wall_and_grain(face)
    flags = HAS_STEAM * (face.steam_from is not None) + HAS_BIG_SCREEN * (face.big_screen is not None)
    parts += [_place(face, face.lean_point), _place(face, face.steam_from or (0, 0))]
    parts.append(struct.pack("<2I", face.manners, flags))
    parts += [_sprite(face, face.back), _sprite(face, face.front)]
    parts += _in_parallel(lambda item: _sprite(face, face.mouth(*item)), EVERY_MOUTH)
    parts += _eyes(face, eyes)
    parts += _single_brows(face)
    if face.big_screen:
        parts += _pack_big_screen(face)
    return parts


def _pack_big_screen(face: CommonFace) -> list[bytes]:
    """The large screen in the penthouse: its size, where the face is on it, and its light without a face."""
    screen = face.big_screen
    height, width = screen.light.shape[:2]
    # fine noise instead of steps: the dark parts have only a few tones
    noise = np.random.default_rng(4).random((height, width))[..., None]
    blue_green_red = (screen.light[..., ::-1] + noise).clip(0, 255).astype(np.uint8)
    return [
        struct.pack("<2i", width, height),
        struct.pack("<4f", *screen.face_middle, screen.face_size, screen.tone_like_light / face.gain),
        _place(face, screen.own_middle),
        blue_green_red.tobytes(),
    ]


_PACK_OF_KIND: dict[type[DrawnFace], Callable[[DrawnFace, Eyes], list[bytes]]] = {
    Victor: _pack_victor,
    Jane: _pack_jane,
    Marilyn: _pack_marilyn,
    Police: _pack_police,
    Army: _pack_army,
}
