# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor's mouths. The round ones are in round_mouth.py; all others hang from the line of his smile.

Each is painted on a head whose jaw has already sunk for it (lips.with_jaw).
"""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import BLACK, Layer, mask_of
from ..shapes import Points, curve, joined
from .lips import ROUND_MOUTHS, SMILE_WHEN_CLOSED, SMILE_WHEN_OPEN, in_mood
from .round_mouth import paint_round_mouth
from .tones import MOUTH_DARK, TEETH, TONGUE

RIGHT_CORNER = np.array((612, 508.8))       # of his mouth

# the crease beside his mouth; it starts under the cigarette, so further down the more his mouth is open
CREASE = [(609, 530, 5), (602, 546, 6.6), (595, 559, 5.8), (592, 565, 2.5)]
CREASE_OOH = [(606, 540, 5), (600, 552, 6.6), (595, 562, 5.5), (592.5, 567, 2.5)]
CREASES = {
    "closed": [(616, 520, 3), (610, 530, 6), (602, 545, 6.8), (595, 558, 6), (592, 563, 3)],
    "wide": [(607, 541, 5), (601, 554, 6.6), (595, 566, 5.5), (592.5, 571, 2.5)],
    "big": [(605, 549, 4.5), (600, 560, 6.4), (595, 571, 5.3), (593, 576, 2.5)],
    "oh": [(604, 553, 4), (599, 563, 6), (594.5, 572, 2.5)],
    "ooh": CREASE_OOH,
    "w": CREASE_OOH,
    "r": CREASE_OOH,
    "ch": CREASE_OOH,
}
GRIM_CIGARETTE_LOWER = 4        # without the smile the cigarette hangs a little lower, and the crease begins lower
GRIM_FOLD = [(494, 527, 1.5), (494.5, 534, 4.2), (500, 541, 3.8), (505, 544, 1.5)]      # under the free corner
PUSHED_CHEEK_EE = [(484.5, 483, 1.5), (485.5, 489.5, 4), (489.5, 495.5, 4)]     # beside a mouth that is pulled wide
PUSHED_CHEEK_WIDE = [(484, 484, 1.5), (485.5, 490, 4), (489.5, 495.5, 4)]

# closed
CLOSED_SHINE = [(536.5, 520), (600, 520), (596, 526), (588, 533), (540, 533)]
CLOSED_SHINE_EDGE = [(535, 520, 2), (535.5, 527, 2.6), (538.5, 533, 2)]
CLOSED_LOWER_LIP = [
    (537, 533.5), (560, 533.8), (586, 533), (582, 539), (573, 542.7), (560, 543.7), (548, 541.5), (540, 537.5),
]

# "f" and "v": his teeth on the lower lip
FV_TEETH = [
    (524, 512), (538, 517), (598, 516), (608, 512), (600, 523), (584, 528), (560, 529.5), (540, 527), (529, 520),
]
FV_TEETH_EDGE = [
    (523, 513, 4), (530, 521, 5), (542, 528, 5.5), (561, 530.5, 5.5), (584, 529, 5.5), (600, 523, 5), (609, 512, 4),
]
FV_LOWER_LIP = [(541, 538), (584, 537.5), (579, 543), (569, 546.5), (557, 546.5), (547, 543.5)]


class _ClenchedTeeth(NamedTuple):
    """A mouth that shows both rows of teeth."""

    lower_lip: Points
    left_corner: tuple[float, float]    # it opens from about there on
    between_rows: Points                # the line where they meet
    between_rows_tone: float
    chin: Points


CLENCHED = {
    "teeth": _ClenchedTeeth(
        [(602, 522), (585, 531), (560, 535), (538, 532), (518, 521)], (501, 500),
        [(508, 511, 1.5), (530, 523, 2.4), (560, 526.5, 2.6), (588, 524.5, 2.4), (608, 515, 1.5)], 22,
        [(545, 544.5, 2), (560, 547, 5), (576, 544, 2)],
    ),
    "ee": _ClenchedTeeth(       # stretched wide, the teeth a little apart
        [(604, 523), (587, 536), (560, 542), (534, 539), (510, 524)], (492, 494.5),
        [(500, 507, 2), (524, 524, 4.5), (558, 530.5, 5.5), (588, 527, 4.5), (609, 515, 2)], 6,
        [(541, 552, 2), (558, 555, 5), (576, 551.5, 2)],
    ),
}
CLENCHED_LIP_WIDTHS = (4, 6, 7, 7.5, 7, 6, 5)


class _OpenMouth(NamedTuple):
    """A mouth that one can see into."""

    lower_lip: Points
    left_corner: tuple[float, float]
    upper_teeth: float              # how far they reach down
    tongue: Points
    chin: Points


def _chin(lower: float) -> Points:
    """The line under the lower lip."""
    return [(544, 553 + lower, 2), (558, 555.5 + lower, 4.5), (572, 552 + lower, 2)]


def _wide_chin(lower: float) -> Points:
    """The same under a mouth that is wide open."""
    return [(526, 575 + lower, 2), (536, 581 + lower, 5), (549, 582 + lower, 5), (561, 576 + lower, 2)]


OPEN = {
    "small": _OpenMouth(
        [(602, 521.5), (586, 530.5), (561, 535), (537, 531.5), (518, 520.5)], (503, 502), 5.5,
        [(530, 541), (540, 532), (552, 529.5), (566, 530), (580, 531), (590, 540), (560, 550)], _chin(-7),
    ),
    "half": _OpenMouth(
        [(603, 523), (586, 536), (561, 543), (535, 539), (514, 525)], (498, 498), 7.5,
        [(522, 545), (532, 535), (548, 532), (562, 534), (578, 533), (592, 540), (560, 556)], _chin(0),
    ),
    "wide": _OpenMouth(
        [(604, 523), (590, 538), (571, 552), (549, 560.5), (529, 557), (512, 541), (499, 517)], (491, 493.5), 9.5,
        [(515, 560), (524, 547), (537, 542), (551, 545), (566, 541), (580, 545), (590, 560), (550, 575)],
        _wide_chin(0),
    ),
    "big": _OpenMouth(
        [(605, 525), (594, 544), (576, 562), (551, 572.5), (527, 568), (507, 548), (494, 517)], (488.5, 492), 10.5,
        [(510, 575), (520, 559), (535, 552), (551, 555.5), (568, 551), (584, 556), (594, 572), (550, 590)],
        _wide_chin(13),
    ),
    "l": _OpenMouth(
        [(603, 523), (586, 536), (561, 542), (535, 538), (514, 524)], (500, 499), 6.5,
        [(528, 545), (533, 533), (546, 524), (560, 522.5), (573, 525), (584, 534), (586, 548), (556, 556)], _chin(0),
    ),
    "n": _OpenMouth(
        [(602, 522), (586, 532.5), (561, 537.5), (537, 534), (517, 522)], (502, 501), 5,
        [(529, 541), (534, 529), (547, 522.5), (561, 521), (574, 523), (585, 531), (587, 543), (557, 550)], _chin(-5),
    ),
    "th": _OpenMouth(
        [(603, 523), (586, 535), (561, 541), (535, 537), (514, 524)], (500, 499), 8, [],
        [(545, 556.5, 2), (559, 559, 4.5), (573, 556, 2)],
    ),
}
OPEN_LIP_WIDTH = 7.5
TONGUE_TIP_SHADE = [(559, 526, 1.5), (559, 531, 2.2), (558, 537, 1.5)]      # of "l" and "n", at the upper teeth
# the tip of his tongue between the teeth and over the lip, for "th"
TH_TONGUE = [
    (537, 529), (560, 527), (583, 528.5), (580, 539), (571, 545), (559, 547), (547, 544.5), (539, 538),
]
TH_TONGUE_EDGE = [
    (536.5, 529, 3), (539, 538, 5), (547, 545, 6), (559, 547.5, 6.3), (571, 545.5, 6), (580.5, 539, 5),
    (584, 528.5, 3),
]
TH_TONGUE_MIDDLE = [(560, 532, 1.5), (559.5, 539, 2)]


def paint_mouth(head: Layer, name: str, smile: bool) -> None:
    """Paints a mouth on his head, with the creases that go with it."""
    _paint_creases(head, name, smile)
    if name in ROUND_MOUTHS:
        paint_round_mouth(head, name, smile)
        return
    if name == "closed":
        _paint_closed(head, smile)
        head.line(in_mood(SMILE_WHEN_CLOSED, smile))
        return
    if name == "fv":
        _paint_teeth_on_lip(head, smile)
    elif name in CLENCHED:
        _paint_clenched_teeth(head, name, smile)
    else:
        _paint_open_mouth(head, name, smile)
    head.line(in_mood(SMILE_WHEN_OPEN, smile))


def _paint_creases(head: Layer, name: str, smile: bool) -> None:
    """The crease beside the cigarette, and the fold under the free corner when he doesn't smile."""
    crease = np.array(CREASES.get(name, CREASE))
    lower = 0 if smile else GRIM_CIGARETTE_LOWER
    crease[:2, 1] += (lower + 1, lower / 2)
    head.line(crease)
    if not smile:
        head.line(GRIM_FOLD)


