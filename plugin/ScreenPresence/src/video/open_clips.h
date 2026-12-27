// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The clips that are open: the one that plays and the one that comes next. The next one is opened while the current one
// still plays, so that there is no gap between them. Clips that aren't needed any more end in the background, so that
// the game doesn't wait for their threads.
#pragma once

#include "clip_change.h"
#include "media_time.h"
#include "video_decoder.h"

#include <memory>
#include <string>
#include <vector>

enum class ClipKind
{
	kLine,  // he speaks, once
	kLoop,  // a rest or the idle
};

struct OpenClip
{
	// The start of a line that is shown already, while its voice hasn't started: its first picture stands still.
	static constexpr MediaTime kHeld = -1;

	std::wstring name;
	ClipKind kind = ClipKind::kLine;
	VideoDecoder decoder;

	// When it is shown.
	bool wanted = false;      // as soon as it is ready and notBefore has come; else when the current clip is over
	MediaTime notBefore = 0;
	bool waitsForVoice = false;  // it is a line that isn't wanted before its voice starts
	bool cut = false;         // it comes with a hard cut, behind a glitch
	Arrival arrival;

	// When it began, or its voice did; or kHeld. Before it is shown, 0 = from the moment on when it is.
	MediaTime start = 0;

	bool IsLine() const { return kind == ClipKind::kLine; }
	bool Loops() const { return kind == ClipKind::kLoop; }
	bool Held() const { return start == kHeld; }
};

class OpenClips
{
public:
	// The clip that plays, and the one that comes next. Null if there is none.
	OpenClip* Current() const { return current_.get(); }
	OpenClip* Next() const { return next_.get(); }

	// Opens another clip as the next one, instead of what was to come next.
	OpenClip& OpenNext(const std::wstring& name, ClipKind kind, const std::wstring& path);

	// The next clip takes the place of the current one.
	OpenClip& ShowNext();

	void CloseCurrent() { Close(current_); }
	void CloseNext() { Close(next_); }

	// Once per frame: destroys those that have ended.
	void DropClosed();

	// Destroys all of them. Waits for their threads.
	void CloseAllAndWait();

	// Whether the decoders have a picture ready, or none any more.
	bool Ready() const;

private:
	void Close(std::unique_ptr<OpenClip>& clip);

	std::unique_ptr<OpenClip> current_;
	std::unique_ptr<OpenClip> next_;
	std::vector<std::unique_ptr<OpenClip>> closed_;
};
