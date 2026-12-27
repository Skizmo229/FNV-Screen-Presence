// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See fight_lines.h.
#include "fight_lines.h"

#include "memory.h"
#include "references.h"

namespace
{
	using namespace engine;

	constexpr uint8_t kTopic = 0;
	constexpr uint8_t kCombat = 2;
	constexpr uint8_t kDetection = 4;
	constexpr uint8_t kMiscellaneous = 6;

	constexpr uint8_t kMarks = kTopicInfoFlag_Random | kTopicInfoFlag_RandomEnd;

	// Lines of which he says one, with ids in a row.
	struct Group
	{
		uint32_t firstId;
		uint8_t count;
		uint8_t type;
	};
	constexpr Group kGroups[] = {
		{0x126DA1, 2, kCombat},    {0x126DAB, 2, kTopic},     {0x126DB5, 2, kMiscellaneous}, {0x126DC0, 3, kCombat},
		{0x126DCE, 2, kTopic},     {0x126DD9, 3, kDetection}, {0x126DE8, 3, kDetection},     {0x126E14, 2, kTopic},
		{0x126E1F, 3, kCombat},    {0x126E2D, 2, kCombat},    {0x126E38, 3, kDetection},     {0x126E47, 3, kDetection},
		{0x126E56, 3, kDetection}, {0x126E65, 3, kCombat},    {0x126E74, 3, kDetection},     {0x126E83, 3, kCombat},
		{0x126E92, 3, kDetection}, {0x126EA1, 3, kDetection}, {0x126EB0, 3, kCombat},        {0x126EBE, 2, kTopic},
		{0x126EC9, 3, kCombat},    {0x126ED8, 3, kDetection}, {0x126EF0, 3, kCombat},        {0x126EFF, 3, kDetection},
		{0x126F0E, 3, kDetection},
	};

	// His two lines for when somebody dies have the marks in the original game. They show that the marks are where
	// they are thought to be.
	constexpr uint32_t kMarkedLine = 0x126DF6;
	constexpr uint32_t kLastMarkedLine = 0x126DF7;

	// The flags of a line; null if it isn't a line of this type.
	uint8_t* FlagsOf(uint32_t id, uint8_t type)
	{
		void* line = FormById(id);
		if (!IsA(line, kVtbl_TESTopicInfo) || At<uint8_t>(line, kTopicInfo_Type) != type)
			return nullptr;
		return &At<uint8_t>(line, kTopicInfo_Flags);
	}

	bool HasMarks(uint32_t id, uint8_t marks)
	{
		const uint8_t* flags = FlagsOf(id, kCombat);
		return flags && (*flags & kMarks) == marks;
	}

	bool AllAreLines()
	{
		for (const Group& group : kGroups)
		{
			for (uint32_t i = 0; i < group.count; ++i)
			{
				if (!FlagsOf(group.firstId + i, group.type))
					return false;
			}
		}
		return true;
	}

	// Whether YUP or another mod has marked lines of this group: then it stays as that mod wants it.
	bool IsMarked(const Group& group)
	{
		for (uint32_t i = 0; i < group.count; ++i)
		{
			if (*FlagsOf(group.firstId + i, group.type) & kMarks)
				return true;
		}
		return false;
	}

	void Mark(const Group& group)
	{
		for (uint32_t i = 0; i < group.count; ++i)
		{
			const bool isLast = i + 1 == group.count;
			*FlagsOf(group.firstId + i, group.type) |= isLast ? kMarks : kTopicInfoFlag_Random;
		}
	}
}

int engine::AllowAllFightLines()
{
	if (!HasMarks(kMarkedLine, kTopicInfoFlag_Random) || !HasMarks(kLastMarkedLine, kMarks) || !AllAreLines())
		return -1;
	int marked = 0;
	for (const Group& group : kGroups)
	{
		if (IsMarked(group))
			continue;
		Mark(group);
		marked += group.count;
	}
	return marked;
}
