// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See behind_glass.h.
#include "behind_glass.h"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace crt_glass
{
	namespace
	{
		using Lenses = std::vector<std::shared_ptr<const Lens>>;

		std::shared_ptr<const Lens> Find(const Lenses& lenses, int width, int height, Kind kind, const Look& look)
		{
			for (const auto& lens : lenses)
				if (lens->Fits(width, height, kind, look))
					return lens;
			return nullptr;
		}
	}

	std::shared_ptr<const Lens> SharedLens(int width, int height, Kind kind)
	{
		static std::mutex mutex;
		static Lenses lenses;
		const Look look = LookOf(kind);
		if (!look.ChangesPicture() || width % 2 || width > kMostPoints || height > kMostPoints)
			return nullptr;
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (auto lens = Find(lenses, width, height, kind, look))
				return lens;
		}
		// Not under the lock, because the game's thread asks for lenses, too, and would wait. If two threads make the
		// same one, that of the first is kept.
		auto made = std::make_shared<const Lens>(width, height, kind, look);
		std::lock_guard<std::mutex> lock(mutex);
		if (auto lens = Find(lenses, width, height, kind, look))
			return lens;
		// those with another look aren't wanted any more; who still looks through one keeps it that long
		const auto isOutdated = [&](const std::shared_ptr<const Lens>& lens) {
			return lens->GlassKind() == kind && !(lens->GlassLook() == look);
		};
		lenses.erase(std::remove_if(lenses.begin(), lenses.end(), isOutdated), lenses.end());
		lenses.push_back(made);
		return made;
	}

	void PutBehindGlass(const std::vector<uint8_t>& picture, uint8_t* result, int width, int height, Kind kind,
	                    const View& view)
	{
		const size_t bytes = static_cast<size_t>(width) * height * 4;
		const uint8_t* behind = picture.data();
		std::vector<uint8_t> rolled;
		if (view.roll.ChangesPicture())
		{
			rolled.resize(bytes);
			RollPicture(behind, rolled.data(), width, height, view.roll);
			behind = rolled.data();
		}
		if (const auto lens = SharedLens(width, height, kind))
			lens->Draw(behind, result, view);
		else
			memcpy(result, behind, bytes);
		if (kind == kRobotScreen && width == height)
			if (const auto cracks = SharedCracks(width, view.cracks))
				cracks->Draw(result);
	}
}
