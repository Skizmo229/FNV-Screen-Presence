// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See corner_message.h.
#include "corner_message.h"

#include "fallout_nv_1_4_0_525.h"

void engine::ShowCornerMessage(const char* text)
{
	using QueueMessage = bool (*)(const char* text, uint32_t face, const char* picture, const char* sound,
	                              float seconds, uint8_t atOnce);
	const auto queueMessage = reinterpret_cast<QueueMessage>(kFunc_QueueMessage);
	const char* usualPicture = reinterpret_cast<const char*>(kAddr_UsualMessagePicture);
	constexpr float kSeconds = 3;
	queueMessage(text, 0, usualPicture, nullptr, kSeconds, 0);
}
