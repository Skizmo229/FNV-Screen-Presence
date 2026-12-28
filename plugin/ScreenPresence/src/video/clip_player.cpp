// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See clip_player.h.
#include "clip_player.h"

#include "../util/log.h"

#include <algorithm>
#include <utility>

namespace
{
	// A frame that takes longer than this: the game stood still.
	constexpr MediaTime kStandstill = FromMilliseconds(500);

	// Up to this long after its end, a clip counts as having gone over into the next one without a gap.
	constexpr MediaTime kSeamless = FromMilliseconds(100);

	// A line that ends at most this long before its voice does counts as finished, not as cut off. Before a rest that
	// is taken more exactly.
	constexpr double kNearlyFinishedSeconds = 0.3;
	constexpr double kNearlyFinishedBeforeRestSeconds = 0.1;

	// A clip goes on for at most this long after its voice. (Those from Hoover Dam: 0.2 to 0.75 s.)
	constexpr double kClipGoesOnSeconds = 0.75;

	// A voice that starts this much before its time is worth hurrying for.
	constexpr MediaTime kMuchSooner = FromMilliseconds(40);

	// If the next line begins with his eyes shut, the last one plays on for this long before he sets off, and closes his
	// mouth itself.
	constexpr MediaTime kMouthCloses = FromMilliseconds(130);

	// Usually a cut comes PlayerTuning::cutLeadMs before the voice. If the line begins with his eyes shut, he isn't to
	// be seen like that for long; and if a line was cut off, the glitch has begun already and shouldn't last much
	// longer.
	constexpr int kCutLeadEyesShutMs = 100;
	constexpr int kCutLeadAfterLineMs = 350;

	// So long a glitch that has begun waits for the voice, at most, before the cut comes.
	constexpr MediaTime kLongestGlitchBeforeCut = FromMilliseconds(450);

	// So far into a line it is looked how fast he moves at its beginning.
	constexpr MediaTime kLookAhead = FromMilliseconds(120);

	constexpr double kShortestWaySeconds = 0.05;  // so that no speed is infinite
}

void ClipPlayer::Play(const std::wstring& clip)
{
	failed_ = false;
	followsGame_ = false;
	Open(clip, ClipKind::kLine, tuning.speechBlendMs).wanted = true;
}

void ClipPlayer::Cue(const std::wstring& clip, MediaTime now)
{
	failed_ = false;
	followsGame_ = true;
	const Context context = ContextOf(clip, now);
	OpenClip* next = clips_.Next();
	if (!next || !next->IsLine() || next->name != clip)
		next = &Open(clip, ClipKind::kLine, tuning.lineBlendMs);

	// His head moves all the time until the voice starts. What he looks like changes with it; but his mouth closes soon
	// after the last word, and if the line begins with a blink, his eyes don't shut before the voice.
	const bool eyesShut = library_.BeginsWithShutEyes(clip);
	const int leadMs = library_.LeadMs(clip);
	Arrival& arrival = next->arrival;
	arrival.blendMs = tuning.lineBlendMs;
	arrival.voiceAt = leadMs ? now + FromMilliseconds(leadMs) : 0;
	arrival.look = context.hasSpoken ? Arrival::Look::kSoon : Arrival::Look::kWithMovement;
	arrival.eyesWait = eyesShut && !context.cutOff;

	// If it isn't known when the voice starts, that first picture is held until then. With shut eyes he would look
	// asleep: he stays as he is. Not within a speech, where that picture is just what follows.
	next->waitsForVoice = eyesShut && !arrival.voiceAt && !context.sameSpeech;
	next->wanted = !next->waitsForVoice;
	next->notBefore = WhenToSetOff(arrival, context.hasSpoken, now);
	next->start = OpenClip::kHeld;

	StopWeighing();
	if (context.sameSpeech && context.hasSpoken && !context.cutOff && arrival.voiceAt && pause_.Planned())
	{
		GoOnAfterPause(*next, arrival.voiceAt, now);
		return;
	}
	if (!tuning.hideJumps || !clips_.Current())
		return;
	if (context.cutOff || glitch_.AwaitsCut())
		JumpToNext(now);
	else  // he was waiting: is there time enough for the way? When he goes on talking by himself, he always moves.
		weighing_ = !context.hasSpoken;
}

