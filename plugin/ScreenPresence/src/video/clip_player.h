// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// What Mr. House's screen shows at each moment: which clip, when it changes to the next one, and how. It knows nothing
// about the game, so the test programs can run it without one. screens/dialogue_follower.h tells it what is said, and
// house_screen.h and video_screen.h put its pictures on a screen.
//
// The next clip is opened while the current one plays, so there is no gap. There are three ways from one to the next:
//   - They are one piece of footage: a line and the next one of the same speech, or the rest after it. There is
//     nothing to do, except that the game takes longer between two sentences than he does in the footage: there he is
//     slowed down (sentence_pause.h).
//   - He moves (clip_change.h). Into a line that takes just as long as the game takes before a voice is heard, so that
//     he never stands still and arrives with the first word. Into a rest it takes the longer, the further he has to go.
//   - He jumps, and a short glitch hides it (jump_glitch.h): when he is cut off in the middle of a line, or is
//     interrupted while he waits and would have to go too far in too short a time. Never when he goes on by himself.
// clip_library.h knows which clips there are, and open_clips.h decodes them.
//
// All times given to it come from one clock, which may stand still while the game is paused.
#pragma once

#include "clip_change.h"
#include "clip_library.h"
#include "face_morph.h"
#include "jump_glitch.h"
#include "media_time.h"
#include "open_clips.h"
#include "pixels.h"
#include "player_tuning.h"
#include "sentence_pause.h"

#include <windows.h>

#include <functional>
#include <string>

class ClipPlayer
{
public:
	// What has been shown, for the log and the tests.
	struct Counts
	{
		int shown = 0;     // pictures
		int skipped = 0;   // pictures that came too late
		int glitches = 0;  // jumps that were hidden
	};

	PlayerTuning tuning;
	Counts counts;

	// Called when a line of a speech begins that Play() has started, so that its sound can be played.
	std::function<void(const std::wstring& clip)> onLine;

	// Called when a glitch begins, for its sound; at most every half second.
	std::function<void()> onGlitch;

	// Reads the clips of a folder. What plays goes on.
	void SetFolder(const std::wstring& folder) { library_.Read(folder); }
	const ClipLibrary& Library() const { return library_; }

	// Plays a speech from this line on, without the game: each line after the other. It starts as soon as its first
	// picture is ready; until then the screen carries on.
	void Play(const std::wstring& clip);

	// The game is about to play the voice of this line: he moves into its first picture, and arrives when the voice
	// starts.
	void Cue(const std::wstring& clip, MediaTime now);

	// The voice of this line has started at that time. From here on he moves in step with it.
	void StartLine(const std::wstring& clip, MediaTime start);

	// His voice was cut off in the middle of a line. Whatever comes next, it will be a jump: the glitch begins.
	void BreakOff(MediaTime now);

	// He is silent: he closes his mouth and waits for an answer.
	void Settle(MediaTime now);

	// Nobody talks to him: he waits, alive. False if there is no clip for that.
	bool Idle();

	// Goes back to the still picture.
	void Stop();

	// Keeps what is on the screen as a still picture, and ends the clip behind it.
	void Hold();

	// Drops everything at once. Waits for the threads.
	void Reset();

	// Once per frame: moves on to that time. Returns whether Pixels() has changed.
	bool Tick(MediaTime now);

	// The picture for the screen, and its size.
	const PixelBuffer& Pixels() const;
	UINT Width() const { return width_; }
	UINT Height() const { return height_; }

	// How long the voice of this line is. If the lists don't say so and its clip plays: about how long it must be at
	// least. 0 = not known.
	double VoiceSeconds(const std::wstring& line) const;

	// Whether there is anything to show. If not, the screen is the game's.
	bool Active() const { return clips_.Current() || clips_.Next() || leaving_ || holding_; }

	// True once after a clip couldn't be played.
	bool TakeFailure();

	// For the tests. Whether all threads have done what they can: a test waits for this instead of the clock.
	bool Ready() const;
	// The name of the clip that plays; empty if none does. When it began, or its voice; negative while it waits for
	// that.
	std::wstring Current() const { return clips_.Current() ? clips_.Current()->name : std::wstring(); }
	MediaTime CurrentStart() const { return clips_.Current() ? clips_.Current()->start : 0; }
	// Whether he is on his way into the clip, and how much of it is seen, 0 to 1.
	bool Changing() const { return change_.Pending(); }
	FaceMorph::Seen Seen() const { return change_.Seen(); }
	// Whether a glitch is going on, and which kind the last one was.
	bool Glitching() const { return glitch_.Running(); }
	TornPicture::Kind GlitchKind() const { return glitch_.Kind(); }

private:
	// How a line follows on what plays now.
	struct Context
	{
		bool hasSpoken = false;   // a line of his plays, or has just ended
		bool cutOff = false;      // and its voice was cut off
		bool sameSpeech = false;  // and the new line is the next one of the same speech
	};

	// The steps of a frame.
	void SkipStandstill(MediaTime now);
	void DropUnplayable();
	void WeighJump(MediaTime now);
	void ChooseClip(MediaTime now, bool nextReady);
	void EndLine(const OpenClip& line, MediaTime now, bool nextReady);
	bool TakePicture(MediaTime now);

	OpenClip& Open(const std::wstring& name, ClipKind kind, int blendMs);
	void OpenFollowing(const std::wstring& line);
	void ShowNext(MediaTime start);
	void ReturnToStill();
	void PlanPause(MediaTime start);
	void GoOnAfterPause(OpenClip& next, MediaTime voiceAt, MediaTime now);

	Context ContextOf(const std::wstring& line, MediaTime now) const;
	MediaTime WhenToSetOff(const Arrival& arrival, bool hasSpoken, MediaTime now) const;
	bool HasWordsLeft(const OpenClip& line, MediaTime now, double toleranceSeconds) const;
	MediaTime DelayOf(const OpenClip& clip) const;

	void JumpToNext(MediaTime now);
	void BeginGlitch(MediaTime now);
	void StopWeighing();

	ClipLibrary library_;
	OpenClips clips_;
	ClipChange change_{tuning};
	JumpGlitch glitch_{tuning, onGlitch};

	SentencePause pause_;  // what he does until the next sentence, if this one is followed by one

	// How far it would be into the next clip, to find out whether that is a jump.
	FaceMorph distance_;
	bool weighing_ = false;   // that isn't decided yet
	bool measuring_ = false;  // distance_ is at work

	PixelBuffer shown_;   // on the screen, without a glitch
	PixelBuffer newest_;  // the newest picture of the current clip
	UINT width_ = 0;
	UINT height_ = 0;

	bool followsGame_ = false;  // the game plays the voices and decides when lines start
	bool failed_ = false;
	bool leaving_ = false;      // on the way back to the still picture
	bool holding_ = false;      // no clip plays, but the last picture stays
	MediaTime lastTick_ = 0;
};
