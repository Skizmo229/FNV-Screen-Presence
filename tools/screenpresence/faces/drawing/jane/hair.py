# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Jane's hair: most of it is behind her face, the roll over her forehead and a few single hairs are in front of it."""
from __future__ import annotations

import numpy as np

from ..layer import Layer, mask_of
from ..shapes import ellipse, smooth_outline, with_widths
from .skin import JAW_LINE
from .tones import HAIR, HAIR_RIM, HAIR_STRAND, INK

# its outline, in pieces that meet in corners: from the top of her forehead around to the right
TOP = [
    (318, 290), (328, 281), (337, 263), (351, 244), (369, 226), (391, 209), (415, 198), (441, 191), (470, 187.5),
    (500, 187.5), (530, 190.5), (560, 197.5), (590, 208), (615, 222), (636, 240), (651, 259), (661, 278), (667, 296),
    (669, 306),
]
RIGHT_UPPER = [
    (669, 304), (684, 304), (701, 311), (716, 324), (728, 344), (736, 367), (739, 392), (738, 420), (742, 450),
    (757, 480), (776, 505), (787, 527), (790, 548), (786, 572), (778, 594),
]
RIGHT_LOWER = [
    (778, 594), (781, 620), (781, 648), (776, 674), (765, 697), (747, 717), (724, 731), (698, 739), (669, 742),
    (641, 740), (616, 732), (595, 719), (578, 703), (563, 686),
]
LEFT_LOWER = [
    (413, 692), (403, 704), (389, 717), (369, 730), (344, 739), (316, 742), (289, 740), (265, 733), (244, 722),
    (227, 708), (214, 691), (207, 671), (204, 650), (206, 634),
]
LEFT_MIDDLE = [
    (206, 634), (194, 624), (184, 607), (178, 588), (173, 568), (168, 547), (167, 524), (171, 501), (180, 479),
    (190, 460), (201, 444), (212, 429),
]
LEFT_UPPER = [
    (212, 429), (203, 418), (195, 400), (191, 378), (192, 352), (198, 329), (208, 309), (222, 292), (240, 280),
    (262, 273), (285, 271), (302, 273), (311, 281), (318, 290),
]
OUTLINE = (TOP, RIGHT_UPPER, RIGHT_LOWER, LEFT_LOWER, LEFT_MIDDLE, LEFT_UPPER)

# the light strands, as brush lines
STRANDS = [
    [(380, 255, 1), (392, 240, 3.5), (408, 225, 5), (426, 212, 5), (446, 202, 4.5), (468, 196, 3.5), (492, 193.5, 1)],
    [(421, 306, 1), (421, 290, 5), (424.5, 275, 6.5), (433, 262, 6), (445, 252, 4.5), (459, 246, 1)],
    [
        (447, 287, 1), (458, 275, 3.5), (472, 266, 4.5), (490, 259.5, 5), (510, 255.5, 5.5), (530, 255.5, 6),
        (549, 260.5, 7), (563, 271, 8), (571.5, 287, 8), (574.5, 303, 6), (573, 321, 1),
    ],
    [
        (401, 289, 1), (396.5, 303, 5.5), (397.5, 318, 6), (404, 335, 5), (412.5, 351, 4), (419, 368, 2.5),
        (420.5, 384, 1),
    ],
    [(287, 276, 1), (273, 284, 4), (264, 298, 5.5), (262.5, 311, 5), (268, 323, 1)],
    [
        (212, 429, 5), (225, 440, 5.5), (240, 456, 6), (250.5, 475, 7), (256.5, 495, 7.5), (257, 512, 6.5),
        (253, 525, 4.5), (245, 536, 1),
    ],
    [(177, 572, 4), (189, 587, 5), (205, 597, 4.5), (231, 602.5, 1)],
    [(645.5, 296, 1), (650.5, 310, 5.5), (648.5, 325, 6), (641.5, 338, 4.5), (631, 351, 1)],
    [(669, 304, 5), (667.5, 318, 5), (662, 328, 3.5), (654, 338, 1)],
    [(779, 595, 6), (766, 606, 5), (749, 620, 1)],
    [(206, 634, 5), (218, 634.5, 4), (233, 631, 1)],
]
# a few more that only a larger picture than the game's has room for
FINE_STRANDS = [
    [(300, 640, 1), (290, 664, 3.5), (292, 690, 4), (306, 712, 3), (326, 724, 1)],
    [(238, 652, 1), (238, 672, 3), (248, 694, 3), (264, 710, 1)],
    [(716, 640, 1), (724, 664, 3.5), (718, 690, 4), (702, 710, 3), (682, 722, 1)],
    [(760, 640, 1), (759, 660, 3), (750, 682, 3), (736, 698, 1)],
    [(700, 336, 1), (713, 354, 3.5), (719, 376, 4), (717, 398, 1)],
    [(222, 332, 1), (215, 354, 3.5), (216, 378, 3.5), (224, 398, 1)],
    [(590, 232, 1), (612, 246, 3.5), (628, 264, 3.5), (637, 282, 1)],
]

# a soft sheen on it: ellipses with their middle and their radii
SHEEN = [
    (520, 236, 120, 34), (228, 330, 26, 40), (300, 360, 70, 50), (700, 350, 24, 34), (205, 520, 20, 50),
    (735, 660, 34, 40), (262, 670, 40, 36),
]
# the roll over her forehead: its lower edge, and where it meets her skin
ROLL = [
    (262, 389, 1), (266, 408, 4.5), (275, 425, 6.5), (288, 440, 7.5), (305, 450.5, 8), (325, 454.5, 8),
    (345, 454.5, 7.5), (364, 452.5, 7), (381, 447, 6.5), (396, 438, 5.5), (408, 425, 4.5), (416, 409, 3.5),
    (421, 392, 2.5), (424, 376, 1),
]
UNDER_ROLL = [(366, 385), (434, 385), (434, 462), (366, 462)]
# single hairs at her forehead, instead of the jagged edge of the original
SINGLE_HAIRS = [
    [(541, 303, 7), (556, 322, 5), (571, 337, 1)],
    [(560, 312, 7), (577, 330, 5), (592, 346, 1)],
    [(580, 322, 7), (598, 340, 5), (611, 358, 1)],
    [(600, 334, 7), (616, 354, 5), (625, 374, 1)],
]


def draw_hair() -> Layer:
    """The hair behind her face."""
    outline = smooth_outline(*OUTLINE)
    inside = mask_of(outline)
    hair = Layer().area(outline, HAIR)
    for x, y, radius_x, radius_y in SHEEN:
        hair.area(ellipse(x, y, radius_x, radius_y), HAIR + 8, 16, inside)
    for piece in OUTLINE:
        hair.line(with_widths(piece, [0, 0.08, 0.92, 1], [3.5, 5.5, 5.5, 3.5]), HAIR_RIM, 0.4, inside)
    return hair.lines(STRANDS + FINE_STRANDS, HAIR_STRAND, 0.3, inside)


def draw_front_hair(hair: Layer, skin: np.ndarray) -> Layer:
    """What lies over her face, eyes and brows: the roll, single hairs, and the line of her jaw.

    hair: the hair behind her face. skin: a mask of her face.
    """
    front = hair.only(mask_of(UNDER_ROLL) * (1 - skin))     # a raised brow goes under the roll
    front.line(JAW_LINE, INK)
    front.line(ROLL, HAIR_RIM, 0.3)
    return front.lines(SINGLE_HAIRS, HAIR)
