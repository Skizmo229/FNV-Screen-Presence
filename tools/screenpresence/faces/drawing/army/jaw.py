# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The soldier's jaw: stubble, chin and all his mouths. It sinks the further his mouth is open.

The left corner of his mouth stays shut around the cigar. The upper lip is one line from the cigar on into the crease
at the other corner, thinner as it runs out; the lower lip begins and ends thin inside that line.
"""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import between, curve, ellipse, even_stroke, joined, with_widths
from ..uniformed_mouth import (
    INK, JAW_SHARE, TONGUE_AT_TEETH, Mouth, Opening, brush_points, paint_round_line, paint_teeth, paint_tongue,
    paint_tongue_at_teeth, paint_tooth_gaps, round_outline, sunk_with_jaw,
)
from .cigar import rest_of
from .mouths import LINE_Y, MOUTH, ROUND
from .tones import SKIN, STUBBLE, STUBBLE_SHADE, TONGUE

CIGAR_X = 433                   # where the cigar ends and his mouth begins
ROUND_X = 492                   # the middle of his round mouths
SMILE_WIDER = 8                 # how much further the right corner is to the right when he smiles

# one line from under the cigar round to his ear
JAW = [
    (337, 616), (343, 640), (346, 664), (346, 686), (345, 705), (346, 723), (351.5, 743), (361, 761), (374, 777),
    (388, 783), (403, 786), (437, 789), (468, 791), (499, 792), (531, 791), (553, 787), (578, 779), (600, 769.5),
    (619, 758.5), (640, 743), (662, 727.5), (680, 713), (694, 699), (694.5, 677), (694.5, 652), (694.5, 630),
    (694, 606),
]
JAW_CORNER = 22                 # the position of the sharp one, below his ear
JAW_BEHIND_MOUTH = [(690, 560), (337, 560)]
JAW_WIDTH = 6.4
# short hairs on it: at which point of the line, how far from there to the next one, which way they lie, how long
BRISTLES = [
    (3, 0.1, -1, 7), (4, 0.2, -1, 9), (5, 0.4, -1, 8), (6, 0.3, -1, 10), (6, 0.95, -1, 7), (7, 0.7, -1, 9),
    (9, 0.2, 1, 8), (10, 0.4, -1, 7), (11, 0.2, 1, 9), (12, 0.1, -1, 7), (12, 0.8, 1, 8), (13, 0.7, -1, 9),
    (14, 0.6, 1, 7), (15, 0.6, 1, 9), (16, 0.7, 1, 8), (17, 0.6, 1, 9), (18, 0.7, 1, 7), (19, 0.6, 1, 9),
    (20, 0.5, 1, 8), (21, 0.4, 1, 9), (22, 0.2, -1, 8), (23, 0.1, -1, 9), (24, 0.1, -1, 7), (25, 0, -1, 9),
]
# the edge of his stubble: over his lip, along the fold, up his cheek and the side of his face
STUBBLE_EDGE = [
    (333, 618), (366, 615), (380, 606), (397, 598), (413, 593.5), (432, 592), (480, 588), (523, 592), (547, 601.5),
    (567, 612.5), (587, 626), (607, 637), (612, 628), (605, 614), (593, 602), (609, 606), (623, 617), (635, 628),
    (647, 620), (654, 609), (661, 592), (670, 570), (678, 537), (683, 505), (684, 480), (684, 455),
]
# it follows the fold when he smiles
STUBBLE_EDGE_SMILE = STUBBLE_EDGE[:10] + [
    (588, 621), (610, 634), (617.5, 625), (609, 606), (596, 591), (613, 597), (628, 609), (639, 623),
] + STUBBLE_EDGE[18:]
STUBBLE_CORNERS = (11, 14, 17)
STUBBLE_BESIDE_EAR = [(694, 508), (689.5, 496), (686.5, 477), (684.5, 455)]
SHADE_EDGE = [
    (684, 455), (684, 480), (683, 505), (678, 537), (670, 570), (661, 592), (655.5, 610), (653, 631), (652.5, 668),
    (650, 692), (641, 712), (624, 731), (601, 749), (578, 764), (548, 784),
]
SHADE_BELOW = [(560, 800), (720, 800), (720, 640)]
DOTS = [
    (365, 717.5), (388, 720), (376.5, 745.5), (402, 739), (426, 730), (420, 757), (488, 726), (521, 712), (510, 738),
    (492.5, 760), (532, 752), (545, 726), (556, 699), (586, 710), (571, 736), (673, 600), (655, 623), (677, 627.5),
    (661, 649),
]
DOT_RADIUS = 3.7
CHIN_CLEFT = [(453, 729, 2), (452, 740, 5.5), (453, 752, 6.5), (455.5, 762, 5), (458.5, 769, 1.5)]
FOLD = [(586, 598, 2), (603, 616, 6), (617.5, 633, 8.5), (625, 649.5, 9), (621, 667.5, 7), (608, 685, 1.5)]
FOLD_SMILE = [(588, 586, 2), (607, 602, 6), (623, 620, 8.5), (631.5, 638, 9), (629, 655, 7), (619, 671, 1.5)]
CHEEK_OVER_CIGAR = [(378.5, 598, 1.5), (372, 607, 4.5), (367, 618, 5.5)]

# the light lower lip: its lower edge for the closed mouth, whose right end is at LIP_RIGHT
LIP_EDGE = [
    (395, 652), (409, 663), (424, 670), (442, 674.5), (468, 676), (497, 676), (518, 672), (535, 666.5), (549, 659),
]
LIP_LEFT, LIP_RIGHT = 395, 567
LIP_THICKNESS = 45
LIP_WIDTHS = [1.8, 5, 7.3, 8, 7.5, 5.8, 1.6]

CLOSED_LINE = [
    (430, 626, 5), (450, 629.5, 4.5), (475, 629, 4.8), (505, 629.5, 5.5), (532, 629.5, 6), (549, 630.5, 7),
    (561, 636, 7.5), (569, 642.5, 6.5), (576, 650, 1.8),
]
# a grin on the side without the cigar
CLOSED_LINE_SMILE = [
    (430, 626, 5), (450, 629, 5), (475, 631, 5.5), (505, 630.5, 6), (532, 626, 6.5), (554, 617.5, 6.5),
    (571, 606, 5.5), (581, 595, 1.8),
]
TOOTH_GAPS = (-0.66, -0.42, -0.16, 0.12, 0.42, 0.72)    # shares of half the width; wider on the side that is nearer


def jaw_outline() -> np.ndarray:
    """Where his chin is while his mouth is shut."""
    return joined(curve(JAW, corners=(JAW_CORNER,)), JAW_BEHIND_MOUTH)


def draw_jaw(name: str, smile: bool) -> Layer:
    """His jaw with a mouth, without the cigar."""
    is_round = name in ROUND
    mouth = ROUND[name] if is_round else MOUTH[name]
    layer = Layer()
    _paint_stubble(layer, JAW_SHARE * mouth.drop, smile)
    if name == "closed":
        _paint_closed(layer, mouth, smile)
        return layer
    cigar_dy = rest_of(name, smile).dy
    if is_round:
        opening = _round_opening(name, mouth)
        _paint_round_lips(layer, opening, cigar_dy)
    else:
        opening = _wide_opening(mouth, smile)
        _paint_hanging_lip(layer, opening, smile)
    _paint_inside(layer, name, opening)
    if is_round:
        paint_round_line(layer, opening.outline)
    else:
        _paint_lip_lines(layer, opening, cigar_dy, smile)
    return layer


# ---------------------------------------------------------------- his chin

def _paint_stubble(layer: Layer, sink: float, smile: bool) -> None:
    """His unshaven chin, sunk so far, with all lines that aren't his lips."""
    jaw = sunk_with_jaw(JAW, sink)
    edge = curve(STUBBLE_EDGE_SMILE if smile else STUBBLE_EDGE, corners=STUBBLE_CORNERS)
    inside = mask_of(joined(curve(jaw, corners=(JAW_CORNER,)), STUBBLE_BESIDE_EAR, edge[::-1]))
    layer.fill(inside, STUBBLE)
    shade = joined(curve(sunk_with_jaw(SHADE_EDGE, sink)), sunk_with_jaw(SHADE_BELOW, sink), [(720, 455)])
    layer.area(shade, STUBBLE_SHADE, 0.5, inside)
    layer.line(even_stroke(jaw, JAW_WIDTH), corners=(JAW_CORNER,))
    for point, share, lie, length in BRISTLES:
        _paint_bristle(layer, jaw[point], jaw[point + 1], share, lie, length)
    for x, y in sunk_with_jaw(DOTS, sink):
        layer.area(ellipse(x, y, DOT_RADIUS, DOT_RADIUS), INK)
    layer.lines((sunk_with_jaw(CHIN_CLEFT, sink), CHEEK_OVER_CIGAR, FOLD_SMILE if smile else FOLD))


