# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors
"""Mr. House's videos: from the game's dialogue to the recordings a video generator gets, and from its videos to clips.

`python tools/sp.py house` lists the steps in their order; docs/MAKING-VIDEOS.md explains them.

What he says:
    script          every recorded line, who shows it, and what follows it
    unheard         the lines that nothing in the game ever plays
What the generator gets:
    speeches        his recordings, joined to speeches and to pieces of up to a minute
    grouping        pieces put together by hand, by story and mood
    generator       the words of a request, and what is still to be made
    portrait        the grey picture, and the table that puts the colour back
From videos to clips:
    alignment       where a piece's sound is in its video
    cutting         one clip for every line, and what he does after it
    rests           his silence after a line as a loop
    waits           makes such a loop lively: blinks and small movements
    idle            the loop for when nobody talks to him
    still_picture   the picture that belongs to the idle
    square_screens  the same clips for the square screens at Hoover Dam
    leads           how long the game waits before a voice
    small_copies    the copies for the download
What these are made of:
    screens         the screens, their pieces, and the portraits they show
    folders         where everything is in the workspace
    clip_names      how the files in a folder of clips are called
    tables          reading and writing the tables
    video           ffmpeg: reading, writing and measuring videos
    stretches       a part of a video, counted in pictures
    morphing        turns one picture into another
    bending         bends a picture of his eyes until it lies on another one
    eye_masks       which part of the picture belongs to his eyes
    blinks          his own blinks, kept for use in other places
    blink_editor    puts a blink into a video, or takes one out
    eyes            how open his eyes are
    sway            a gentle movement of his head
Checks:
    hands           finds hands in the picture
    stillness       finds waits in which he looks frozen
    way_back        how far he has to move back into the idle after a speech
"""
