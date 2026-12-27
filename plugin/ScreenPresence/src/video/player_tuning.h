// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// How long the changes from one video to the next take, and when a glitch has to hide one. All of it was tried out with
// the videos of Mr. House. ClipPlayer::tuning holds the values; the settings of the mod change a few (playback.cpp).
#pragma once

struct PlayerTuning
{
	// Into a line. He has to be all there with the voice.
	int lineBlendMs = 220;    // he moves at least this long into its first pose
	int speechBlendMs = 220;  // the same for a speech that is played by key; short, because he starts talking at once
	int leadMs = 600;         // when he has been waiting, he sets off this long before the voice
	int arrivalMs = 80;       // and arrives this long after it has started

	// After a line.
	int holdMs = 700;         // so long he waits for the voice of the next line, before he rests
	int restMs = 6000;        // a rest of a line's own is short: after this long he goes on with the idle
	int stillBlendMs = 500;   // back into the still picture

	// How he comes to rest. The further he has to go, the longer he takes: a small movement may be quick, but a big one
	// looks natural only if it takes its time. Up to calmFromPixels it is restBlendMs. A way of 17 pixels, which is the
	// usual one at the end of a line, takes 1.3 s, 43 pixels 2.9 s, and 147, the most there is, 4.7 s.
	int restBlendMs = 450;
	bool slowRest = true;     // false: he comes to rest as quickly as he moves into a line; for comparing the two
	double calmFromPixels = 8;
	double calmReachPixels = 45;  // the larger, the later calmMoreMs is reached
	int calmMoreMs = 4500;        // so much longer the longest way takes
	double calmHesitation = 0.5;  // at first he hesitates; 0 = he doesn't,
	double calmEvenShare = 0.2;   // but he goes this part of the way evenly from the start, or he would look frozen
	int cutOffMs = 1300;      // cut off in the middle of a word he takes at most this long: his mouth closes at once,
	                          // and with a slower head that would look odd

	// A jump is hidden behind a glitch.
	static constexpr double kUsualJumpSpeed = 45;
	bool hideJumps = true;
	double jumpSpeed = kUsualJumpSpeed;  // a jump: he would have to move this many pixels a second. With 45, that is
	                                     // about half of the times when he is interrupted while he waits
	int glitchRiseMs = 90;    // so long the glitch grows before the cut,
	int glitchFallMs = 280;   // and so long, at least, it calms down after it
	int cutLeadMs = 250;      // the cut comes this long before the voice

	int videoDelayMs = 0;     // a line is shown this much later than its voice is heard
};