def _paint_bristle(layer: Layer, start: np.ndarray, end: np.ndarray, share: float, lie: int, length: float) -> None:
    """One short hair on the line of his jaw, between two of its points."""
    root, along = start + (end - start) * share, (end - start) / np.hypot(*(end - start))
    outward = np.array([-along[1], along[0]]) + 0.75 * lie * along
    layer.line([(*root, 5), (*(root + 0.6 * length * outward), 3.4), (*(root + length * outward), 1)])


# ---------------------------------------------------------------- his lips

def _paint_lower_lip(layer: Layer, right_x: float, down: np.ndarray | float, upper_edge: np.ndarray) -> None:
    """The light lower lip. Its left end hides under the cigar.

    right_x: where its right end would be. down: how far each of the points of LIP_EDGE has dropped. upper_edge: the
    line of his mouth above it, from the right.
    """
    lower_edge = np.array(LIP_EDGE, float)
    lower_edge[:, 0] = _stretched_lip_x(right_x)
    lower_edge[:, 1] += down
    end = np.array(upper_edge[0], float)
    line = curve([*lower_edge, between(lower_edge[-1], end, 0.62) + (3.5, 3.5), end])
    layer.area(joined(line, upper_edge, [(436, LINE_Y - 1), (400, 636)]), SKIN)
    stroke = lower_edge[1:8] + (0, 1)
    stroke[0, 1] += 3
    layer.line(np.column_stack([stroke, LIP_WIDTHS]))