// The next line is the same piece of footage: the clip goes on to its end by the time when that voice starts.
void ClipPlayer::GoOnAfterPause(OpenClip& next, MediaTime voiceAt, MediaTime now)
{
	pause_.Announce(now, voiceAt);
	next.arrival = Arrival();
	next.arrival.voiceAt = voiceAt;
	next.waitsForVoice = false;
	next.wanted = true;
	next.notBefore = voiceAt;
}

ClipPlayer::Context ClipPlayer::ContextOf(const std::wstring& line, MediaTime now) const
{
	Context context;
	const OpenClip* const current = clips_.Current();
	if (!current || current->Loops())
		return context;
	context.sameSpeech = library_.LineAfter(current->name) == line;
	context.hasSpoken = !current->Held();
	context.cutOff = context.hasSpoken && HasWordsLeft(*current, now, kNearlyFinishedSeconds);
	return context;
}

// 0 = at once.
MediaTime ClipPlayer::WhenToSetOff(const Arrival& arrival, bool hasSpoken, MediaTime now) const
{
	if (!arrival.voiceAt)
		return 0;
	if (!hasSpoken)
		return arrival.voiceAt - FromMilliseconds(tuning.leadMs);
	return arrival.eyesWait ? now + kMouthCloses : 0;
}

void ClipPlayer::StartLine(const std::wstring& clip, MediaTime start)
{
	OpenClip* const current = clips_.Current();
	if (current && current->Held() && current->name == clip)
	{
		current->start = start;
		PlanPause(start);
		change_.ClipMoves(start);
		Arrival& arrival = current->arrival;
		if (arrival.voiceAt && start < arrival.voiceAt - kMuchSooner && change_.OnTheWay())
			change_.Hurry(start, arrival);
		else if (arrival.voiceAt)
			arrival.voiceAt = start;
		return;
	}
	const OpenClip* const cued = clips_.Next();
	if (!cued || cued->name != clip || !(cued->wanted || cued->waitsForVoice))
		Cue(clip, start);
	OpenClip& next = *clips_.Next();
	if (next.arrival.voiceAt)
		next.arrival.HurryTo(start);
	if (pause_.Planned() && !next.arrival.blendMs && !next.cut && !pause_.NearlyOver(start))
		next.arrival.blendMs = tuning.lineBlendMs;  // the voice is much too soon: he has to move there after all
	next.notBefore = 0;
	next.wanted = true;
	next.start = start;
}

void ClipPlayer::BreakOff(MediaTime now)
{
	const OpenClip* const current = clips_.Current();
	if (tuning.hideJumps && current && current->IsLine())
		BeginGlitch(now);
}

void ClipPlayer::Settle(MediaTime now)
{
	const OpenClip* const current = clips_.Current();
	if (current && current->Loops())
	{
		clips_.CloseNext();
		return;
	}
	const std::wstring rest = library_.RestAfterSpeech(current ? current->name : std::wstring());
	const OpenClip* const coming = clips_.Next();
	if (rest.empty() || (coming && coming->wanted && coming->name == rest))
		return;
	const bool cutOff = current && !current->Held() && HasWordsLeft(*current, now, kNearlyFinishedBeforeRestSeconds);
	OpenClip& next = Open(rest, ClipKind::kLoop, tuning.restBlendMs);
	next.wanted = true;
	if (tuning.hideJumps && (cutOff || glitch_.AwaitsCut()))
	{
		JumpToNext(now);
		return;
	}
	next.arrival.calm = true;
	if (cutOff)  // in the middle of a word: his mouth closes at once, only his head takes its time
		next.arrival.look = Arrival::Look::kSoon;
}

bool ClipPlayer::Idle()
{
	if (!library_.Has(ClipLibrary::kIdle))
		return false;
	const OpenClip* const current = clips_.Current();
	const OpenClip* const coming = clips_.Next();
	if ((current && current->name == ClipLibrary::kIdle) ||
	    (coming && coming->wanted && coming->name == ClipLibrary::kIdle))
		return true;
	OpenClip& next = Open(ClipLibrary::kIdle, ClipKind::kLoop, tuning.restBlendMs);
	next.arrival.calm = true;
	next.wanted = true;
	return true;
}

