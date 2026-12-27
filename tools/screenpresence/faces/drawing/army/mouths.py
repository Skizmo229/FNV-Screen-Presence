# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The table of the soldier's mouths. The jaw draws them (jaw.py), and the cigar moves with them (cigar.py)."""
from __future__ import annotations

from ..uniformed_mouth import Mouth

LINE_Y = 629.0                  # where his lips meet

# the first number is where the right corner of the mouth is; the left one holds the cigar
MOUTH = {
    "closed": Mouth(573, 0, 0),
    "small": Mouth(549, 2, 14, teeth=0.5),
    "teeth": Mouth(560, 3, 15, teeth=1.0),
    "ee": Mouth(571, 5, 20, teeth=1.0),
    "half": Mouth(556, 4, 30, teeth=0.4, tongue=0.5),
    "wide": Mouth(561, 7, 46, teeth=0.31, tongue=0.7),
    "big": Mouth(565, 9, 64, teeth=0.24, tongue=0.8),
    "n": Mouth(552, 3, 15, teeth=0.5, tongue=0.9),
    "l": Mouth(554, 4, 27, teeth=0.34, tongue=1.6),
    "th": Mouth(552, 4, 20, teeth=0.45, tongue=1.3),
    "fv": Mouth(552, 3, 12, teeth=1.0),
}
# here it is half the width
ROUND = {
    "oh": Mouth(41, 5, 46, tongue=0.5),
    "ooh": Mouth(29, 3, 29),
    "w": Mouth(23, 2, 18),
    "r": Mouth(39, 4, 21, teeth=0.5),
    "ch": Mouth(45, 5, 25, teeth=1),
}
