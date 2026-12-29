// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_drawing.h.
#include "face_drawing.h"

#include "../../glass/behind_glass.h"
#include "../smoke_trail.h"
#include "big_screen_drawing.h"
#include "earrings_and_straps.h"
#include "leaning_head.h"
#include "picture_faults.h"
#include "smaller_copies.h"

#include <algorithm>
#include <cstring>

namespace face
{
namespace
{
	constexpr int kWrinklesFrom = 8;         // the soldier's forehead has wrinkles while his brows are further up
	constexpr int kStrapLift = 12;           // points that a swinging strap can get higher or lower than its helmet
	constexpr int kEmptyEdge = 2;            // points around the head, so that it can be mixed with nothing there
	constexpr int kFullGrain = 90 * 256;     // darker tones than this have less grain, and black has none
	constexpr int kTonesAtOnce = 8;

	static_assert(kPictureSize % kTonesAtOnce == 0, "rows are coloured in steps of this");

	// Grows until every drawing it is told about fits into it.
	class Surroundings
	{
	public:
		void Include(const Sprite& sprite, int right = 0, int down = 0)
		{
			if (!sprite.points)
				return;
			left_ = (std::min)(left_, sprite.x + right);
			top_ = (std::min)(top_, sprite.y + down);
			right_ = (std::max)(right_, sprite.x + right + sprite.width);
			bottom_ = (std::max)(bottom_, sprite.y + down + sprite.height);
		}

		// The same for a drawing that moves up and down.
		void IncludeMoving(const Sprite& sprite, int highest, int lowest, int right = 0)
		{
			Include(sprite, right, -highest);
			Include(sprite, right, -lowest);
		}

		bool IsEmpty() const { return right_ <= left_; }

		void Measure(Canvas& canvas) const
		{
			canvas.SetArea(left_ - kEmptyEdge, top_ - kEmptyEdge, right_ - left_ + 2 * kEmptyEdge,
			               bottom_ - top_ + 2 * kEmptyEdge);
		}

	private:
		int left_ = kPictureSize;
		int top_ = kPictureSize;
		int right_ = 0;
		int bottom_ = 0;
	};

	int HatHeight(const Pose& pose)
	{
		return std::clamp(pose.expression.brows.left.up + pose.hanging.hatJump, kLowestHat, kHighestHat);
	}

	// Which drawing shows that turn.
	int TurnIndex(const Brow& brow)
	{
		return brow.turn + kMostBrowTurn;
	}

	// Adds the grain of the paper to 8 points of a row, and gives the tone of each.
	__m128i TonesWithGrain(const uint16_t* row, const int16_t* grain)
	{
		const __m128i most = _mm_set1_epi16(static_cast<short>(kFullGrain));
		const __m128i brightness = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row));
		const __m128i grained = _mm_sub_epi16(brightness, _mm_subs_epu16(brightness, most));  // the smaller of both
		const __m128i change = _mm_mulhi_epi16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(grain)), grained);
		return _mm_srli_epi16(_mm_add_epi16(brightness, change), 5);  // brightness * 256 to tones
	}

	void ColourRow(const uint16_t* row, const int16_t* grain, const uint32_t* colours, uint32_t* to)
	{
		alignas(16) uint16_t tones[kTonesAtOnce];
		for (int x = 0; x < kPictureSize; x += kTonesAtOnce)
		{
			_mm_store_si128(reinterpret_cast<__m128i*>(tones), TonesWithGrain(row + x, grain + x));
			for (int k = 0; k < kTonesAtOnce; ++k)
				to[x + k] = colours[tones[k]];
		}
	}

	// The same for a row that has slipped aside or is lighter or darker than it should be.
	void ColourFaultyRow(const uint16_t* row, const int16_t* grain, const uint32_t* colours, const RowFault& fault,
	                     uint32_t* to)
	{
		alignas(16) uint16_t tones[kTonesAtOnce];
		for (int x = 0; x < kPictureSize; x += kTonesAtOnce)
		{
			_mm_store_si128(reinterpret_cast<__m128i*>(tones), TonesWithGrain(row + x, grain + x));
			for (int k = 0; k < kTonesAtOnce; ++k)
			{
				const int tone = (std::min)(kToneCount - 1, static_cast<int>(tones[k] * fault.light));
				to[(x + k + fault.aside) & (kPictureSize - 1)] = colours[tone];
			}
		}
	}
}