void ClipPlayer::Stop()
{
	clips_.CloseNext();
	if ((clips_.Current() || holding_) && !leaving_)
		ReturnToStill();
}

void ClipPlayer::ReturnToStill()
{
	clips_.CloseCurrent();
	pause_.Clear();
	holding_ = false;
	Log("player: back to the still picture");
	const StillPicture& still = library_.Still();
	if (still.pixels.empty() || shown_.size() != still.pixels.size())
	{
		change_.Abandon();
		return;
	}
	newest_ = still.pixels;
	change_.Begin(shown_, newest_, width_, height_, tuning.stillBlendMs);
	leaving_ = true;
}

void ClipPlayer::Hold()
{
	if (!clips_.Current())
		return;
	clips_.CloseNext();
	clips_.CloseCurrent();
	change_.Expect(0);
	pause_.Clear();
	holding_ = true;
	Log("player: holding this frame");
}

void ClipPlayer::Reset()
{
	clips_.CloseAllAndWait();
	pause_.Clear();
	change_.Stop();
	distance_.Close();
	StopWeighing();
	glitch_.Stop();
	leaving_ = false;
	holding_ = false;
	shown_.clear();
	newest_.clear();
	width_ = 0;
	height_ = 0;
	lastTick_ = 0;
}

bool ClipPlayer::Tick(MediaTime now)
{
	clips_.DropClosed();
	SkipStandstill(now);
	DropUnplayable();
	const bool nextReady = clips_.Next() && clips_.Next()->decoder.HasFrame();
	WeighJump(now);
	ChooseClip(now, nextReady);
	const bool fresh = TakePicture(now);
	const Arrival arrival = clips_.Current() ? clips_.Current()->arrival : Arrival();
	const bool changed = change_.Update(now, arrival, fresh, width_, height_, newest_, shown_);
	leaving_ = leaving_ && change_.Running();
	return glitch_.Running() ? glitch_.Draw(now, shown_, width_, height_, changed) : changed;
}

const PixelBuffer& ClipPlayer::Pixels() const
{
	return glitch_.Running() && glitch_.Picture().size() == shown_.size() ? glitch_.Picture() : shown_;
}

// The game stood still, because it was loading or in the background: a loop goes on from where it was, instead of
// racing through everything it has missed.
void ClipPlayer::SkipStandstill(MediaTime now)
{
	OpenClip* const current = clips_.Current();
	if (current && current->Loops() && lastTick_ && now - lastTick_ > kStandstill)
		current->start += now - lastTick_;
	lastTick_ = now;
}

void ClipPlayer::DropUnplayable()
{
	OpenClip* const next = clips_.Next();
	if (!next || !next->decoder.Finished())
		return;
	Log("player: can't show %s", Narrow(next->name).c_str());
	failed_ = next->wanted;
	library_.Forget(next->name);
	clips_.CloseNext();
}

bool ClipPlayer::TakeFailure()
{
	return std::exchange(failed_, false);
}

// Finds out how fast he would have to move to be in the next line in time. If that is too fast, it becomes a jump.
void ClipPlayer::WeighJump(MediaTime now)
{
	if (!weighing_)
		return;
	OpenClip* const next = clips_.Next();
	if (!next || !next->IsLine())
	{
		StopWeighing();
		return;
	}
	if (!measuring_)
	{
		PixelBuffer first;
		if (!next->decoder.Peek(first))
			return;
		if (shown_.empty() || first.size() != shown_.size())
		{
			StopWeighing();
			return;
		}
		distance_.Begin(shown_, first, width_, height_);
		measuring_ = true;
		return;
	}
	if (!distance_.MovementKnown())
		return;
	StopWeighing();
	const MediaTime setsOff = std::max(now, next->notBefore);
	const MediaTime arrives = next->arrival.voiceAt + FromMilliseconds(tuning.arrivalMs);
	const double seconds = next->arrival.voiceAt ? std::max(kShortestWaySeconds, ToSeconds(arrives - setsOff)) :
	                                               tuning.lineBlendMs / 1000.0;
	const float pixels = distance_.MeanPixels();
	const bool isJump = pixels / seconds > tuning.jumpSpeed;
	Log("player: %.0f pixels in %.0f ms%s", pixels, seconds * 1000, isJump ? ": a jump" : "");
	if (isJump)
		JumpToNext(now);
}

