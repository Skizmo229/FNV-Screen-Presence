# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""The tools that make Screen Presence: its faces, Mr. House's videos, the settings menu and the packages.

    cli             the command line, python tools/sp.py; each command belongs to one of the parts below
    config          where the game, the workspace and the build folders are
    ffmpeg          starts ffmpeg
    json_files      reads and writes the files with one entry for each line
    plugin_build    compiles the plugin and its test programs
    fnv             readers for the game's files: plugins, archives, models, dialogue
    faces           draws and animates the Securitrons' faces and writes the files the plugin reads
    lips            finds out which sound is spoken when
    house           turns generated videos into Mr. House's clips
    packaging       the settings menu, the downloads, installing for a test
    testing         runs the tests that need no game
    review          pages on which every line can be watched and judged
    filming         films the mod in the running game
"""