def _stretched_lip_x(right_x: float) -> np.ndarray:
    """Where the points of LIP_EDGE are for a lip that ends there."""
    x = np.array(LIP_EDGE, float)[:, 0]
    return LIP_LEFT + (x - LIP_LEFT) * (right_x - LIP_LEFT) / (LIP_RIGHT - LIP_LEFT)


def _paint_closed(layer: Layer, mouth: Mouth, smile: bool) -> None:
    """The line of his shut mouth, and the lip below it."""
    line = CLOSED_LINE_SMILE if smile else CLOSED_LINE
    upper_edge = curve(line)[:, :2]
    upper_edge = upper_edge[upper_edge[:, 0] < (558 if smile else 566)][::-1]
    _paint_lower_lip(layer, mouth.width - 6, -4 if smile else 0, upper_edge)
    layer.line(line)


def _round_opening(name: str, mouth: Mouth) -> Opening:
    """An opening in the middle of his mouth."""
    y = LINE_Y + (mouth.drop - mouth.rise) / 2 + 2
    outline = round_outline(name, ROUND_X, y, mouth.width, (mouth.drop + mouth.rise) / 2)
    return Opening(outline, ROUND_X, mouth.width, LINE_Y, mouth)


def _paint_round_lips(layer: Layer, opening: Opening, cigar_dy: float) -> None:
    """The light lips around a round mouth, and the lines beside it."""
    mouth, half = opening.mouth, opening.half_width
    x, half_height = ROUND_X, opening.height / 2
    middle_y = LINE_Y + (mouth.drop - mouth.rise) / 2 + 2
    low = middle_y + half_height
    lips = [
        (400, 640), (x - half - 24, LINE_Y - 1), (x, LINE_Y - mouth.rise - 3), (x + half + 15, LINE_Y + 2),
        (x + half + 18, middle_y + 5), (x + half * 0.7, low + 14), (x, low + 23), (x - half * 0.8, low + 15),
        (x - half - 26, middle_y + 12),
    ]
    layer.area(curve(lips, closed=True), SKIN, 0.5)
    layer.line([
        (x - half * 0.85, low + 19, 1.8), (x - half * 0.4, low + 24, 6), (x + 2, low + 25.5, 7.5),
        (x + half * 0.45, low + 24, 6), (x + half * 0.9, low + 18.5, 1.8),
    ])
    # his lips stay shut from the cigar to the opening
    cigar, corner = np.array([435, 626.5 + cigar_dy]), np.array([x - half + 1, middle_y - 0.2 * half_height])
    layer.line([(*cigar, 5), (*(between(cigar, corner, 0.5) - (0, 1)), 4.6), (*corner, 4.4)])
    x = x + half + 13           # his cheek is drawn in
    crease = [(x + 3, LINE_Y - 8, 1.5), (x + 10, LINE_Y + 5, 4.5), (x + 9, LINE_Y + 18, 3.5), (x + 3, LINE_Y + 28, 1.5)]
    layer.line(crease, INK + 10)


