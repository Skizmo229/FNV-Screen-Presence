# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Marilyn, with the big curl over one eye.

The game has her pictures, but it never switches her on; other mods do. Her picture is only 256x256, so every line is
drawn anew on top of it. She is the same on both sides, apart from the curl: most parts are drawn once, for the left
side, and turned over at the line in her middle (sides.py). The two ends of her hair, the curl and her earrings are parts
by themselves, so that the plugin can swing them.

    face        all of it together
    tones       how bright her skin, hair, lips ... are
    sides       from one side of her to the other
    hair        the hair behind her face, its two ends, and its edge over her forehead
    curl        the big curl
    skin        her face without eyes, brows and mouth, and its outline
    jewellery   her earrings
    eyes, brows
    mouth       her lips, and the mouths that go from one corner to the other
    round_mouth the ones for "oh", "ooh", "w", "r" and "ch"
"""