// ---------------------------------------------------------------- loading

bool FaceDrawing::Load(const std::wstring& path, const FaceLook& look)
{
	look_ = look;
	if (!ReadFaceFile(path, face_) || !MeasureHead())
		return false;
	MakeColours(face_, look, colours_);
	neckerchief_.Use(face_.neckerchief);
	smoke_.Use(face_);
	return true;
}

// The canvas has to have room for his head with any mouth, brow, hat and cigarette. False if there is nothing to draw.
bool FaceDrawing::MeasureHead()
{
	Surroundings head;
	for (const Sprite* part : {&face_.head, &face_.front, &face_.skin, &face_.flower, &face_.wrinkles})
		head.Include(*part);
	for (const Sprite& mouth : face_.mouths)
		head.Include(mouth);
	for (const Sprite& eyes : face_.eyes)
		head.Include(eyes);
	for (const Sprite& brow : face_.brows)
		head.IncludeMoving(brow, kHighestBrow, kLowestBrow);
	for (const Sprite& hat : face_.hats)
		head.IncludeMoving(hat, kHighestHat, kLowestHat);
	for (const Sprite& inside : face_.helmetInsides)
		head.IncludeMoving(inside, kHighestHat, kLowestHat);
	for (const ChinStrap& strap : face_.straps)
	{
		head.Include(strap.sprite, -kStrapReach, -kHighestHat - kStrapLift);
		head.Include(strap.sprite, kStrapReach, kStrapLift - kLowestHat);
	}
	for (const Earring& earring : face_.earrings)
	{
		head.Include(earring.sprite, -kEarringReach);
		head.Include(earring.sprite, kEarringReach);
	}
	for (const SwingingHair* hair : {&face_.hairEnds[0], &face_.hairEnds[1], &face_.curl})
	{
		head.Include(hair->sprite, -kHairReach, -kHairReach);
		head.Include(hair->sprite, kHairReach, kHairReach);
	}
	for (const CigaretteRest& rest : face_.rests)
		for (int angle = 0; angle < kCigaretteAngles; ++angle)
			head.Include(face_.cigarettes[rest.hold * kCigaretteAngles + angle], rest.right, rest.down);
	if (head.IsEmpty())
		return false;
	head.Measure(upright_);
	return true;
}

// ---------------------------------------------------------------- the upright head, from the back to the front

void FaceDrawing::PutHeadTogether(const Pose& pose)
{
	upright_.Clear();
	switch (face_.kind)
	{
	case FaceKind::kVictor:
		return PutVictorTogether(pose);
	case FaceKind::kJane:
		return PutJaneTogether(pose);
	case FaceKind::kMarilyn:
		return PutMarilynTogether(pose);
	case FaceKind::kPolice:
		return PutPoliceTogether(pose);
	case FaceKind::kArmy:
		return PutArmyTogether(pose);
	case FaceKind::kCommon:
		return PutCommonTogether(pose);
	}
}

void FaceDrawing::PutVictorTogether(const Pose& pose)
{
	const Expression& expression = pose.expression;
	Copy(upright_, face_.head);
	Copy(upright_, face_.mouths[expression.mouth]);  // with the whole lower part of his face
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayBothBrows(expression.brows);
	LayCigarette(pose);
	LayOver(upright_, face_.lips[expression.mouth]);
}

void FaceDrawing::PutJaneTogether(const Pose& pose)
{
	const Expression& expression = pose.expression;
	Copy(upright_, face_.head);
	for (const Earring& earring : face_.earrings)
		LayEarring(upright_, earring, pose.hanging.earringDegrees);
	LayOver(upright_, face_.skin);
	LayOver(upright_, face_.mouths[expression.mouth]);
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayBothBrows(expression.brows);
	LayOver(upright_, face_.front);
	LayOver(upright_, face_.flower);
}

