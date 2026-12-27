// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Decides what a face looks like, 12.5 times a second as in a cartoon. While he has a line he does what the face file
// says for each step of it, in time with the voice. Otherwise he waits (waiting_face.h). On top of that come his eyes
// that follow the player (gaze.h), hits (pain.h), his death, what happens to his screen (screen_state.h), and
// everything that moves along with his head (head_movement.h, swinging_parts.h).
//
// It knows nothing of the game: the robots (robots/) say what goes on around him, and LineListener which line he has.
#pragma once

#include "../manners.h"
#include "../pose.h"
#include "../smoke_trail.h"
#include "gaze.h"
#include "head_movement.h"
#include "pain.h"
#include "screen_state.h"
#include "swinging_parts.h"
#include "waiting_face.h"

namespace face
{
struct FaceFile;
struct LineStep;
struct SpokenLine;

// What goes on around him.
struct Situation
{
	Gaze gaze;
	bool isSuspicious = false;  // something has made him so
	bool isDying = false;       // or dead: his eyes shut and his head sinks once he has nothing more to say
};

// What he is allowed to do, by the settings.
struct ActingOptions
{
	bool isLively = true;    // he blinks and looks around while he says nothing
	bool smokes = true;      // if he has something that does
	double damagedSlip = 1;  // how badly the picture of a damaged robot slips all the time; 0 is not at all
};

// All functions are for one thread, and all times are in seconds of the same clock.
class FaceActing
{
public:
	Situation situation;    // to be kept up to date by his robot
	ActingOptions options;

	// How he behaves; the manners have to live as long as this.
	void UseManners(const Manners& manners) { manners_ = &manners; }

	// ---- what he says

	// He says this line, which began at that time.
	void Say(const SpokenLine& line, double start);

	// He is cut off.
	void Hush(double now);

	// He has a line, though its voice may not be there yet.
	bool IsTalking() const { return line_ != nullptr; }

	// ---- what happens to him

	// His picture turns red because he is in a fight, or grey again. atOnce: it was already so when he came into sight.
	void Alert(bool isRed, bool atOnce = false);

	// Whether it is red.
	bool IsAlerted() const { return screen_.IsRed(); }

	// Something hits him. way: to which side his head jerks, -1 or 1.
	void Hit(int way, bool isHard = false);

	// His picture slips. strength: up to 1.
	void Slip(double strength, double seconds);

	// His screen goes on or off. atOnce: it was already so when he came into sight.
	void SwitchScreen(bool on, bool atOnce = false) { screen_.Switch(on, atOnce); }
	bool IsScreenOn() const { return screen_.IsOn(); }

	// Whether that still takes some drawings.
	bool IsScreenSwitching() const { return screen_.IsSwitching(); }

	// ---- the drawings

	// True when it is time for a new drawing; pose says what it shows. To be asked in every frame.
	bool Next(double now, const FaceFile& face, Pose& pose);

private:
	const LineStep* StepOfLine(long long step, double time);
	void Speak(const LineStep& spoken, Expression& expression, Head& head);
	void Wait(double time, Expression& expression);
	void FeelPain(bool speaks, bool wearsHat, Expression& expression);
	void Die(bool speaks, Expression& expression, Head& head);
	void KeepBrowsSteady(Expression& expression) const;
	void MoveAlong(const FaceFile& face, const Head& wantedHead, Pose& pose);

	const Manners* manners_ = &kFriendly;

	const SpokenLine* line_ = nullptr;
	bool isVoiceAwaited_ = false;  // in the first steps of a line the voice may not be there yet
	double start_ = 0;             // of the last line: the drawings are counted from there
	long long lastStep_ = -1;
	double lastTime_ = 0;          // of the last drawing
	bool isDrawn_ = false;         // there has been one
	bool isDueAtOnce_ = false;

	Expression last_;              // as last drawn
	FollowingEyes eyes_;
	WaitingFace waiting_;
	Pain pain_;
	bool isSinking_ = false;       // his head, because he dies
	ScreenState screen_;
	HeadMovement head_;
	SwingingParts swinging_;
	SmokeTrail trail_;
};
}
