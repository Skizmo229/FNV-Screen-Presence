# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Muggy's cup, which is his head, and his nose. The cup leans to the right, and its mouth is seen from above."""
from __future__ import annotations

from typing import NamedTuple

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import curve, ellipse, joined, with_widths
from .tones import COFFEE, COFFEE_SHINE, CUP, CUP_EDGE_SHADE, CUP_SHADE, INK


class _Rim(NamedTuple):
    """An edge of the cup's mouth: an ellipse, and the width of its line."""

    x: float
    y: float
    radius_x: float
    radius_y: float
    turn_deg: float
    line_width: float

    def outline(self, larger: float = 0) -> np.ndarray:
        """Its outline, or one that is larger on all sides."""
        return ellipse(self.x, self.y, self.radius_x + larger, self.radius_y + larger, self.turn_deg)


OUTER_RIM = _Rim(558.5, 354.5, 282.5, 84.5, 18.2, line_width=7.5)
INNER_RIM = _Rim(554, 354.5, 265, 61.5, 19.4, line_width=6)
RIM_SHADE = [       # inside the cup, on the side away from the light: its upper edge, and the curve below it
    [(290, 200), (900, 200), (900, 470)],
    [(800, 470), (740, 408), (660, 366), (560, 330), (460, 306), (370, 300), (300, 310)],
]

BODY = [
    (288, 268), (281, 300), (274, 340), (268, 390), (264, 454), (265.5, 529), (271.5, 594), (281.5, 649), (296.5, 696),
    (319, 724), (359, 754), (414, 784), (464, 798), (514, 801.5), (544, 796.5), (569, 779), (624, 739), (674, 691.5),
    (719, 634), (759, 569), (789, 514), (811.5, 474), (826, 436),
]
UNDER_RIM = [(826, 436), (700, 440), (500, 400), (330, 300), (288, 268)]
LEFT_STRIP = [
    (312, 300), (303, 340), (296.5, 384), (292.5, 454), (296.5, 529), (304, 594), (316.5, 659), (329, 699), (359, 729),
    (414, 766.5),
]
LEFT_OF_STRIP = [(470, 760), (480, 830), (220, 830), (220, 250), (290, 250)]
# where the light on the cup ends: from the rim down to the bottom
LIGHT_EDGE = [
    (694, 470), (674, 499), (645, 546), (614, 586.5), (569, 634), (531, 674), (490, 709), (454, 741.5), (414, 766.5),
]
RIGHT_OF_LIGHT = [(430, 830), (900, 830), (900, 420)]
SOFT_LINE_WIDTH = 2.4

COFFEE_LINE = [
    (340, 326), (359, 325), (400, 322), (464, 324), (514, 334), (564, 349), (604, 362), (644, 374), (704, 401.5),
    (754, 431.5), (780, 456),
]
BELOW_COFFEE_LINE = [(820, 560), (300, 560), (300, 326)]
SHINE = [(470, 338), (540, 352), (620, 380), (700, 414), (690, 422), (600, 396), (520, 370), (462, 350)]

# the handle: its outer edge, the edge between its broad and its inner side, and the hole
HANDLE = [
    (290, 296), (264, 282.5), (239, 281.5), (209, 294), (184, 324), (166.5, 364), (159, 414), (161.5, 464),
    (171.5, 509), (191.5, 549), (219, 574), (244, 581.5), (272, 582),
]
HANDLE_FOLD = [
    (278, 330), (264, 321), (246.5, 318), (219, 326.5), (194, 354), (176.5, 394), (171.5, 429), (181.5, 474),
    (199, 514), (224, 544), (268, 560),
]
HANDLE_HOLE = [
    (274, 330), (246.5, 331.5), (226.5, 354), (211.5, 389), (208, 424), (214, 464), (229, 504), (246.5, 534),
    (268, 545),
]
HANDLE_SHADE = [
    (168, 440), (176, 500), (196, 543), (222, 566), (246, 574), (276, 574), (276, 556), (240, 556), (210, 540),
    (190, 506), (178, 462),
]

NOSE = [
    (567, 602, 2), (583, 597.5, 5.5), (600, 596.5, 6.5), (614, 602.5, 7), (619.5, 614, 7), (614, 626.5, 7),
    (600, 631.5, 6.5), (583, 631.5, 5.5), (567, 629, 2),
]


def draw_cup() -> Layer:
    """The cup with its handle and the coffee in it."""
    layer = Layer()
    _paint_handle(layer)
    _paint_body(layer)
    _paint_mouth_of_cup(layer)
    return layer


def _paint_handle(layer: Layer) -> None:
    """The handle, with the hole in it."""
    outline = curve(HANDLE)
    layer.area(outline, CUP)
    layer.area(curve(HANDLE_SHADE, closed=True), CUP_EDGE_SHADE, 0.8, mask_of(outline))
    layer.area(curve(HANDLE_FOLD), CUP_EDGE_SHADE - 26)
    layer.cut(mask_of(curve(HANDLE_HOLE)))      # the wall is seen through it
    for line, width in ((HANDLE, 7.5), (HANDLE_FOLD, 6), (HANDLE_HOLE, 7)):
        widths = [width - 2, width - 0.5, width + 1, width - 0.5, width - 2]
        layer.line(with_widths(line, [0, 0.15, 0.5, 0.85, 1], widths), INK)


def _paint_body(layer: Layer) -> None:
    """The outside of the cup, with the shade on both sides."""
    body = curve(BODY)
    cup = np.maximum(mask_of(body), mask_of(OUTER_RIM.outline()))
    layer.fill(cup, CUP)
    inside = mask_of(joined(body, UNDER_RIM)) * cup
    layer.area(joined(curve(LEFT_STRIP), LEFT_OF_STRIP), CUP_EDGE_SHADE, 0.5, inside)
    layer.area(joined(curve(LIGHT_EDGE), RIGHT_OF_LIGHT), CUP_SHADE, 0.5, inside)
    for line, tone in ((LEFT_STRIP, CUP_EDGE_SHADE - 34), (LIGHT_EDGE, CUP_SHADE - 40)):
        layer.line([(x, y, SOFT_LINE_WIDTH) for x, y in line], tone, 0.5, inside)
    layer.line(with_widths(BODY, [0, 0.2, 0.5, 0.8, 1], [6, 7, 9, 8, 6.5]), INK)


def _paint_mouth_of_cup(layer: Layer) -> None:
    """The rim, the inside at the back, and the coffee."""
    layer.fill(mask_of(OUTER_RIM.outline()), CUP)
    inside = mask_of(INNER_RIM.outline())
    layer.fill(inside, CUP - 10)
    upper, lower = RIM_SHADE
    layer.area(joined(upper, curve(lower)), CUP_EDGE_SHADE + 28, 7, inside)
    coffee = mask_of(joined(curve(COFFEE_LINE), BELOW_COFFEE_LINE)) * inside
    layer.fill(coffee, COFFEE)
    layer.area(curve(SHINE, closed=True), COFFEE_SHINE, 5, coffee)
    layer.line(with_widths(COFFEE_LINE, [0, 0.1, 0.9, 1], [4, 6, 6, 4]), INK, 0, inside)
    for rim in (INNER_RIM, OUTER_RIM):
        half = rim.line_width / 2
        layer.fill(np.maximum(mask_of(rim.outline(half)) - mask_of(rim.outline(-half)), 0), INK)


def draw_nose() -> Layer:
    """His nose."""
    return Layer().area(curve(NOSE), CUP).line(NOSE, INK)
