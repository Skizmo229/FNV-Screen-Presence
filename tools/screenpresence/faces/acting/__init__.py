# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""How a face acts: for every line of dialogue, which mouth, eyes, brows and head position are seen when.

    vocabulary   the mouths, eyes, moods and gestures there are, and the step that names one of each
    character    what the acting needs to know about a face; screenpresence.faces.characters has one for each
    lines        a face's lines, read from the game's archives
    lip_file     the game's own lip files: blinks, brows and head movements
    loudness     how loud a recording is in every step, and where it pauses
    script       what was written and found out about the lines: moods, words, sounds, corrections
    word_times   when each word of the script starts
    directions   which mood and which gesture starts when
    plan         the mood in every step, and where the gestures are
    mouths       the mouth in every step, from the sounds
    blinks       when the eyes shut
    performance  puts it all together: the steps of a line
    noises       the same for a robot that has noises instead of words
    approval     whether a line still acts as it did when it was judged good
    runs         rows of steps that have something in common
    check        a program that compares the moods with the script and counts what is used

The recordings themselves, and the timing of their sounds, come from screenpresence.lips.
"""
