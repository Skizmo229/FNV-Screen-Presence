// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See open_clips.h.
#include "open_clips.h"

#include <algorithm>
#include <utility>

OpenClip& OpenClips::OpenNext(const std::wstring& name, ClipKind kind, const std::wstring& path)
{
	CloseNext();
	next_ = std::make_unique<OpenClip>();
	next_->name = name;
	next_->kind = kind;
	DecoderOptions options;
	options.loop = next_->Loops();
	next_->decoder.Start(path, options);
	return *next_;
}

OpenClip& OpenClips::ShowNext()
{
	CloseCurrent();
	current_ = std::move(next_);
	return *current_;
}

void OpenClips::Close(std::unique_ptr<OpenClip>& clip)
{
	if (!clip)
		return;
	clip->decoder.RequestStop();
	closed_.push_back(std::move(clip));
}

void OpenClips::DropClosed()
{
	const auto ended = [](const std::unique_ptr<OpenClip>& clip) { return clip->decoder.Stopped(); };
	closed_.erase(std::remove_if(closed_.begin(), closed_.end(), ended), closed_.end());
}

void OpenClips::CloseAllAndWait()
{
	current_.reset();
	next_.reset();
	closed_.clear();
}

bool OpenClips::Ready() const
{
	const auto ready = [](const std::unique_ptr<OpenClip>& clip) {
		return !clip || clip->decoder.HasFrame() || clip->decoder.Finished();
	};
	return ready(current_) && ready(next_);
}
