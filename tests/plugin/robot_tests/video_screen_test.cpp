// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See video_screen_test.h. The screen is made up; so are the settings that say where its videos are.
#include "video_screen_test.h"

#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "screens/video_screen.h"
#include "shared/checks.h"
#include "shared/files.h"
#include "shared/picture.h"
#include "util/log.h"
#include "util/paths.h"

#include <windows.h>

namespace
{
	using namespace made_up_game;

	constexpr const char* kPicture = "textures\\test\\Some_Screen.dds";
	constexpr const char* kVoiceFolder = "SomebodyElse";
	constexpr const char* kLineWithoutVideo = "somebody_somewhere_00000001_1";
	constexpr TextureSize kSize = {1024, 512, 1};

	// The colours of the game's picture: blue on the left, red on the right.
	constexpr uint16_t kBlue565 = 0x001F;
	constexpr uint16_t kRed565 = 0xF800;

	void PaintHalves(IDirect3DTexture9* texture)
	{
		// a block of DXT1 has 4 x 4 points and 8 bytes: two colours, and which point has which
		constexpr int kBlockPoints = 4;
		constexpr int kColumns = kSize.width / kBlockPoints;
		constexpr int kRows = kSize.height / kBlockPoints;
		D3DLOCKED_RECT locked;
		texture->LockRect(0, &locked, nullptr, 0);
		for (int row = 0; row < kRows; ++row)
		{
			auto* block = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(locked.pBits) + row * locked.Pitch);
			for (int column = 0; column < kColumns; ++column, block += 4)
			{
				block[0] = column < kColumns / 2 ? kBlue565 : kRed565;
				block[1] = 0;
				block[2] = 0;
				block[3] = 0;
			}
		}
		texture->UnlockRect(0);
	}

	class VideoScreenTest
	{
	public:
		explicit VideoScreenTest(const VideosForTest& videos);
		void Run();

	private:
		void FindFolders();
		void WaitWithoutLine();
		void SayLine();
		void UnloadScreen();
		void SayLineAgain();

		PlayingSound* Say(const std::string& line, VoiceState state = VoiceState::kHeard);
		void CheckWaiting(const char* whenThereIsIdle, const char* otherwise) const;
		bool HasIdle() const;

		Game game_;
		Graphics graphics_;
		GameTexture picture_{graphics_, kPicture, kSize};
		OwnSettings settings_{BesideProgram(L"ScreenPresence.ini"), L"settings.ini"};
		const VideosForTest videos_;
		const std::string line_;
		const bool hasIdle_;
		// neither may ever be destroyed, and the first one keeps what describes it
		const VideoScreenInfo& info_;
		VideoScreen& screen_;
		Frames frames_{[this] { screen_.Frame(); }};
	};

	VideoScreenTest::VideoScreenTest(const VideosForTest& videos) :
		videos_(videos), line_(Narrow(videos.line)), hasIdle_(HasIdle()),
		info_(*new VideoScreenInfo{"test", "some_screen.dds", L"TestClipDir", "\\somebodyelse\\", videos.isRightHalf}),
		screen_(*new VideoScreen(info_))
	{
		PaintHalves(picture_.Original());
		ListTextures({&picture_});
	}

	void VideoScreenTest::Run()
	{
		FindFolders();
		WaitWithoutLine();
		SayLine();
		UnloadScreen();
		SayLineAgain();
		frames_.TellDurations();
	}

	// Whether there is a video for when nobody talks: then he is always there.
	bool VideoScreenTest::HasIdle() const
	{
		return GetFileAttributesW((videos_.folder + L"\\_idle.mp4").c_str()) != INVALID_FILE_ATTRIBUTES;
	}

	PlayingSound* VideoScreenTest::Say(const std::string& line, VoiceState state)
	{
		return game_.audio.Start(VoicePath(kVoiceFolder, line), state);
	}

	void VideoScreenTest::CheckWaiting(const char* whenThereIsIdle, const char* otherwise) const
	{
		Check(picture_.ShowsOriginal() != hasIdle_, hasIdle_ ? whenThereIsIdle : otherwise);
	}

	void VideoScreenTest::FindFolders()
	{
		const std::wstring plugins = FolderOf(nullptr);
		const std::wstring nvse = plugins.substr(0, plugins.find_last_of(L'\\'));
		const std::wstring data = nvse.substr(0, nvse.find_last_of(L'\\'));
		const std::wstring empty = FolderWithoutVideos();
		settings_.Set(L"TestClipDir", videos_.folder);
		settings_.Set(L"TestEmptyDir", empty);
		settings_.Set(L"TestShortDir", L"Some\\Folder");
		Check(FolderFromSettings(L"TestShortDir") == data + L"\\Some\\Folder",
		      "a folder without a drive is meant from Data on");
		Check(FolderFromSettings(L"TestEmptyDir") == empty && FolderFromSettings(L"TestNoSuchDir").empty(),
		      "a whole path stays as it is, and nothing stays nothing");
	}

	void VideoScreenTest::WaitWithoutLine()
	{
		static const VideoScreenInfo kWithoutVideos = {
			"none", "some_screen.dds", L"TestEmptyDir", "\\somebodyelse\\", videos_.isRightHalf};
		VideoScreen& other = *new VideoScreen(kWithoutVideos);
		PlayingSound* voice = Say(line_);
		Frames([&other] { other.Frame(); }).Run(0.6);
		Check(picture_.ShowsOriginal(), "a folder without clips: nothing happens");
		game_.audio.End(voice);
		frames_.Run(0.6);
		CheckWaiting("nobody talks: he waits in his idle",
		             "nobody talks and there is no idle: the game's picture stays");
		voice = Say(kLineWithoutVideo);
		frames_.Run(0.6);
		CheckWaiting("a line without a clip: he goes on waiting", "a line without a clip: the game's picture stays");
		game_.audio.End(voice);
	}

	void VideoScreenTest::SayLine()
	{
		PlayingSound* voice = Say(line_, VoiceState::kListed);
		frames_.Run(0.4);
		voice->SetState(VoiceState::kHeard);
		frames_.Run(1.5);
		Picture seen;
		ReadTexture(picture_.Shown(), 0, seen);
		const auto at = [&seen](double x, double y) {
			return seen.At(static_cast<int>(x * seen.width), static_cast<int>(y * seen.height));
		};
		const uint8_t* left = at(0.2, 0.5);
		const uint8_t* face = at(videos_.isRightHalf ? 0.74 : 0.48, 0.32);  // the middle of it
		Tell("%dx%d; left %02X%02X%02X, his face %02X%02X%02X", seen.width, seen.height, left[kRed], left[kGreen],
		     left[kBlue], face[kRed], face[kGreen], face[kBlue]);
		Check(!picture_.ShowsOriginal() && face[kGreen] > 60 && face[kRed] < 200,
		      "his line: his clip is on the screen");
		const bool isLeftBlue = left[kBlue] == 255 && left[kGreen] == 0 && left[kRed] == 0;
		Check(!videos_.isRightHalf || isLeftBlue, "half: the left half is still the game's own");
		frames_.Run(videos_.lineSeconds - 1.4);
		game_.audio.End(voice);
		frames_.Run(4);
		Check(!picture_.ShowsOriginal(), "after the line he waits");
	}

	// The player has left, and the game has unloaded the texture.
	void VideoScreenTest::UnloadScreen()
	{
		ListTextures({});
		frames_.Run(4);
		if (!picture_.ShowsOriginal())
			Tell("(the unloaded picture still held ours)");
		ListTextures({&picture_});
		picture_.LoadAgain();
		frames_.Run(0.6);
		CheckWaiting("back again: he waits there", "back again: the game's picture until he talks");
	}

	void VideoScreenTest::SayLineAgain()
	{
		PlayingSound* voice = Say(line_);
		frames_.Run(1);
		Check(!picture_.ShowsOriginal(), "he talks again: his clip");
		game_.audio.End(voice);
		screen_.Leave("game load/exit");
		Check(picture_.ShowsOriginal(), "loading a save: the game's picture is back");
	}
}

void TestVideoScreen(const VideosForTest& videos)
{
	static VideoScreenTest test(videos);
	test.Run();
}
