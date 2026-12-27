// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See player_view.h.
#include "player_view.h"

#include "memory.h"
#include "references.h"
#include "scene.h"

#include <cmath>

namespace
{
	using namespace engine;

	constexpr float kDegrees = 57.29578f;  // in a radian

	// Measured in the models and in the game: the middle of a robot's glass, from the point at which the glass is said
	// to be, along the glass's own axes; the middle of a big screen above its point; the player's eyes above the feet.
	constexpr float kGlassFront = 33;
	constexpr float kGlassUp = 132;
	constexpr float kBigScreenUp = 203;
	constexpr float kEyesUp = 108;

	// The axes of a glass whose matrix isn't as long as this, or with another size, can't be trusted.
	constexpr float kShortestAxis = 0.9f;
	constexpr float kLongestAxis = 1.1f;
	constexpr float kSmallestScale = 0.05f;
	constexpr float kLargestScale = 20;

	// A screen in the world: its middle, and its axes, each of length 1.
	struct ScreenAxes
	{
		float right[3];
		float front[3];
		float up[3];
		float middle[3];
	};

	// A robot that stands upright and looks to where it faces.
	ScreenAxes AxesFromHeading(float heading, const float* position)
	{
		return {{cosf(heading), -sinf(heading), 0},
		        {sinf(heading), cosf(heading), 0},
		        {0, 0, 1},
		        {position[0], position[1], position[2] + kEyesUp}};
	}

	// The glass has its own axes: to its right, to the front, up. False, and nothing is changed, if they are unusable.
	bool AxesFromGlass(const void* glass, ScreenAxes& axes)
	{
		const float* matrix = &At<float>(glass, kNiAVObject_WorldRotation);
		const float* position = &At<float>(glass, kNiAVObject_WorldPosition);
		const float scale = At<float>(glass, kNiAVObject_WorldScale);
		const float length = matrix[1] * matrix[1] + matrix[4] * matrix[4] + matrix[7] * matrix[7];
		if (!(length > kShortestAxis && length < kLongestAxis && scale > kSmallestScale && scale < kLargestScale))
			return false;
		for (int i = 0; i < 3; ++i)
		{
			axes.right[i] = matrix[i * 3];
			axes.front[i] = matrix[i * 3 + 1];
			axes.up[i] = matrix[i * 3 + 2];
			axes.middle[i] = position[i] + scale * (axes.front[i] * kGlassFront + axes.up[i] * kGlassUp);
		}
		return true;
	}

	float Along(const float* axis, const float* way)
	{
		return way[0] * axis[0] + way[1] * axis[1] + way[2] * axis[2];
	}

	// A big screen on a wall, whose glass can't be found by a name. Nobody stands behind it.
	void SeeFromWall(const void* ref, PlayerView& view)
	{
		const float heading = At<float>(ref, kRef_Heading);
		const float* screen = &At<float>(ref, kRef_Position);
		const float* player = &At<float>(Player(), kRef_Position);
		const float east = player[0] - screen[0];
		const float north = player[1] - screen[1];
		const float right = east * cosf(heading) - north * sinf(heading);
		const float front = east * sinf(heading) + north * cosf(heading);
		const float up = player[2] + kEyesUp - screen[2] - kBigScreenUp;
		view.yaw = atan2f(front < 0 ? -right : right, fabsf(front)) * kDegrees;
		view.up = atan2f(up, sqrtf(right * right + front * front)) * kDegrees;
	}
}

float engine::NormalizeDegrees(float degrees)
{
	return degrees - 360 * floorf((degrees + 180) / 360);
}

bool engine::ViewFrom(const void* ref, PlayerView& view)
{
	const void* player = Player();
	if (!player || !ref)
		return false;
	const float heading = At<float>(ref, kRef_Heading);
	const float* feet = &At<float>(player, kRef_Position);
	ScreenAxes axes = AxesFromHeading(heading, &At<float>(ref, kRef_Position));
	view.aside = 0;
	const void* glass = GlassOf(ref);
	if (glass && AxesFromGlass(glass, axes))
		view.aside = NormalizeDegrees((atan2f(axes.front[0], axes.front[1]) - heading) * kDegrees);

	const float way[3] = {feet[0] - axes.middle[0], feet[1] - axes.middle[1], feet[2] + kEyesUp - axes.middle[2]};
	const float right = Along(axes.right, way);
	const float front = Along(axes.front, way);
	const float up = Along(axes.up, way);
	view.distance = sqrtf(right * right + front * front + up * up);
	view.yaw = atan2f(right, front) * kDegrees;
	view.up = atan2f(up, sqrtf(right * right + front * front)) * kDegrees;
	// a screen on a wall, which was made facing the other way: nobody stands behind it
	if (!glass && fabsf(view.yaw) > 90)
		view.yaw = NormalizeDegrees(view.yaw + 180);
	return !std::isnan(view.distance);
}

bool engine::GlassAngles(const void* ref, bool bigScreen, float& right, float& above)
{
	return Guarded(false, [&] {
		PlayerView view;
		if (!ViewFrom(ref, view))
			return false;
		if (bigScreen)
			SeeFromWall(ref, view);
		right = -view.yaw / 45;  // the robot's right is the player's left
		above = view.up / 45;
		return !std::isnan(right) && !std::isnan(above);
	});
}