void FaceDrawing::PutMarilynTogether(const Pose& pose)
{
	constexpr double kEarringsSwing = 0.8;  // of what the ends of her hair do
	const Expression& expression = pose.expression;
	for (const SwingingHair& end : face_.hairEnds)
		LayHair(upright_, end, pose.hanging.hairEndsDegrees);
	LayOver(upright_, face_.head);
	LayOver(upright_, face_.skin);
	LayOver(upright_, face_.mouths[expression.mouth]);
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayBothBrows(expression.brows);
	LayOver(upright_, face_.front);
	for (const Earring& earring : face_.earrings)
		LayEarring(upright_, earring, kEarringsSwing * pose.hanging.hairEndsDegrees);
	LayHair(upright_, face_.curl, pose.hanging.curlDegrees);
}

void FaceDrawing::PutPoliceTogether(const Pose& pose)
{
	const Expression& expression = pose.expression;
	const Brow& brows = expression.brows.right;
	Copy(upright_, face_.head);
	LayOver(upright_, face_.mouths[expression.mouth]);
	LayOver(upright_, face_.front);
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayOver(upright_, face_.brows[TurnIndex(brows)], 0, -brows.up);
	LayOver(upright_, face_.hats[TurnIndex(expression.brows.left)], 0, -HatHeight(pose));
}

void FaceDrawing::PutArmyTogether(const Pose& pose)
{
	const Expression& expression = pose.expression;
	const Brow& brows = expression.brows.right;
	const int helmetTurn = TurnIndex(expression.brows.left);
	const int helmetUp = HatHeight(pose);
	Copy(upright_, face_.helmetInsides[helmetTurn], 0, -helmetUp);
	LayStrap(upright_, face_.straps[0], pose.hanging.strapDegrees[0], helmetTurn, helmetUp);
	LayOver(upright_, face_.head);
	LayOver(upright_, face_.mouths[expression.mouth]);
	LayOver(upright_, face_.front);
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayOver(upright_, face_.brows[TurnIndex(brows)], 0, -brows.up);
	if (brows.up > kWrinklesFrom)
		LayOver(upright_, face_.wrinkles);
	LayCigarette(pose);
	LayStrap(upright_, face_.straps[1], pose.hanging.strapDegrees[1], helmetTurn, helmetUp);
	LayOver(upright_, face_.hats[helmetTurn], 0, -helmetUp);
}

void FaceDrawing::PutCommonTogether(const Pose& pose)
{
	const Expression& expression = pose.expression;
	Copy(upright_, face_.head);
	LayOver(upright_, face_.mouths[expression.mouth]);
	LayOver(upright_, face_.front);
	LayOver(upright_, face_.eyes[expression.eyes]);
	LayBothBrows(expression.brows);
}

void FaceDrawing::LayBothBrows(const Brows& brows)
{
	LayOver(upright_, face_.brows[TurnIndex(brows.left)], 0, -brows.left.up);
	LayOver(upright_, face_.brows[kBrowTurns + TurnIndex(brows.right)], 0, -brows.right.up);
}

void FaceDrawing::LayCigarette(const Pose& pose)
{
	const CigaretteRest& rest = face_.rests[pose.expression.mouth];
	const int angle = pose.hanging.cigaretteDegrees - kFirstCigaretteAngle;
	LayOver(upright_, face_.cigarettes[rest.hold * kCigaretteAngles + angle], rest.right, rest.down);
}

// ---------------------------------------------------------------- the picture

void FaceDrawing::Draw(const Pose& pose, std::vector<uint8_t>& seen)
{
	DrawBehindGlass(pose, behindGlass_);
	PutGlassInFront(behindGlass_, {}, seen);
}