void ClipPlayer::StopWeighing()
{
	weighing_ = false;
	measuring_ = false;
}

// The next clip comes with a hard cut, behind a glitch. He should be there a little before he speaks.
void ClipPlayer::JumpToNext(MediaTime now)
{
	OpenClip& next = *clips_.Next();
	next.cut = true;
	next.arrival.blendMs = 0;
	const MediaTime voiceAt = next.arrival.voiceAt;
	const bool eyesShut = next.arrival.eyesWait;
	const OpenClip* const current = clips_.Current();
	if (current && current->Loops() && voiceAt)
	{
		// He goes on waiting until it is time. ChooseClip() begins the glitch.
		const int leadMs = eyesShut ? kCutLeadEyesShutMs : tuning.cutLeadMs;
		next.notBefore = std::max(now + FromMilliseconds(tuning.glitchRiseMs), voiceAt - FromMilliseconds(leadMs));
		return;
	}
	// The glitch begins at once, and lasts a little longer if his voice takes its time.
	const int leadMs = eyesShut ? kCutLeadEyesShutMs : kCutLeadAfterLineMs;
	next.notBefore = voiceAt ? std::clamp(voiceAt - FromMilliseconds(leadMs), now, now + kLongestGlitchBeforeCut) : 0;
	if (!glitch_.AwaitsCut())
		BeginGlitch(now);
}

void ClipPlayer::BeginGlitch(MediaTime now)
{
	++counts.glitches;
	glitch_.Begin(now);
}

// Goes on to the next clip if its time has come; else sees whether the current one is over.
void ClipPlayer::ChooseClip(MediaTime now, bool nextReady)
{
	const OpenClip* const current = clips_.Current();
	const OpenClip* const next = clips_.Next();
	const bool wanted = next && next->wanted;
	const bool cut = wanted && next->cut;
	if (cut && nextReady && !glitch_.AwaitsCut() && now >= next->notBefore - FromMilliseconds(tuning.glitchRiseMs))
		BeginGlitch(now);

	if (wanted && nextReady && !weighing_ && now >= next->notBefore && (!cut || glitch_.HidesCut(now)))
	{
		ShowNext(next->start ? next->start : now);
		if (cut)
			glitch_.CutDone(now, clips_.Current()->arrival.voiceAt);
		return;
	}
	if (!current)
		return;
	if (current->IsLine() && !current->Held() && !weighing_ && !cut)
		EndLine(*current, now, nextReady);
	else if (current->Loops() && !next && now - current->start >= FromMilliseconds(tuning.restMs))
		Idle();
}

// A line plays, and nothing else is wanted yet: what comes when it is over.
void ClipPlayer::EndLine(const OpenClip& line, MediaTime now, bool nextReady)
{
	const OpenClip* const next = clips_.Next();
	const double voiceSeconds = library_.VoiceSeconds(line.name);
	if (followsGame_ && next && next->wanted)  // it comes at its own time
		return;
	if (followsGame_ && next && next->IsLine() && voiceSeconds > 0)
	{
		// His last picture stays until the next line is announced, but not for long.
		const MediaTime voiceEnds = line.start + FromSeconds(voiceSeconds);
		if (!next->waitsForVoice && now >= voiceEnds + FromMilliseconds(tuning.holdMs))
			Settle(now);
		return;
	}
	if (!line.decoder.Finished())
		return;
	const MediaTime end = line.start + line.decoder.EndTime() + DelayOf(line);
	if (now < end)
		return;
	if (nextReady)
		ShowNext(now - end < kSeamless ? end : now);
	else if (!next)
		Hold();
}

