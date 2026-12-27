# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Which sounds a mouth can be seen with. A sound has more than one: how it looks depends on the sounds around it."""
from __future__ import annotations

import numpy as np

from .lexicon import SILENCE, all_sounds
from .sound_levels import MOMENTS_PER_STEP

OPEN = "AA AE AH AY AW EH AO EY OW HH L K G R NG"
SOUNDS_OF_MOUTH = {
    "closed": f"P B M {SILENCE}",
    "teeth": "T D S Z N K G IH IY EH NG HH Y L CH JH SH ZH TH DH EY",
    "ee": "IY IH EY EH Y S Z T D N K G NG AY OY AE HH L",
    "ch": "CH JH SH ZH R ER S Z T D UW UH Y",
    "n": "N T D L NG S Z K G IH AH DH EH HH IY TH",
    "small": "IH AH EH K G NG HH N T D L R ER UH S Z IY TH DH Y EY",
    "half": "AH EH AE AA AY AW EY AO OW HH L IH ER K G N R UH NG",
    "wide": OPEN,
    "big": OPEN,
    "oh": "AO OW OY AA UH UW W AH L AW R ER HH",
    "ooh": "UW UH OW W AW R ER OY AO L Y CH SH JH ZH",
    "w": "W UW OW UH R AW AO",
    "r": "R ER W UW UH AO OW CH SH JH ZH AH L",
    "fv": "F V",
    "l": "L N T D AH EH IH DH TH AE AO HH",
    "th": "TH DH T D N L S Z AH IH",
}


def places_of(sounds: str) -> list[int]:
    """These sounds as places in all_sounds()."""
    names = all_sounds()
    return [names.index(sound) for sound in sounds.split() if sound in names]


def during(probability: np.ndarray, step: int, margin: int = 0) -> np.ndarray:
    """The moments of a drawing, and `margin` moments more to each side: [moment, sound]."""
    first = step * MOMENTS_PER_STEP
    return probability[max(0, first - margin):first + MOMENTS_PER_STEP + margin]


def fit_of(mouth: str, probability: np.ndarray, step: int) -> float:
    """How likely it is that a sound of this mouth is spoken while the drawing is seen, from 0 to 1."""
    return float(during(probability, step).mean(0)[places_of(SOUNDS_OF_MOUTH[mouth])].sum())