void FaceDrawing::DrawBehindGlass(const Pose& pose, std::vector<uint8_t>& picture)
{
	const int offStep = pose.picture.offStep;
	picture.resize(static_cast<size_t>(kPictureSize) * kPictureSize * kBytesPerPoint);
	uint32_t* const points = reinterpret_cast<uint32_t*>(picture.data());
	if (offStep >= kFacelessStep)
	{
		DrawFacelessScreen(offStep, kPictureSize, points, look_);
		return;
	}
	PutHeadTogether(pose);
	neckerchief_.Hang(pose);
	smoke_.Draw(pose);
	DrawRows(pose, points);
	if (offStep >= 0)
		ShrinkPicture(picture, offStep, look_);
}

void FaceDrawing::DrawRows(const Pose& pose, uint32_t* picture)
{
	const LeaningHead head(upright_, face_.leanPoint, pose.head);
	const Sprite& smoke = smoke_.Drawing();
	const bool isFlawless = IsFlawless(pose.picture);
	uint16_t row[kPictureSize];
	for (int line = 0; line < kPictureSize; ++line)
	{
		const RowFault fault = isFlawless ? RowFault{line, 0, pose.picture.red, 1} : FaultOfRow(pose.picture, line);
		const int y = fault.sourceRow;
		memcpy(row, face_.wall + static_cast<size_t>(y) * kPictureSize, sizeof(row));
		head.LayOverRow(row, y);
		if (neckerchief_.Touches(y))
		{
			const uint16_t* neckerchief = neckerchief_.Row(y);
			LayOverRow(row, neckerchief, kPictureSize);
			head.LayOverNeckerchief(row, y, neckerchief);
		}
		if (y >= smoke.y && y < smoke.y + smoke.height)
			LayOverRow(row + smoke.x, smoke.points + static_cast<size_t>(y - smoke.y) * smoke.Stride(), smoke.width);
		const int16_t* grain = face_.grain + static_cast<size_t>(y) * kPictureSize;
		const uint32_t* colours = colours_.Table(fault.red);
		uint32_t* to = picture + static_cast<size_t>(line) * kPictureSize;
		if (isFlawless)
			ColourRow(row, grain, colours, to);
		else
			ColourFaultyRow(row, grain, colours, fault, to);
	}
}

void FaceDrawing::PutGlassInFront(const std::vector<uint8_t>& picture, const crt_glass::View& view,
                                  std::vector<uint8_t>& seen)
{
	seen.resize(BytesWithCopies(kPictureSize));
	crt_glass::PutBehindGlass(picture, seen.data(), kPictureSize, kPictureSize, crt_glass::kRobotScreen, view);
	MakeSmallerCopies(seen.data(), kPictureSize);
}

void FaceDrawing::DrawBigScreen(const Pose& pose, std::vector<uint8_t>& seen)
{
	DrawBigScreenBehindGlass(pose, behindGlass_);
	PutBigGlassInFront(behindGlass_, {}, seen);
}

void FaceDrawing::DrawBigScreenBehindGlass(const Pose& pose, std::vector<uint8_t>& picture)
{
	PutHeadTogether(pose);
	DrawOnBigScreen(face_, upright_, pose.head, look_, picture);
}

void FaceDrawing::PutBigGlassInFront(const std::vector<uint8_t>& picture, const crt_glass::View& view,
                                     std::vector<uint8_t>& seen) const
{
	face::PutBigGlassInFront(face_.bigScreen, picture, view, seen);
}

// ---------------------------------------------------------------- finished drawings

void FaceDrawing::HoldStill(Pose& pose, double secondsAhead) const
{
	pose.time = 0;
	pose.smoke.from = SmokeStart(face_, pose);
	pose.smoke.secondsAhead = secondsAhead;
	pose.smoke.trail.clear();
	if (face_.Smokes())
		pose.smoke.trail.push_back({0, pose.smoke.from});
}

void FaceDrawing::DrawPuff(const Pose& pose, SmokePuff& puff)
{
	smoke_.Draw(pose);
	smoke_.GetPuff(face_.grain, puff);
}
}