def _wide_opening(mouth: Mouth, smile: bool) -> Opening:
    """An opening from the cigar to the right corner, which is above the line of his lips when he smiles."""
    corner_y = -12 if smile else 5
    right_x = mouth.width + (SMILE_WIDER if smile else 0)
    share = np.array([0, 0.1, 0.25, 0.42, 0.6, 0.78, 0.92, 1])
    x = CIGAR_X + (right_x - CIGAR_X) * share
    bend = corner_y * share ** 3 + (3 if smile else 0) * np.sin(np.pi * share)
    up = mouth.rise * np.array([0, 0.55, 0.92, 1, 1, 0.8, 0.35, 0])
    down = mouth.drop * np.array([0, 0.5, 0.88, 1, 0.94, 0.7, 0.34, 0])
    upper_edge = curve(np.column_stack([x, LINE_Y + bend - up]))
    lower_edge = curve(np.column_stack([x, LINE_Y + bend + down]))
    outline = joined(upper_edge, lower_edge[::-1])
    middle_x = CIGAR_X + 0.46 * (mouth.width - CIGAR_X)
    return Opening(outline, middle_x, (mouth.width - CIGAR_X) / 2, LINE_Y, mouth, upper_edge, lower_edge)


def _paint_hanging_lip(layer: Layer, opening: Opening, smile: bool) -> None:
    """The lower lip of an open mouth. It gets thinner the further it drops."""
    mouth = opening.mouth
    right_x = mouth.width + (SMILE_WIDER if smile else 0)
    dropped = mouth.drop * np.interp(_stretched_lip_x(right_x), [385, 412, 440, 465, 500, 530, mouth.width],
                                     [0.2, 0.62, 0.92, 1, 0.97, 0.75, 0.1])
    thickness = LIP_THICKNESS - 0.2 * mouth.drop - (4 if smile else 0)
    down = dropped * (thickness - LIP_THICKNESS + mouth.drop) / max(mouth.drop, 1)
    _paint_lower_lip(layer, right_x, down, opening.lower_edge[::-1])


def _paint_inside(layer: Layer, name: str, opening: Opening) -> None:
    """Tongue and teeth in the dark of his mouth."""
    mouth, half = opening.mouth, opening.half_width
    layer.area(opening.outline, INK)
    inside = mask_of(opening.outline)
    if mouth.tongue:
        paint_tongue(layer, opening, inside, TONGUE, 0.58)
    if mouth.teeth:
        paint_teeth(layer, opening, inside, LINE_Y - mouth.rise)
        if mouth.teeth == 1 and name != "fv":       # where the rows of teeth meet
            x = np.linspace(opening.middle_x - half, opening.middle_x + half, 9)
            layer.line(even_stroke(np.column_stack([x, _middle_y(opening, x)]), 2.4), INK + 30, 0.2, inside)
        x = opening.middle_x + np.array(TOOTH_GAPS) * half
        paint_tooth_gaps(layer, opening, inside, list(zip(x, _top_y(opening, x))), -0.4)
    if name in TONGUE_AT_TEETH:
        paint_tongue_at_teeth(layer, opening, inside, name, TONGUE + 16, 0.38)


def _top_y(opening: Opening, x: np.ndarray) -> np.ndarray:
    """How high the opening is at each x."""
    if opening.upper_edge is None:
        return np.full(len(x), LINE_Y - opening.mouth.rise)
    return np.interp(x, *opening.upper_edge.T)


def _middle_y(opening: Opening, x: np.ndarray) -> np.ndarray:
    """The middle between the lips at each x."""
    if opening.upper_edge is None:
        return np.full(len(x), LINE_Y + (opening.mouth.drop - opening.mouth.rise) / 2 + 2)
    return (np.interp(x, *opening.upper_edge.T) + np.interp(x, *opening.lower_edge.T)) / 2


def _paint_lip_lines(layer: Layer, opening: Opening, cigar_dy: float, smile: bool) -> None:
    """The upper lip with the crease at its end, and the lower lip."""
    # the crease, from the corner outwards: how far to the side, how far down, how wide
    crease = [(5.5, -5.5, 3.8), (10.5, -11.5, 2.6), (14, -17, 1)] if smile else [(5, 4, 4), (9, 8.5, 2.8), (12, 13, 1)]
    corner_x, corner_y = opening.upper_edge[-1]
    upper = with_widths(brush_points(opening.upper_edge), [0, 0.12, 0.5, 0.88, 1], [4.8, 5.4, 6, 6, 5])
    layer.line([
        (428, 626.5 + cigar_dy, 5), *upper, *((corner_x + dx, corner_y + dy, width) for dx, dy, width in crease),
    ])
    layer.line(with_widths(brush_points(opening.lower_edge), [0, 0.06, 0.5, 0.94, 1], [2.6, 4.8, 6, 4.8, 2.6]))
