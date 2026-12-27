# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The police robot's jaw with all his mouths. It sinks the further his mouth is open.

A mouth that is open to the sides is flat on top, as it is when it's shut, and the lower lip hangs. The upper lip and
the creases at its ends are one line that gets thinner as it runs out; the lower lip begins and ends thin inside it.
"""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, even_stroke, joined, smooth_outline, with_widths
from ..uniformed_mouth import (
    INK, JAW_SHARE, TONGUE_AT_TEETH, Mouth, Opening, brush_points, paint_round_line, paint_teeth, paint_tongue,
    paint_tongue_at_teeth, paint_tooth_gaps, round_outline, sunk_with_jaw,
)
from .tones import SKIN, SKIN_SOFT, TONGUE

MIDDLE_X, LINE_Y = 505, 649     # the middle of his mouth, on the line where his lips meet

MOUTH = {
    "closed": Mouth(121, 0, 0),
    "small": Mouth(84, 2, 14, teeth=0.5),
    "teeth": Mouth(98, 3, 14, teeth=1.0),
    "ee": Mouth(110, 5, 19, teeth=1.0),
    "half": Mouth(90, 4, 30, teeth=0.4, tongue=0.5),
    "wide": Mouth(96, 7, 46, teeth=0.31, tongue=0.7),
    "big": Mouth(100, 9, 66, teeth=0.24, tongue=0.8),
    "n": Mouth(86, 3, 15, teeth=0.5, tongue=0.9),
    "l": Mouth(88, 4, 27, teeth=0.34, tongue=1.6),
    "th": Mouth(86, 4, 20, teeth=0.45, tongue=1.3),
    "fv": Mouth(86, 3, 12, teeth=1.0),
}
ROUND = {
    "oh": Mouth(52, 5, 48, tongue=0.5),
    "ooh": Mouth(37, 3, 30),
    "w": Mouth(29, 2, 18),
    "r": Mouth(49, 4, 21, teeth=0.5),
    "ch": Mouth(56, 5, 26, teeth=1),
}
SMILE_LIFT = 9                  # how far the corners go up

# his chin, in pieces that meet
JAW_LEFT = [
    (292.2, 634), (292, 655), (293.5, 672), (298.5, 687), (307, 702), (320, 717.5), (337, 732.5), (353, 742),
    (364, 746.5), (371, 748),
]
CHIN = [
    (373, 749), (384, 757.5), (400, 768.5), (420, 779.5), (440, 787.5), (462, 793), (484, 796.5), (507, 797.5),
    (530, 796), (552, 792), (577, 784), (599, 774.5), (618, 764), (628, 757), (638, 748.5),
]
JAW_RIGHT = [
    (639.5, 748), (646.5, 747), (658, 743.5), (673, 735), (689, 722.5), (703, 706.5), (712.5, 689), (717, 672),
    (718.3, 655), (718.3, 634),
]
SKIN_ABOVE_JAW = [(714, 645), (700, 616), (310, 616), (296, 645)]
BEHIND_NOSE = [(717, 600), (292, 600)]
# they run on into the line of his chin
JOWL_LEFT = [(364, 710, 1.5), (363.5, 721, 3.5), (365, 732, 5), (369.5, 743, 6), (376, 751, 6.5), (384, 757.5, 6.5)]
JOWL_RIGHT = [(646, 710, 1.5), (647, 721, 3.5), (645.5, 732, 5), (641, 743, 6), (635, 751, 6.5), (627, 757.5, 6.5)]
NOSE_SHADOW = [
    (441, 610), (453, 623), (466, 634), (482, 641), (504, 644.5), (524, 643), (541, 637.5), (557, 626), (572, 611),
    (545, 621), (520, 633), (503, 637), (486, 630), (465, 620),
]
DIMPLE = [(497, 781.5), (505, 780), (514, 781.5), (516.5, 776.5), (511, 772.5), (504, 775.5)]
# small creases beside his lower lip, from their outer end: how far outwards, how far down, how wide
LIP_CREASES = (
    [(23, -2, 1.5), (14, 6, 3), (6, 10, 3), (0, 11, 1.5)],
    [(34, -1, 1.5), (28, 5, 2.8), (21, 9, 1.5)],
)
TOOTH_GAPS = (-0.62, -0.37, -0.12, 0.13, 0.38, 0.63)    # shares of half the width of his mouth
LINE_WIDTH = 6.5


def chin_outline() -> np.ndarray:
    """Where his chin is while his mouth is shut."""
    return smooth_outline(JAW_LEFT, CHIN, JAW_RIGHT, BEHIND_NOSE)


def draw_jaw(name: str, smile: bool) -> Layer:
    """His jaw with a mouth, from the shadow of his nose down."""
    is_round = name in ROUND
    mouth = ROUND[name] if is_round else MOUTH[name]
    lift = SMILE_LIFT if smile else 0
    layer = Layer()
    inside = _paint_chin(layer, JAW_SHARE * mouth.drop)
    _paint_lower_lip(layer, mouth, is_round, lift, inside)
    if name == "closed":
        _paint_closed(layer, lift)
        return layer
    if is_round:
        opening = _round_opening(name, mouth)
        _paint_drawn_in_cheeks(layer, opening)
    else:
        opening = _wide_opening(mouth, lift)
    _paint_inside(layer, name, opening)
    if is_round:
        paint_round_line(layer, opening.outline)
    else:
        _paint_lip_lines(layer, opening, lift)
    return layer


def _paint_chin(layer: Layer, sink: float) -> np.ndarray:
    """His chin and jowls, sunk so far. Returns a mask of the lower half of his face."""
    outline = joined(*(curve(sunk_with_jaw(piece, sink)) for piece in (JAW_LEFT, CHIN, JAW_RIGHT)))
    layer.area(joined(outline[outline[:, 1] > 652], SKIN_ABOVE_JAW), SKIN)
    inside = mask_of(joined([(292, 560)], outline, [(718, 560)]))
    layer.area(curve(NOSE_SHADOW, closed=True), SKIN_SOFT, 0.7)
    layer.area(ellipse(652, 730, 60, 30, -35), SKIN_SOFT + 10, 12, inside)
    layer.area(ellipse(505, 806 + sink, 130, 16), SKIN_SOFT + 8, 8, inside)
    for piece, ends in ((JAW_LEFT, (1, 0.75)), (CHIN, (1, 1)), (JAW_RIGHT, (0.75, 1))):
        layer.line(even_stroke(sunk_with_jaw(piece, sink), LINE_WIDTH, ends), INK)
    layer.lines((sunk_with_jaw(JOWL_LEFT, sink), sunk_with_jaw(JOWL_RIGHT, sink)))
    layer.area(curve(np.array(DIMPLE, float) + (0, sink), closed=True), INK)
    return inside


def _paint_lower_lip(layer: Layer, mouth: Mouth, is_round: bool, lift: float, inside: np.ndarray) -> None:
    """The line under his lower lip, its shadow, and small creases beside it."""
    thickness = 44 - 0.16 * mouth.drop - (3 if lift else 0)
    y = LINE_Y + mouth.drop + thickness + 4
    half = np.interp(mouth.width, [27, 121], [33, 53])
    x = MIDDLE_X
    shadow = [
        (x - half + 6, y + 2), (x - half * 0.5, y + 12), (x, y + 16), (x + half * 0.5, y + 12), (x + half - 4, y + 2),
        (x, y - 2),
    ]
    layer.area(curve(shadow, closed=True), SKIN_SOFT, 1, inside)
    layer.line([
        (x - half, y + 4, 2.5), (x - half * 0.55, y + 1, 6), (x, y - 0.5, 8.5), (x + half * 0.55, y, 7.5),
        (x + half + 2, y + 2, 2.5),
    ])
    y = y - 6 - 0.4 * lift
    for outward in (-1, 1):
        x = MIDDLE_X + outward * (half + 25 if is_round else 74 + 0.24 * mouth.width)
        for crease in LIP_CREASES:
            layer.line([(x + outward * dx, y + dy, width) for dx, dy, width in crease], INK + 30)


def _paint_closed(layer: Layer, lift: float) -> None:
    """The line of his shut mouth, and the fold of his upper lip above its left end."""
    y = LINE_Y
    sag = lift * 0.9            # the middle goes down when the corners go up
    line = [
        (387, y + 12 - 2.2 * lift, 3), (394, y + 9.5 - 1.7 * lift, 5), (420, y + 4.5 - 0.75 * lift + sag * 0.3, 5),
        (450, y + 1.5 + sag * 0.4, 5), (480, y + 0.5 + sag * 0.7, 5.5), (505, y + sag * 0.8, 6),
        (540, y + 0.5 + sag * 0.7, 5.5), (570, y + 1.5 + sag * 0.4, 5), (600, y + 3.5 - 0.75 * lift + sag * 0.3, 5),
        (615, y + 6 - 1.6 * lift, 4.5), (627, y + 9.5 - 2.4 * lift, 2),
    ]
    fold = [
        (385.5, y + 10 - 2.1 * lift, 4), (382.5, y + 3 - 2 * lift, 5), (388, y - 3.5 - 1.8 * lift, 5),
        (399, y - 8.5 - 1.3 * lift, 5), (413, y - 11.5 - 0.8 * lift + sag * 0.2, 5), (433, y - 12.5 + sag * 0.3, 5),
        (455, y - 11 + sag * 0.45, 5), (477, y - 7 + sag * 0.6, 5), (495, y - 2.5 + sag * 0.75, 4.5),
        (508, y + sag * 0.8, 3),
    ]
    layer.area(joined(curve(fold), curve(line)[::-1]), SKIN)
    # around the corner of his lip in one go; then on to both ends, apart, as a line mustn't cross itself
    corner = (386, y + 7.5 - 2.05 * lift, 5)
    layer.lines(([line[3], line[2], line[1], corner, *fold[1:5]], line[2:], fold[3:]))


def _round_opening(name: str, mouth: Mouth) -> Opening:
    """An opening in the middle of his mouth."""
    y = LINE_Y + (mouth.drop - mouth.rise) / 2
    outline = round_outline(name, MIDDLE_X, y, mouth.width, (mouth.drop + mouth.rise) / 2)
    return Opening(outline, MIDDLE_X, mouth.width, LINE_Y, mouth)


def _paint_drawn_in_cheeks(layer: Layer, opening: Opening) -> None:
    """The creases beside a round mouth, and the soft shadow around it."""
    mouth, y = opening.mouth, LINE_Y
    middle_y = y + (mouth.drop - mouth.rise) / 2
    for outward in (-1, 1):
        x = MIDDLE_X + outward * (mouth.width + 15)
        crease = [
            (x - outward * 3, y - 9, 1.5), (x + outward * 3, middle_y, 4), (x - outward * 2, y + mouth.drop + 3, 1.5),
        ]
        layer.line(crease, INK + 20)
    layer.area(ellipse(MIDDLE_X, middle_y, mouth.width + 9, opening.height / 2 + 9), SKIN_SOFT + 14, 2)


def _corner_y(lift: float) -> float:
    """The corners of an open mouth are below the line where his lips meet, or above it when he smiles."""
    return 4 - lift * 1.5


def _wide_opening(mouth: Mouth, lift: float) -> Opening:
    """An opening from one corner to the other."""
    corner, up, down = _corner_y(lift), mouth.rise, mouth.drop
    x = MIDDLE_X + mouth.width * np.array([-1, -0.86, -0.6, -0.3, 0, 0.3, 0.6, 0.86, 1])
    # from the left corner to the middle; the other half is the same
    upper = [corner, 0.35 * corner - 0.5 * up, 0.1 * corner - 0.92 * up, -up, -up + 1.2]
    lower = [corner, 0.5 * corner + 0.42 * down, 0.2 * corner + 0.83 * down, 0.98 * down, down + 0.5]
    upper_edge, lower_edge = (
        curve(np.column_stack([x, LINE_Y + np.array(half + half[-2::-1])])) for half in (upper, lower)
    )
    outline = joined(upper_edge, lower_edge[::-1])
    return Opening(outline, MIDDLE_X, mouth.width, LINE_Y, mouth, upper_edge, lower_edge)


def _paint_inside(layer: Layer, name: str, opening: Opening) -> None:
    """Tongue and teeth in the dark of his mouth."""
    mouth = opening.mouth
    layer.area(opening.outline, INK)
    inside = mask_of(opening.outline)
    if mouth.tongue:
        paint_tongue(layer, opening, inside, TONGUE, 0.56)
    if mouth.teeth:
        top_y = LINE_Y - mouth.rise - 2
        paint_teeth(layer, opening, inside, top_y)
        if mouth.teeth == 1 and name != "fv":       # where the rows of teeth meet
            x, y = MIDDLE_X, LINE_Y + (mouth.drop - mouth.rise) / 2 + 1
            half = mouth.width
            meeting = [(x - half, y + 1), (x - half / 2, y), (x, y + 0.5), (x + half / 2, y), (x + half, y + 1)]
            layer.line(even_stroke(meeting, 2.4), INK + 30, 0.2, inside)
        tops = [(MIDDLE_X + share * mouth.width, top_y) for share in TOOTH_GAPS]
        paint_tooth_gaps(layer, opening, inside, tops, 0.4)
    if name in TONGUE_AT_TEETH:
        paint_tongue_at_teeth(layer, opening, inside, name, TONGUE + 16, 0.36)


def _paint_lip_lines(layer: Layer, opening: Opening, lift: float) -> None:
    """The upper lip with the creases at its ends, the lower lip, and the fold above the upper one."""
    # the creases, from the corners outwards: how far to the side, how far down, how wide
    if lift:
        crease = [(5.5, -2.55, 3.6), (10, -6, 2.4), (14, -9.67, 1)]
    else:
        crease = [(5.5, 1.5, 3.4), (10, 3.1, 2.2), (14, 4.9, 1)]
    y, half = LINE_Y + _corner_y(lift), opening.half_width
    left = [(MIDDLE_X - half - dx, y + dy, width) for dx, dy, width in crease[::-1]]
    right = [(MIDDLE_X + half + dx, y + dy, width) for dx, dy, width in crease]
    upper = with_widths(brush_points(opening.upper_edge), [0, 0.12, 0.5, 0.88, 1], [4.6, 5.6, 6, 5.6, 4.6])
    layer.line(np.concatenate([left, upper, right]))
    layer.line(with_widths(brush_points(opening.lower_edge), [0, 0.06, 0.5, 0.94, 1], [2.6, 4.8, 6, 4.8, 2.6]))

    # The fold of his upper lip is on the left, as when his mouth is shut; it doesn't touch the corner.
    # Its places are shares of half the width.
    top = LINE_Y - opening.mouth.rise - 0.6 * lift
    if lift:
        fold = [
            (0.85, top - 6.5, 1.2), (0.7, top - 11, 3.8), (0.5, top - 12.5, 4.3), (0.29, top - 11, 3.4),
            (0.12, top - 7.5, 1.2),
        ]
    else:
        fold = [
            (0.98, y - 8.5, 1.2), (0.88, top - 9.5, 3.8), (0.68, top - 13, 4.5), (0.44, top - 13, 4),
            (0.2, top - 9.5, 1.5),
        ]
    layer.line([(MIDDLE_X - half * share, fold_y, width) for share, fold_y, width in fold], INK + 8)
