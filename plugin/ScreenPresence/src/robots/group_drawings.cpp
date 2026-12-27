// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See group_drawings.h. The plans say which drawings a set has. After the usual ones the calm and the red set have, in
// this order: the torn pictures (only the red one), those that slip, those that slip while a hit is felt, those of the
// screen that goes off, and the one of a hit.
#include "group_drawings.h"

#include "../faces/acting/pain.h"
#include "../faces/face_limits.h"
#include "../faces/manners.h"
#include "../settings/config.h"
#include "grouped_robot.h"

namespace
{
	constexpr double kKeptUnusedSeconds = 30;

	// ---- the picture of a damaged robot has always slipped, in each drawing in another way
	constexpr double kDamagedSlips[kUsualDrawings] = {0.06, 0.13, 0.3, 0.2, 0.42, 0.65};
	constexpr uint32_t kDamagedSlipSeed = 5;
	constexpr uint32_t kDamagedSeedsApart = 977;

	// ---- one that slips for a moment
	constexpr double kLeastSlip = 0.5;
	constexpr double kSlipsApart = 0.2;
	constexpr double kLessSlipInPain = 0.1;  // or its face couldn't be made out
	constexpr uint32_t kSlipSeed = 0x70000000;
	constexpr uint32_t kSlipSeedsApart = 31;
	constexpr face::Head kThrownLeft = {-3, -12, 8};  // its head, by the hit
	constexpr face::Head kThrownRight = {4, 16, 8};

	using Plan = std::vector<PlannedDrawing>;

	face::Pose PoseWith(const face::Expression& expression, bool red)
	{
		face::Pose pose;
		pose.expression = expression;
		pose.picture.red = red;
		return pose;
	}

	face::Pose PoseWithEyes(const face::Expression& expression, face::Eyes eyes, bool red)
	{
		face::Pose pose = PoseWith(expression, red);
		pose.expression.eyes = eyes;
		return pose;
	}

	bool WearsHat(const face::Manners& manners)
	{
		return &manners == &face::kOfficial || &manners == &face::kSoldier;
	}

	// How a robot looks when something hits it. A damaged one has no face that could show that.
	face::Expression PainOf(const face::Manners& manners)
	{
		if (manners.broken)
			return manners.fighting;
		face::Pain pain;
		pain.Hit(-1, false);
		face::Expression expression;
		pain.Show(expression, false, WearsHat(manners));
		return expression;
	}

	// The drawings of UsualDrawing.
	void AddUsual(Plan& plan, const face::Manners& manners, bool red)
	{
		const face::Expression& usual = red ? manners.fighting : manners.calm;
		const face::Expression& passing = red ? manners.passingInFight[0] : manners.passing[0];
		face::Pose poses[kUsualDrawings] = {
			PoseWith(usual, red),
			PoseWithEyes(usual, face::kEyesHalf, red),
			PoseWithEyes(usual, face::kEyesShut, red),
			PoseWithEyes(usual, manners.broken ? face::kEyesLeft : face::kEyesFarLeft, red),
			PoseWithEyes(usual, manners.broken ? face::kEyesRight : face::kEyesFarRight, red),
			PoseWith(passing, red),
		};
		for (int i = 0; i < kUsualDrawings; ++i)
		{
			if (manners.broken)
			{
				poses[i].picture.slip = kDamagedSlips[i] * g_config.brokenGlitches / 100;
				poses[i].picture.slipSeed = i * kDamagedSeedsApart + kDamagedSlipSeed;
			}
			plan.push_back({poses[i], DrawingUse::kLasting});
		}
	}

	void AddTears(Plan& plan, const face::Manners& manners)
	{
		for (int step = 0; step < face::kTearSteps; ++step)
		{
			face::Pose pose = PoseWith(manners.fighting, true);
			pose.picture.tearStep = step;
			plan.push_back({pose, DrawingUse::kPassing});
		}
	}

	void AddSlips(Plan& plan, const face::Expression& usual, const face::Expression& pain, bool red)
	{
		for (int i = 0; i < 2 * kSlipDrawings; ++i)
		{
			const bool isInPain = i >= kSlipDrawings;
			face::Pose pose = PoseWith(isInPain ? pain : usual, red);
			if (isInPain)
				pose.head = i % 2 ? kThrownRight : kThrownLeft;
			const double slip = kLeastSlip + kSlipsApart * (i % kSlipDrawings) - (isInPain ? kLessSlipInPain : 0);
			pose.picture.slip = slip * g_config.glitchStrength / 100;
			pose.picture.slipSeed = kSlipSeed + kSlipSeedsApart * i;
			plan.push_back({pose, DrawingUse::kBlurred});
		}
	}

	void AddGoingOff(Plan& plan, const face::Expression& usual, bool red)
	{
		for (int step = 0; step < face::kFacelessStep; ++step)
		{
			face::Pose pose = PoseWithEyes(usual, face::kEyesShut, red);
			pose.expression.mouth = face::kGrim + face::kMouthClosed;
			pose.picture.offStep = step;
			plan.push_back({pose, DrawingUse::kBlurred});
		}
	}

