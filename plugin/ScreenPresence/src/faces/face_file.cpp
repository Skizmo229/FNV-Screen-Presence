// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See face_file.h. The parts lie one after the other without a table of contents, so there is one function for each
// kind of file that takes them in their order. Numbers and drawings are used where they lie in memory. Whatever they
// could break in the drawing is checked here once: places outside the picture, drawings that don't exist, an end that
// is too early.
#include "face_file.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace face
{
namespace
{
	constexpr size_t kMagicSize = 8;
	constexpr uint32_t kMostSteps = 100000;  // of a line
	constexpr int kMostRest = 99;            // points that a cigarette goes along with the lips
	constexpr int kMostBigScreenSize = 4096;
	constexpr int kBigScreenMultiple = 8;    // its size is divided three times for its smaller copies

	// The first number after the points of a common face: how he behaves.
	const Manners* const kCommonManners[] = {&kFriendly, &kYesMan, &kNeurotic, &kBroken};
	// The bits of the second one: what else the file holds.
	constexpr uint32_t kHasSteam = 1;
	constexpr uint32_t kHasBigScreen = 2;

	typedef std::shared_ptr<const std::vector<uint8_t>> Bytes;

	Bytes ReadBytes(const std::wstring& path)
	{
		FILE* file = _wfopen(path.c_str(), L"rb");
		if (!file)
			return nullptr;
		fseek(file, 0, SEEK_END);
		const long size = ftell(file);
		fseek(file, 0, SEEK_SET);
		const auto bytes = std::make_shared<std::vector<uint8_t>>(size > 0 ? size : 0);
		const bool isRead = !bytes->empty() && fread(bytes->data(), 1, bytes->size(), file) == bytes->size();
		fclose(file);
		return isRead ? bytes : nullptr;
	}

	// The same bytes for everybody who has that file open: several robots show the same face, and each of them is drawn
	// on a thread of its own.
	Bytes SharedBytes(const std::wstring& path)
	{
		struct OpenFile
		{
			std::wstring path;
			std::weak_ptr<const std::vector<uint8_t>> bytes;
		};
		static std::mutex mutex;
		static std::vector<OpenFile> openFiles;
		std::lock_guard<std::mutex> lock(mutex);
		for (const OpenFile& file : openFiles)
			if (file.path == path)
				if (Bytes bytes = file.bytes.lock())
					return bytes;
		const Bytes bytes = ReadBytes(path);
		if (!bytes)
			return nullptr;
		const auto isClosed = [](const OpenFile& file) { return file.bytes.expired(); };
		openFiles.erase(std::remove_if(openFiles.begin(), openFiles.end(), isClosed), openFiles.end());
		openFiles.push_back({path, bytes});
		return bytes;
	}

	// Takes one thing after the other from the file. Once something is missing or wrong it fails for good, so the
	// functions that use it needn't look after every step.
	class Reader
	{
	public:
		explicit Reader(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}

		bool IsFine() const { return isFine_; }

		void Require(bool condition) { isFine_ = isFine_ && condition; }

		// The next `count` things of that type, where they lie; null if the file ends before that.
		template <class T>
		const T* Take(size_t count)
		{
			Require(count * sizeof(T) <= bytes_.size() - at_);
			if (!isFine_)
				return nullptr;
			const T* things = reinterpret_cast<const T*>(bytes_.data() + at_);
			at_ += count * sizeof(T);
			return things;
		}

		void TakePoint(Point& point)
		{
			if (const float* place = Take<float>(2))
				point = {place[0], place[1]};
		}

		// A point that has to be within the picture.
		void TakePointInPicture(Point& point)
		{
			TakePoint(point);
			Require(point.x > 0 && point.x < kPictureSize && point.y > 0 && point.y < kPictureSize);
		}

		void TakeSprite(Sprite& sprite, bool mayBeEmpty = false)
		{
			const int* place = Take<int>(4);  // x, y, width, height
			if (!place || (mayBeEmpty && !place[2] && !place[3]))
				return;
			Require(place[0] >= 0 && place[1] >= 0 && place[2] > 0 && place[3] > 0 &&
			        place[2] <= kPictureSize - place[0] && place[3] <= kPictureSize - place[1]);
			if (!isFine_)
				return;
			const size_t numbers = static_cast<size_t>(place[2]) * place[3] * kNumbersPerPoint;
			sprite = {place[0], place[1], place[2], place[3], Take<uint16_t>(numbers)};
		}

		template <size_t kCount>
		void TakeSprites(Sprite (&sprites)[kCount], size_t count = kCount, bool mayBeEmpty = false)
		{
			for (size_t i = 0; i < count; ++i)
				TakeSprite(sprites[i], mayBeEmpty);
		}

	private:
		const std::vector<uint8_t>& bytes_;
		size_t at_ = 0;
		bool isFine_ = true;
	};

	// ---- the parts, in the order of each kind of file

	void ReadVictor(Reader& reader, FaceFile& face)
	{
		reader.TakeSprite(face.neckerchief);
		reader.TakeSprite(face.head);
		for (int i = 0; i < kMouthCount; ++i)
		{
			reader.TakeSprite(face.mouths[i]);
			reader.TakeSprite(face.lips[i], true);
		}
		reader.TakeSprites(face.eyes);
		reader.TakeSprites(face.brows);
		reader.TakeSprites(face.cigarettes);
		if (const CigaretteRest* rests = reader.Take<CigaretteRest>(kMouthCount))
			memcpy(face.rests, rests, sizeof(face.rests));
	}

	void ReadJane(Reader& reader, FaceFile& face)
	{
		reader.TakePoint(face.leanPoint);
		reader.TakeSprite(face.head);
		for (Earring& earring : face.earrings)
		{
			reader.TakePoint(earring.hook);
			reader.TakeSprite(earring.sprite);
		}
		reader.TakeSprite(face.skin);
		reader.TakeSprite(face.front);
		reader.TakeSprite(face.flower);
		reader.TakeSprites(face.mouths);
		reader.TakeSprites(face.eyes);
		reader.TakeSprites(face.brows);
	}

	void ReadMarilyn(Reader& reader, FaceFile& face)
	{
		reader.TakePoint(face.leanPoint);
		const auto take = [&reader](Point& hook, Sprite& sprite) {
			reader.TakePointInPicture(hook);
			reader.TakeSprite(sprite);
		};
		for (SwingingHair& end : face.hairEnds)
			take(end.hook, end.sprite);
		for (Earring& earring : face.earrings)
			take(earring.hook, earring.sprite);
		take(face.curl.hook, face.curl.sprite);
		reader.TakeSprite(face.head);
		reader.TakeSprite(face.skin);
		reader.TakeSprite(face.front);
		reader.TakeSprites(face.mouths);
		reader.TakeSprites(face.eyes);
		reader.TakeSprites(face.brows);
	}

	void ReadPolice(Reader& reader, FaceFile& face)
	{
		reader.TakePoint(face.leanPoint);
		reader.TakeSprite(face.head);
		reader.TakeSprite(face.front);
		reader.TakeSprites(face.mouths);
		reader.TakeSprites(face.eyes);
		reader.TakeSprites(face.brows, kBrowTurns);
		reader.TakeSprites(face.hats);
	}

	void ReadArmy(Reader& reader, FaceFile& face)
	{
		reader.TakePoint(face.leanPoint);
		reader.TakeSprite(face.head);
		reader.TakeSprite(face.front);
		for (ChinStrap& strap : face.straps)
		{
			for (Point& hook : strap.hookOnHelmet)
				reader.TakePointInPicture(hook);
			reader.TakePointInPicture(strap.hook);
			reader.TakeSprite(strap.sprite);
		}
		reader.TakePointInPicture(face.cigaretteHold);
		reader.TakePointInPicture(face.cigaretteEnd);
		reader.TakeSprites(face.mouths);
		reader.TakeSprites(face.eyes);
		reader.TakeSprites(face.brows, kBrowTurns);
		reader.TakeSprite(face.wrinkles);
		reader.TakeSprites(face.hats);
		reader.TakeSprites(face.helmetInsides);
		reader.TakeSprites(face.cigarettes, kCigaretteAngles);
		if (const CigaretteRest* rests = reader.Take<CigaretteRest>(kMouthCount))
			memcpy(face.rests, rests, sizeof(face.rests));
	}

	void ReadBigScreen(Reader& reader, BigScreen& screen)
	{
		const int* size = reader.Take<int>(2);
		if (!size)
			return;
		screen.width = size[0];
		screen.height = size[1];
		for (const int length : {screen.width, screen.height})
			reader.Require(length > 0 && length <= kMostBigScreenSize && length % kBigScreenMultiple == 0);
		reader.TakePoint(screen.middleOnIt);
		if (const float* numbers = reader.Take<float>(2))
		{
			screen.size = numbers[0];
			screen.sameTone = numbers[1];
			reader.Require(numbers[0] > 0.1 && numbers[1] > 1);
		}
		reader.TakePoint(screen.middleOfFace);
		if (reader.IsFine())
			screen.picture = reader.Take<uint8_t>(static_cast<size_t>(screen.width) * screen.height * 3);
	}

	// All of its parts may be empty.
	void ReadCommon(Reader& reader, FaceFile& face)
	{
		reader.TakePoint(face.leanPoint);
		reader.TakePoint(face.cigaretteEnd);  // where steam rises
		face.cigaretteHold = face.cigaretteEnd;
		const uint32_t* numbers = reader.Take<uint32_t>(2);
		if (!numbers)
			return;
		reader.Require(numbers[0] < _countof(kCommonManners));
		if (!reader.IsFine())
			return;
		face.manners = kCommonManners[numbers[0]];
		face.steams = (numbers[1] & kHasSteam) != 0;
		face.hasBigScreen = (numbers[1] & kHasBigScreen) != 0;
		reader.TakeSprite(face.head, true);
		reader.TakeSprite(face.front, true);
		reader.TakeSprites(face.mouths, kMouthCount, true);
		reader.TakeSprites(face.eyes, kEyesCount, true);
		reader.TakeSprites(face.brows, 2 * kBrowTurns, true);
		if (face.hasBigScreen)
			ReadBigScreen(reader, face.bigScreen);
	}

	// ---- the lines

	bool IsBrow(int up, int turn)
	{
		return up >= kLowestBrow && up <= kHighestBrow && abs(turn) <= kMostBrowTurn;
	}

	bool IsStep(const LineStep& step)
	{
		return step.mouth < kMouthCount && step.eyes < kEyesCount && IsBrow(step.leftBrowUp, step.leftBrowTurn) &&
		       IsBrow(step.rightBrowUp, step.rightBrowTurn);
	}

	void ReadLines(Reader& reader, FaceFile& face)
	{
		const uint32_t* count = reader.Take<uint32_t>(1);
		for (uint32_t i = 0; count && i < *count && reader.IsFine(); ++i)
		{
			const SpokenLine* line = reader.Take<SpokenLine>(1);
			if (!line)
				return;
			reader.Require(!line->voiceFile[sizeof(line->voiceFile) - 1] && line->stepCount &&
			               line->stepCount <= kMostSteps);
			const LineStep* steps = reader.IsFine() ? reader.Take<LineStep>(line->stepCount) : nullptr;
			if (!steps)
				return;
			reader.Require(std::all_of(steps, steps + line->stepCount, IsStep));
			face.lines.push_back(line);
		}
	}

	bool IsRest(const CigaretteRest& rest, int holds)
	{
		return rest.hold >= 0 && rest.hold < holds && abs(rest.right) <= kMostRest && abs(rest.down) <= kMostRest;
	}

	struct FileFormat
	{
		char magic[kMagicSize + 1];
		FaceKind kind;
		const Manners* manners;
		void (*readParts)(Reader& reader, FaceFile& face);
		bool hasAlertColours = false;
	};
	const FileFormat kFormats[] = {
		{"VICTOR03", FaceKind::kVictor, &kFriendly, ReadVictor},
		{"JANE0002", FaceKind::kJane, &kFriendly, ReadJane},
		{"MARILYN2", FaceKind::kMarilyn, &kHostess, ReadMarilyn, true},
		{"POLICE02", FaceKind::kPolice, &kOfficial, ReadPolice},
		{"ARMY0002", FaceKind::kArmy, &kSoldier, ReadArmy},
		{"FACE0002", FaceKind::kCommon, &kFriendly, ReadCommon, true},
	};
}

bool ReadFaceFile(const std::wstring& path, FaceFile& face)
{
	face = FaceFile{};
	face.bytes = SharedBytes(path);
	if (!face.bytes)
		return false;
	Reader reader(*face.bytes);
	const char* magic = reader.Take<char>(kMagicSize);
	const FileFormat* format = nullptr;
	for (const FileFormat& known : kFormats)
		if (magic && !memcmp(magic, known.magic, kMagicSize))
			format = &known;
	if (!format)
		return false;
	face.kind = format->kind;
	face.manners = format->manners;
	face.colours = reader.Take<float>(kToneCount * 3);
	if (format->hasAlertColours)
		face.alertColours = reader.Take<float>(kToneCount * 3);
	face.wall = reader.Take<uint16_t>(kPictureSize * kPictureSize);
	face.grain = reader.Take<int16_t>(kPictureSize * kPictureSize);
	format->readParts(reader, face);
	const int holds = face.kind == FaceKind::kArmy ? 1 : kCigaretteHolds;
	for (const CigaretteRest& rest : face.rests)
		reader.Require(IsRest(rest, holds));
	ReadLines(reader, face);
	return reader.IsFine();
}

const SpokenLine* FaceFile::FindLine(const char* voiceFile) const
{
	for (const SpokenLine* line : lines)
		if (!strcmp(line->voiceFile, voiceFile))
			return line;
	return nullptr;
}

bool FaceFile::Smokes() const
{
	return kind == FaceKind::kVictor || kind == FaceKind::kArmy || steams;
}
}
