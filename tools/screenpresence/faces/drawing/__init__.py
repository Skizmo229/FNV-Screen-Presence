# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Draws the parts of every face.

What all faces share:

    shapes           lines and outlines as lists of points
    layer            what is painted on: tone and cover of every point, layers on top of each other
    game_picture     reads the game's own picture of a face
    wall             the wall behind a face, also where the game's picture hides it, and the grain of the paper
    drawn_face       what every face can do, and the rules that all drawings keep to
    common_face      the same for the faces whose files are of the common kind
    uniformed_mouth  what the mouths of the police robot and of the soldier have in common
    smoke            the smoke of cigarette and cigar, for previews
    all_faces        the table of the faces

The faces, each a package that is split by what is drawn: victor, jane, police, army, yes_man, muggy, broken.

screenpresence.faces.preview shows them, screenpresence.faces.export packs them for the plugin.
"""
