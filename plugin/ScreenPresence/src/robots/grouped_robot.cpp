// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See grouped_robot.h.
#include "grouped_robot.h"

GroupedRobot* RobotWith(GroupedRobots& robots, uint32_t id)
{
	for (GroupedRobot& robot : robots)
		if (robot.id == id)
			return &robot;
	return nullptr;
}

GroupedRobot* NearestAwake(GroupedRobots& robots)
{
	GroupedRobot* nearest = nullptr;
	for (GroupedRobot& robot : robots)
		if (!robot.isDown && (!nearest || robot.distance < nearest->distance))
			nearest = &robot;
	return nearest;
}
