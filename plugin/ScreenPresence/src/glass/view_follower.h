// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// From where a screen is drawn while the player walks around it: it follows them calmly, and not more often than there
// are new pictures, because each step means drawing the picture again. A picture that rolls and a glass that breaks do
// so at once.
#pragma once

#include "picture_view.h"

namespace crt_glass
{
	class ViewFollower
	{
	public:
		// Once per frame. target: where the player is now, and what happens to the picture; now: in seconds. Returns
		// whether the picture has to be drawn again, as Current() says.
		bool Follow(const View& target, double now);

		const View& Current() const { return current_; }

	private:
		View current_;
		View drawn_;  // where the player was when the picture last had to be drawn again because of them
		double steppedAt_ = 0;
	};
}
