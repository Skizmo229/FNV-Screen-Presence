# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Writes the files that the plugin draws the faces from: ScreenPresence_<Name>.dat. docs/FACE-FILES.md describes them.

    drawings    packs the parts of a drawn face: the first part of its file
    lines       packs how it acts in each of its lines: the rest
    face_file   puts both together; python -m screenpresence.faces.export <who|all> does it
"""