def _paint_closed(head: Layer, smile: bool) -> None:
    """The lower lip of the shut mouth, with the light on it."""
    head.area(in_mood(CLOSED_SHINE, smile), 93, 0.6)
    head.line(in_mood(CLOSED_SHINE_EDGE, smile), 52, 0.6)
    head.area(in_mood(curve(CLOSED_LOWER_LIP, closed=True, corners=(0, 2)), smile), BLACK)


def _paint_teeth_on_lip(head: Layer, smile: bool) -> None:
    """The upper teeth on the lower lip, for "f" and "v"."""
    head.area(in_mood(curve(FV_TEETH, closed=True, corners=(0, 3)), smile), TEETH)
    head.line(in_mood(FV_TEETH_EDGE, smile))
    head.area(in_mood(curve(FV_LOWER_LIP, closed=True, corners=(0, 1)), smile), BLACK)


def _upper_lip(left_corner: tuple[float, float]) -> np.ndarray:
    """The line of his smile from a point near the left corner to the right one: the upper edge of an open mouth."""
    line = curve(SMILE_WHEN_OPEN)[:, :2]
    line = line[:int(np.argmin(np.hypot(*(line - RIGHT_CORNER).T))) + 1]
    return line[int(np.argmin(np.hypot(*(line - left_corner).T))):]


