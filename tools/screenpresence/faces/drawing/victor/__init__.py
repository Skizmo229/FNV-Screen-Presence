# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Victor, the cowboy with the cigarette.

The outlines of hat, hair, ear, face and neckerchief are traced from his picture. The game's own is too small for that
(256x256), so the workspace has the same picture enlarged to 1024x1024. Eyes, brows, mouths and cigarette are drawn anew
in the same style, so that they can move.

    face            all of it together
    tones           how bright his skin, hat, teeth ... are
    tracing         finds the ink lines of the game's picture and takes the wobble out of them
    outlines        those lines, without what is drawn anew, and with a few that replace it
    wall            what is behind him
    neckerchief     the neckerchief, and the neck behind it
    head            hat and face without eyes, brows and mouth
    eyes, brows
    lips            what the mouths have in common: the line of his smile, how his jaw drops
    mouth           the mouths that lie on that line
    round_mouth     the ones for "oh", "ooh", "w", "r" and "ch"
    cigarette       the cigarette, how each mouth holds it, and the lip in front of it
"""
