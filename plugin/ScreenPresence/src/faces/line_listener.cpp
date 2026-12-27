// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See line_listener.h. The game lists a voice some time before it can be heard, and says when it can. A voice that is
// never said to play is taken for heard after a while: better late lips than none.
#include "line_listener.h"

#include "../util/log.h"
#include "acting/face_acting.h"
#include "face_file.h"

#include <algorithm>

namespace face
{
namespace
{
	constexpr double kPatienceSeconds = 3;
	constexpr double kWholeLineSeconds = 0.3;  // a voice that ends this much too early was not cut off
}

void LineListener::Reset()
{
	line_ = nullptr;
	knownKeys_.clear();
	clock_.Stop(false);
}

bool LineListener::IsKnown(uint32_t key) const
{
	return std::find(knownKeys_.begin(), knownKeys_.end(), key) != knownKeys_.end();
}

void LineListener::Update(FaceActing& acting, const FaceFile& face, double now, const VoicesNow& heard, const char* who)
{
	if (heard.count < 0)
		return;
	const engine::Voice* mine = FindMine(face, now, heard, who);
	const bool plays = mine && mine->IsHeard();
	if (mine && !isHeard_ && !plays && heard.isGamePaused)
		listedAt_ = now;
	if (clock_.Stop(mine && isPlaying_ && !plays))
		Log("%s: goes on after a pause of %.2f s", who, clock_.LastPauseSeconds());
	if (!mine)
	{
		if (line_)
			EndLine(acting, now, who);
		return;
	}
	const bool begins = plays && !isPlaying_;
	const bool takesTooLong = !isHeard_ && now - listedAt_ > kPatienceSeconds;
	if (!begins && !takesTooLong)
		return;
	isHeard_ = true;
	isPlaying_ = plays;
	startedAt_ = now;
	acting.Say(*line_, now);
	Log("%s: heard %.0f ms later", who, (now - listedAt_) * 1000);
}

// His voice among those of the game: that of a new line, or else of the one that he has. Null if there is none.
const engine::Voice* LineListener::FindMine(const FaceFile& face, double now, const VoicesNow& heard, const char* who)
{
	const engine::Voice* mine = nullptr;
	const engine::Voice* fresh = nullptr;
	for (const engine::Voice* voice = heard.voices; voice != heard.voices + heard.count; ++voice)
	{
		if (line_ && voice->key == key_)
			mine = voice;
		else if (!IsKnown(voice->key) && face.FindLine(voice->name))
			fresh = voice;
	}
	knownKeys_.clear();
	for (int i = 0; i < heard.count; ++i)
		knownKeys_.push_back(heard.voices[i].key);
	if (!fresh)
		return mine;
	line_ = face.FindLine(fresh->name);
	key_ = fresh->key;
	listedAt_ = now;
	isHeard_ = false;
	isPlaying_ = false;
	Log("%s: %s listed (state %X)", who, fresh->name, fresh->state);
	return fresh;
}

// The voice is gone: his line is over, or he was cut off.
void LineListener::EndLine(FaceActing& acting, double now, const char* who)
{
	const double played = isHeard_ ? now - startedAt_ : 0;
	const bool isCutOff = !isHeard_ || played < line_->seconds - kWholeLineSeconds;
	Log("%s: ended after %.2f s of %.2f%s", who, played, line_->seconds, isCutOff ? ", cut off" : "");
	if (isCutOff)
		acting.Hush(now);
	line_ = nullptr;
}
}