def _opening(upper_lip: np.ndarray, lower_lip: Points) -> np.ndarray:
    """The outline of an open mouth."""
    return joined(upper_lip, curve([RIGHT_CORNER, *lower_lip, upper_lip[0]]))


def _lower_lip_line(upper_lip: np.ndarray, lower_lip: Points, widths: tuple[float, ...]) -> np.ndarray:
    """The brush line of the lower lip, from the left corner to the right one."""
    return np.column_stack([[upper_lip[0], *lower_lip[::-1], RIGHT_CORNER], widths])


def _paint_clenched_teeth(head: Layer, name: str, smile: bool) -> None:
    """A mouth that shows both rows of teeth."""
    mouth = CLENCHED[name]
    upper_lip = _upper_lip(mouth.left_corner)
    opening = mask_of(in_mood(_opening(upper_lip, mouth.lower_lip), smile))
    head.fill(opening, TEETH)
    head.line(in_mood(mouth.between_rows, smile), mouth.between_rows_tone, 0, opening)
    head.line(in_mood(_lower_lip_line(upper_lip, mouth.lower_lip, CLENCHED_LIP_WIDTHS), smile))
    head.line(mouth.chin)
    if name == "ee" and smile:
        head.line(PUSHED_CHEEK_EE)


def _paint_open_mouth(head: Layer, name: str, smile: bool) -> None:
    """A mouth that one can see into, with teeth and tongue."""
    mouth = OPEN[name]
    upper_lip = _upper_lip(mouth.left_corner)
    opening = mask_of(in_mood(_opening(upper_lip, mouth.lower_lip), smile))
    head.fill(opening, MOUTH_DARK)
    if mouth.tongue:
        head.area(in_mood(curve(mouth.tongue, closed=True), smile), TONGUE, 0.5, opening)
    head.area(in_mood(_upper_teeth(upper_lip, mouth.upper_teeth), smile), TEETH, 0, opening)
    if name in ("l", "n"):
        head.line(in_mood(TONGUE_TIP_SHADE, smile), 24, 0.3, opening)
    widths = (4, *([OPEN_LIP_WIDTH] * len(mouth.lower_lip)), 5)
    head.line(in_mood(_lower_lip_line(upper_lip, mouth.lower_lip, widths), smile))
    if name == "th":
        head.area(in_mood(curve(TH_TONGUE, closed=True, corners=(0, 2)), smile), 56)
        head.line(in_mood(TH_TONGUE_EDGE, smile))
        head.line(in_mood(TH_TONGUE_MIDDLE, smile), 30, 0.3)
    head.line(mouth.chin)
    if name in ("wide", "big") and smile:
        head.line(PUSHED_CHEEK_WIDE)


def _upper_teeth(upper_lip: np.ndarray, reach: float) -> np.ndarray:
    """The outline of the teeth under his upper lip. They get shorter towards both corners."""
    share = np.linspace(0, 1, len(upper_lip))
    depth = 4 + reach * np.clip(np.minimum(share / 0.16, (1 - share) / 0.12), 0, 1) ** 0.6
    return joined(upper_lip, (upper_lip + np.column_stack([0 * share, depth]))[::-1])
