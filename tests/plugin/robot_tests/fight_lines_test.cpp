// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See fight_lines_test.h.
#include "fight_lines_test.h"

#include "made_up_game/game.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iterator>
#include <sstream>
#include <vector>

namespace
{
	using namespace made_up_game;

	// What a record of a line has from its type on: type, next speaker, marks, more marks.
	using Marks = std::array<uint8_t, 4>;
	constexpr size_t kMarkBytes = sizeof(Marks);

	struct Line
	{
		uint32_t id;
		Marks original;
		Marks withYup;
	};

	// The original game has the marks on these, or needs none.
	constexpr Line kLinesForDeaths[] = {
		{0x126DF6, {2, 0, 2, 0}, {2, 0, 2, 0}},
		{0x126DF7, {2, 0, 0x22, 0}, {2, 0, 0x22, 0}},
		{0x126E0E, {2, 0, 0, 0}, {2, 0, 0, 0}},
	};

	Marks MarksOf(uint32_t digits)
	{
		return {static_cast<uint8_t>(digits >> 24), static_cast<uint8_t>(digits >> 16),
		        static_cast<uint8_t>(digits >> 8), static_cast<uint8_t>(digits)};
	}

	std::vector<Line> ReadLines(const std::wstring& file)
	{
		std::vector<Line> lines(std::begin(kLinesForDeaths), std::end(kLinesForDeaths));
		std::istringstream text(ReadText(file));
		for (std::string row; std::getline(text, row);)
		{
			uint32_t id;
			uint32_t original;
			uint32_t withYup;
			if (sscanf_s(row.c_str(), "%x %8x %8x", &id, &original, &withYup) == 3)
				lines.push_back({id, MarksOf(original), MarksOf(withYup)});
		}
		return lines;
	}

	class FightLinesTest
	{
	public:
		explicit FightLinesTest(const std::wstring& file) : lines_(ReadLines(file)), records_(lines_.size()) {}

		void Run()
		{
			Check(lines_.size() == 71, "his 71 fight lines are there");
			g_config.victorAllLines = true;
			MarkOriginal();
			LeaveYupAlone();
			LeaveOddRecordsAlone();
			KeepOtherMarks();
			SwitchOff();
		}

	private:
		void MarkOriginal();
		void LeaveYupAlone();
		void LeaveOddRecordsAlone();
		void KeepOtherMarks();
		void SwitchOff();

		void Load(bool hasYup, size_t shift = 0);
		void Remember();
		bool IsUnchanged() const;
		bool IsOnlyMarksChanged() const;
		bool AreMarkedLikeYup() const;

		using Bytes = std::vector<uint8_t>;

		Game game_;
		const std::vector<Line> lines_;
		std::deque<GameObject> records_;
		std::vector<Bytes> before_;  // the records as they were
	};

	// Puts the records into the game as they are with YUP or without it. shift: the marks are so many bytes further on.
	void FightLinesTest::Load(bool hasYup, size_t shift)
	{
		constexpr int kSomething = 0xAB;
		for (size_t i = 0; i < lines_.size(); ++i)
		{
			GameObject& record = records_[i];
			const Marks& marks = hasYup ? lines_[i].withYup : lines_[i].original;
			memset(record.bytes, kSomething, sizeof(record.bytes));
			record.Class() = engine::kVtbl_TESTopicInfo;
			memcpy(record.bytes + engine::kTopicInfo_Type + shift, marks.data(), kMarkBytes);
			game_.forms.Put(lines_[i].id, &record);
		}
		Remember();
	}

	void FightLinesTest::Remember()
	{
		before_.clear();
		for (const GameObject& record : records_)
			before_.emplace_back(std::begin(record.bytes), std::end(record.bytes));
	}

	bool FightLinesTest::IsUnchanged() const
	{
		for (size_t i = 0; i < records_.size(); ++i)
		{
			if (memcmp(records_[i].bytes, before_[i].data(), before_[i].size()))
				return false;
		}
		return true;
	}

	bool FightLinesTest::IsOnlyMarksChanged() const
	{
		for (size_t i = 0; i < records_.size(); ++i)
		{
			for (size_t k = 0; k < before_[i].size(); ++k)
			{
				if (k != engine::kTopicInfo_Flags && records_[i].bytes[k] != before_[i][k])
					return false;
			}
		}
		return true;
	}

	bool FightLinesTest::AreMarkedLikeYup() const
	{
		for (size_t i = 0; i < lines_.size(); ++i)
		{
			if (memcmp(records_[i].bytes + engine::kTopicInfo_Type, lines_[i].withYup.data(), kMarkBytes))
				return false;
		}
		return true;
	}

	void FightLinesTest::MarkOriginal()
	{
		Load(false);
		AnnounceDataLoaded();
		Check(!IsUnchanged() && AreMarkedLikeYup(), "without YUP: every line has the marks that YUP gives it");
		Check(IsOnlyMarksChanged(), "and nothing else has changed");
		Remember();
		AnnounceDataLoaded();
		Check(IsUnchanged(), "a second time: nothing changes");
	}

	void FightLinesTest::LeaveYupAlone()
	{
		Load(true);
		AnnounceDataLoaded();
		Check(IsUnchanged(), "with YUP: nothing changes");
	}

	void FightLinesTest::LeaveOddRecordsAlone()
	{
		constexpr uint32_t kOtherClass = 0x1234567;
		Load(false, 1);
		AnnounceDataLoaded();
		Check(IsUnchanged(), "marks somewhere else in memory: nothing changes");
		Load(false);
		game_.forms.Remove(lines_.back().id);
		AnnounceDataLoaded();
		Check(IsUnchanged(), "a line is missing: nothing changes");
		Load(false);
		records_.back().Class() = kOtherClass;
		Remember();
		AnnounceDataLoaded();
		Check(IsUnchanged(), "a line is something else: nothing changes");
	}

	void FightLinesTest::KeepOtherMarks()
	{
		constexpr uint8_t kOfOtherMod = 0x04;
		Load(false);
		uint8_t& flags = records_[10].bytes[engine::kTopicInfo_Flags];
		flags = kOfOtherMod;
		AnnounceDataLoaded();
		Check((flags & kOfOtherMod) && (flags & engine::kTopicInfoFlag_Random), "another mod's mark on a line stays");
	}

	void FightLinesTest::SwitchOff()
	{
		g_config.victorAllLines = false;
		Load(false);
		AnnounceDataLoaded();
		Check(IsUnchanged(), "switched off: nothing changes");
	}
}

void TestFightLines(const std::wstring& file)
{
	static FightLinesTest test(file);
	test.Run();
}
