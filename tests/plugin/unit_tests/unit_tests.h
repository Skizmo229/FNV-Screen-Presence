// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The tests of single parts of the plugin: one function, in a file of its own, for each part. To add one, write such a
// file, declare its function here, and call it in unit_tests.cpp.
#pragma once

void TestShuffleBag();    // util/shuffle_bag.h
void TestConfig();        // settings/config.h
void TestClipLibrary();   // video/clip_library.h
void TestSentencePause();  // video/sentence_pause.h
void TestHeadMovement();  // video/face_movement.h
void TestPictureView();   // glass/picture_view.h
void TestCracks();        // glass/cracks.h
void TestScreenColoursOfGreys();  // faces/drawing/screen_colours.h
