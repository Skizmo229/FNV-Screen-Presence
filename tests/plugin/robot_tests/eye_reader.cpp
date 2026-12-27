// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See eye_reader.h.
#include "eye_reader.h"

#include "shared/checks.h"

#include <algorithm>

namespace
{
	// In the order of face::Eyes, and the ones in pain.
	constexpr const char* kNames[] = {
		"open",     "half",      "shut",       "left",       "right",    "up",        "down",
		"wide",     "happy",     "stern",      "sad",        "lazy",     "lazy left", "wink",
		"half left", "half right", "far left",  "far right",  "narrow left", "narrow right", "pain",
	};

	constexpr Shift kHeadMoves = {2, 2, 3, 3};
	constexpr int kEvery = 2;
	constexpr double kLeastRedness = 2;

	// Only a suspicious robot narrows its eyes, and then the rest of its face is another one as well.
	bool AreSuspicious(int eyes)
	{
		return eyes == face::kEyesLazy || eyes == face::kEyesNarrowLeft || eyes == face::kEyesNarrowRight;
	}

	face::Pose PoseWith(int eyes, const face::Manners& manners)
	{
		face::Pose pose;
		pose.expression = AreSuspicious(eyes) || eyes == kEyesInPain ? manners.suspicious : manners.calm;
		pose.expression.eyes = eyes;
		if (eyes == kEyesInPain)
		{
			pose.expression.eyes = face::kEyesShut;
			pose.expression.brows = BrowsInPain();
		}
		return pose;
	}
}

int EyesSeen::Of(std::initializer_list<int> eyes) const
{
	int sum = 0;
	for (int one : eyes)
	{
		const auto found = counts_.find(one);
		sum += found == counts_.end() ? 0 : found->second;
	}
	return sum;
}

int EyesSeen::Most() const
{
	const auto isRarer = [](const auto& a, const auto& b) { return a.second < b.second; };
	const auto most = std::max_element(counts_.begin(), counts_.end(), isRarer);
	return most == counts_.end() ? -1 : most->first;
}

void EyesSeen::Tell(const char* what) const
{
	std::string text = std::string(what) + ":";
	for (const auto& [eyes, count] : counts_)
		text += std::string(" ") + (eyes < 0 ? "?" : kNames[eyes]) + " " + std::to_string(count);
	::Tell("%s", text.c_str());
}

EyeReader::EyeReader(FaceArtist& artist, const RobotKind& kind) : area_(kind.eyes)
{
	const face::Manners& manners = artist.Manners();
	for (int eyes = 0; eyes <= kEyesInPain; ++eyes)
	{
		face::Pose pose = PoseWith(eyes, manners);
		grey_.push_back(artist.Draw(pose));
		pose.picture.red = true;
		pose.expression.mouth = manners.fighting.mouth;
		pose.expression.brows = eyes == kEyesInPain ? BrowsInPain() : manners.fighting.brows;
		red_.push_back(artist.Draw(pose));
	}
}

int EyeReader::Read(const Picture& seen)
{
	const std::vector<Picture>& known = Redness(seen, 4) > kLeastRedness ? red_ : grey_;
	Shift shift = kHeadMoves;
	shift.left += furtherPoints_;
	shift.right += furtherPoints_;
	shift.down += furtherPoints_;
	int best = -1;
	unlikeness_ = 255;
	for (int eyes = 0; eyes <= kEyesInPain; ++eyes)
	{
		const double difference = SmallestDifference(seen, known[eyes], kRed, area_, shift, kEvery, unlikeness_);
		if (difference >= unlikeness_)
			continue;
		unlikeness_ = difference;
		best = eyes;
	}
	return best;
}

bool AreShut(int eyes)
{
	return eyes == face::kEyesShut || eyes == kEyesInPain;
}

bool AreShutOrBlink(int eyes)
{
	return AreShut(eyes) || eyes == face::kEyesHalf;
}

face::Brows BrowsInPain()
{
	return {{8, 1}, {-7, 2}};
}