// Takes the picture of the current clip that is due, if there is a new one.
bool ClipPlayer::TakePicture(MediaTime now)
{
	OpenClip* const current = clips_.Current();
	if (!current)
		return false;
	const MediaTime played = pause_.Planned() ? pause_.MomentAt(now) : now - current->start;
	VideoFrame frame;
	const int taken = current->decoder.PopUpTo(current->Held() ? 0 : played - DelayOf(*current), frame);
	if (!taken)
		return false;
	++counts.shown;
	counts.skipped += taken - 1;
	newest_.swap(frame.pixels);
	current->decoder.Recycle(std::move(frame.pixels));
	return true;
}

// He speaks: if the next line is the same piece of footage, it is known at which moment he may rest before it.
void ClipPlayer::PlanPause(MediaTime start)
{
	pause_.Clear();
	const OpenClip& line = *clips_.Current();
	const int restsAtMs = library_.RestsAtMs(line.name);
	const MediaTime length = line.decoder.Length();
	if (followsGame_ && line.IsLine() && restsAtMs && length && library_.Has(library_.LineAfter(line.name)))
		pause_.Plan(start, FromSeconds(library_.VoiceSeconds(line.name)), FromMilliseconds(restsAtMs), length);
}

OpenClip& ClipPlayer::Open(const std::wstring& name, ClipKind kind, int blendMs)
{
	OpenClip& next = clips_.OpenNext(name, kind, library_.PathOf(name));
	next.arrival.blendMs = blendMs;
	return next;
}

void ClipPlayer::ShowNext(MediaTime start)
{
	const VideoDecoder& decoder = clips_.Next()->decoder;
	width_ = decoder.Width();
	height_ = decoder.Height();
	if (!clips_.Current() && !leaving_ && !holding_)  // until now the screen has shown its own picture
	{
		const StillPicture& still = library_.Still();
		shown_ = still.width == width_ && still.height == height_ ? still.pixels : PixelBuffer();
	}
	leaving_ = false;
	holding_ = false;
	OpenClip& clip = clips_.ShowNext();
	clip.start = start;
	pause_.Clear();
	if (!clip.Held())
		PlanPause(start);
	VideoFrame later;
	if (clip.arrival.blendMs && clip.IsLine() && clip.Held())
		clip.decoder.PeekAt(kLookAhead, later);
	change_.Expect(clip.arrival.blendMs, std::move(later));
	Log("player: %s%s", Narrow(clip.name).c_str(), clip.Loops() ? " (looping)" : "");
	if (clip.Loops())
		return;
	if (onLine && !followsGame_)
		onLine(clip.name);
	OpenFollowing(clip.name);
}

// Opens what comes after a line that has just begun.
void ClipPlayer::OpenFollowing(const std::wstring& line)
{
	const std::wstring next = library_.LineAfter(line);
	const std::wstring rest = library_.OwnRest(line);
	// The next line and the rest were cut from the same piece of footage, so they go on where this one ends.
	if (library_.Has(next))
		Open(next, ClipKind::kLine, 0);
	else if (!rest.empty())
		Open(rest, ClipKind::kLoop, 0);
	else if (library_.Has(ClipLibrary::kIdle))
		Open(ClipLibrary::kIdle, ClipKind::kLoop, tuning.restBlendMs).arrival.calm = true;
}

// Whether the voice of a line that plays has more to say than this.
double ClipPlayer::VoiceSeconds(const std::wstring& line) const
{
	const double known = library_.VoiceSeconds(line);
	const OpenClip* const current = clips_.Current();
	if (known > 0 || !current || current->name != line)
		return known;
	return std::max(0.0, ToSeconds(current->decoder.Length()) - kClipGoesOnSeconds);
}

bool ClipPlayer::HasWordsLeft(const OpenClip& line, MediaTime now, double toleranceSeconds) const
{
	const double voiceSeconds = VoiceSeconds(line.name);
	return voiceSeconds > 0 && now < line.start + FromSeconds(voiceSeconds - toleranceSeconds);
}

MediaTime ClipPlayer::DelayOf(const OpenClip& clip) const
{
	return clip.IsLine() ? FromMilliseconds(tuning.videoDelayMs) : 0;
}

bool ClipPlayer::Ready() const
{
	return clips_.Ready() && !change_.Busy() && (!measuring_ || distance_.MovementKnown());
}
