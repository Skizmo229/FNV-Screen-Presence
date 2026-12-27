// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See speakers.h.
#include "speakers.h"

#include "../engine/memory.h"
#include "../engine/references.h"
#include "../faces/face_file.h"

#include <algorithm>

namespace
{
	constexpr float kSoundReach = 300;  // a sound is that near to the robot that makes it

	// The robot at the place of a voice; null if there is none.
	const GroupedRobot* RobotAt(const GroupedRobots& robots, const float* position)
	{
		return engine::Guarded<const GroupedRobot*>(nullptr, [&robots, position] {
			const GroupedRobot* nearest = nullptr;
			float least = kSoundReach;
			for (size_t i = 0; i < robots.size(); ++i)
			{
				const float distance = engine::DistanceTo(robots[i].ref, position);
				if (distance < least)
				{
					least = distance;
					nearest = &robots[i];
				}
			}
			return nearest;
		});
	}

	// For a voice that the game doesn't connect with a reference: the robot where it is, or else the nearest one.
	uint32_t GuessSpeaker(GroupedRobots& robots, const engine::Voice& voice)
	{
		const GroupedRobot* robot = RobotAt(robots, voice.position);
		if (!robot)
			robot = NearestAwake(robots);
		return robot ? robot->id : 0;
	}
}

void Speakers::Reset()
{
	knownKeys_.clear();
	isFirstTime_ = true;
}

bool Speakers::IsKnown(uint32_t key) const
{
	return isFirstTime_ || std::find(knownKeys_.begin(), knownKeys_.end(), key) != knownKeys_.end();
}

std::vector<NewLine> Speakers::Find(const face::FaceFile& face, GroupedRobots& robots, engine::Voice* voices,
                                    int count)
{
	std::vector<NewLine> newLines;
	for (int i = 0; i < count; ++i)
	{
		engine::Voice& voice = voices[i];
		if (!face.FindLine(voice.name))
		{
			voice.speaker = 0;
			continue;
		}
		if (!voice.speaker)
			voice.speaker = GuessSpeaker(robots, voice);
		if (!IsKnown(voice.key) && RobotWith(robots, voice.speaker))
			newLines.push_back({voice.speaker, voice.name});
	}
	knownKeys_.clear();
	for (int i = 0; i < count; ++i)
		knownKeys_.push_back(voices[i].key);
	isFirstTime_ = false;
	return newLines;
}