	Plan PlanOf(const face::Manners& manners, bool red)
	{
		const face::Expression& usual = red ? manners.fighting : manners.calm;
		const face::Expression pain = PainOf(manners);
		Plan plan;
		AddUsual(plan, manners, red);
		if (red)
			AddTears(plan, manners);
		AddSlips(plan, usual, pain, red);
		AddGoingOff(plan, usual, red);
		plan.push_back({PoseWith(pain, red), DrawingUse::kLasting});
		return plan;
	}

	// The drawings of SuspiciousDrawing.
	Plan PlanOfSuspicious(const face::Manners& manners)
	{
		const face::Expression& suspicious = manners.suspicious;
		return {
			{PoseWith(suspicious, false), DrawingUse::kLasting},
			{PoseWithEyes(suspicious, face::kEyesNarrowLeft, false), DrawingUse::kLasting},
			{PoseWithEyes(suspicious, face::kEyesNarrowRight, false), DrawingUse::kLasting},
			{PoseWithEyes(suspicious, face::kEyesShut, false), DrawingUse::kLasting},
		};
	}

	// ---- the numbers of the drawings in these plans

	int TearDrawing(int tearStep)
	{
		return kUsualDrawings + tearStep;
	}

	int SlipDrawing(bool red, int way, bool isInPain)
	{
		return kUsualDrawings + (red ? face::kTearSteps : 0) + (isInPain ? kSlipDrawings : 0) + way;
	}

	// The first steps of a screen that goes off. The others are the same for all faces (faceless_pictures.h).
	int OffDrawing(bool red, int offStep)
	{
		return SlipDrawing(red, 0, false) + 2 * kSlipDrawings + offStep;
	}

	int PainDrawing(bool red)
	{
		return OffDrawing(red, face::kFacelessStep);
	}
}

face::Pose UsualPose(const face::Manners& manners)
{
	return PoseWith(manners.calm, false);
}

void GroupDrawings::Start(const std::wstring& faceFile, double brightness, const face::Manners& manners)
{
	faceFile_ = faceFile;
	brightness_ = brightness;
	manners_ = &manners;
	calm_.Start(faceFile_, brightness_, PlanOf(manners, false));
}

void GroupDrawings::MakeTextures()
{
	calm_.MakeNextTexture();
	red_.MakeNextTexture();
	suspicious_.MakeNextTexture();
}

ChosenDrawing GroupDrawings::Choose(const GroupedRobot& robot) const
{
	const SimpleActing& acting = robot.acting;
	const bool red = robot.colour.ShowsRed() && red_.AreReady();
	const FinishedDrawings* set = red ? &red_ : &calm_;
	if (robot.offStep != GroupedRobot::kScreenOn)
		return {set, OffDrawing(red, robot.offStep), red};
	if (red && robot.colour.IsTearing())
		return {set, TearDrawing(robot.colour.TearStep()), red};
	if (acting.SlipWay() >= 0)
		return {set, SlipDrawing(red, acting.SlipWay(), acting.FeelsHit()), red};
	if (acting.ShowsPain())
		return {set, PainDrawing(red), red};
	if (robot.senses.IsSuspicious() && !red && suspicious_.AreReady())
		return {&suspicious_, acting.Suspicious(), red};
	return {set, acting.Usual(), red};
}

bool GroupDrawings::KeepNeeded(const GroupedRobots& robots, double now)
{
	bool isRedNeeded = false;
	bool isSuspiciousNeeded = false;
	for (const GroupedRobot& robot : robots)
	{
		isRedNeeded |= robot.colour.NeedsRed();
		isSuspiciousNeeded |= robot.senses.IsSuspicious() && !robot.colour.IsRed();
	}
	if (isRedNeeded)
		redNeededAt_ = now;
	if (isSuspiciousNeeded)
		suspiciousNeededAt_ = now;
	if (isRedNeeded && !red_.IsStarted())
		red_.Start(faceFile_, brightness_, PlanOf(*manners_, true));
	// a damaged robot doesn't narrow its eyes
	if (isSuspiciousNeeded && !suspicious_.IsStarted() && !manners_->broken)
		suspicious_.Start(faceFile_, brightness_, PlanOfSuspicious(*manners_));
	const bool isRedGivenBack = GiveBackIfUnused(red_, redNeededAt_, now);
	const bool isSuspiciousGivenBack = GiveBackIfUnused(suspicious_, suspiciousNeededAt_, now);
	return isRedGivenBack || isSuspiciousGivenBack;
}

bool GroupDrawings::GiveBackIfUnused(FinishedDrawings& set, double neededAt, double now)
{
	if (!set.AreReady() || now - neededAt <= kKeptUnusedSeconds)
		return false;
	set.Free();
	return true;
}

void GroupDrawings::LayStillSmoke(SmokeLoop& smoke)
{
	calm_.LayStillSmoke(smoke, false);
	red_.LayStillSmoke(smoke, true);
	suspicious_.LayStillSmoke(smoke, false);
}

void GroupDrawings::Free()
{
	calm_.Free();
	red_.Free();
	suspicious_.Free();
}
