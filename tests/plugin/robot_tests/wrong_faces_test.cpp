// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See wrong_faces_test.h. Whose face a screen shows is found out by comparing it with a drawing of each. The steps
// follow each other in one scene.
#include "wrong_faces_test.h"

#include "face_artist.h"
#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "made_up_game/made_up_time.h"
#include "made_up_game/magic_effects.h"
#include "made_up_game/robot.h"
#include "plugin_insides.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/picture.h"
#include "test_settings.h"

#include <array>

namespace
{
	using namespace made_up_game;

	constexpr float kEast = -2600;
	constexpr TextureSize kGameSize = {256, 256, 9};
	constexpr double kQuiteDifferent = 30;  // no face at all, or one that slips

	enum Who
	{
		kVictor,
		kJane,
		kMarilyn,
		kNobody
	};

	// One of the robots, the picture that belongs to it, and how its face looks.
	struct Somebody
	{
		Somebody(uint32_t id, const char* path, const wchar_t* faceFile, Game& game, const Graphics& graphics) :
			picture(graphics, path, kGameSize), robot(id, game.room, &picture)
		{
			FaceArtist artist(faceFile);
			face::Pose pose;
			pose.expression = artist.Manners().calm;
			drawn = artist.Draw(pose);
			robot.MoveTo(kEast);
			game.Add(robot.actor);
		}

		GameTexture picture;
		Robot robot;
		Picture drawn;
	};

	class WrongFacesTest
	{
	public:
		WrongFacesTest()
		{
			game_.actors.Set({&victor_.robot.actor, &jane_.robot.actor, &marilyn_.robot.actor});
			ReadSettingsWithoutGlass();
			AnnounceDataLoaded();
			game_.player.MoveTo(kEast + 100);
		}

		void Run()
		{
			KeepOwnPictures();
			CoverVictor();
			SnowAfterPulse();
			LeaveAndReturn();
			LoadSave();
			SwitchOff();
			GetOwnPictureLate();
			KeepOtherPicture();
			GiveUp();
		}

	private:
		void KeepOwnPictures();
		void CoverVictor();
		void SnowAfterPulse();
		void LeaveAndReturn();
		void LoadSave();
		void SwitchOff();
		void GetOwnPictureLate();
		void KeepOtherPicture();
		void GiveUp();

		// Another mod's model: both have Victor on their screens, and their own pictures aren't loaded at all.
		void PutVictorOnBoth()
		{
			jane_.robot.shader.SetTexture(victor_.picture);
			marilyn_.robot.shader.SetTexture(victor_.picture);
			ListTextures({&victor_.picture});
		}

		// Whose face is on the screen of this robot.
		Who Shown(const Somebody& somebody) const
		{
			Picture seen;
			if (!ReadTexture(somebody.robot.shader.Shown(), 1, seen))
				return kNobody;
			const std::array<const Somebody*, 3> all = {&victor_, &jane_, &marilyn_};
			double least = kQuiteDifferent;
			Who who = kNobody;
			for (size_t i = 0; i < all.size(); ++i)
			{
				const double difference = Difference(seen, all[i]->drawn, kGreen, 4);
				if (difference < least)
				{
					least = difference;
					who = static_cast<Who>(i);
				}
			}
			return who;
		}
		bool AllShowTheirOwn() const
		{
			return Shown(victor_) == kVictor && Shown(jane_) == kJane && Shown(marilyn_) == kMarilyn;
		}
		bool BothHaveVictorsTexture() const
		{
			return jane_.robot.shader.Texture() == &victor_.picture && marilyn_.robot.shader.Texture() == &victor_.picture;
		}

		Game game_;
		Graphics graphics_;
		MagicEffects magic_;  // before the plugin is told that the data is loaded
		Somebody victor_{0x00157262, "textures\\creatures\\securitron\\Victor_Neutral.dds",
		                 L"ScreenPresence_Victor.dat", game_, graphics_};
		Somebody jane_{0x00116A52, "textures\\creatures\\securitron\\jane_Neutral.dds",
		               L"ScreenPresence_Jane.dat", game_, graphics_};
		Somebody marilyn_{0x00116A51, "textures\\creatures\\securitron\\marilyn_Neutral.dds",
		                  L"ScreenPresence_Marilyn.dat", game_, graphics_};
		GameTexture other_{graphics_, "textures\\creatures\\securitron\\somebody_Neutral.dds", kGameSize};
		Frames frames_;
	};

	void WrongFacesTest::KeepOwnPictures()
	{
		ListTextures({&victor_.picture, &jane_.picture, &marilyn_.picture});
		frames_.Run(2);
		Check(AllShowTheirOwn() && jane_.robot.shader.Texture() == &jane_.picture &&
		          marilyn_.robot.shader.Texture() == &marilyn_.picture,
		      "in the game as it is: each has a face of its own, on the game's own texture");
		AnnounceLoading();
	}

	void WrongFacesTest::CoverVictor()
	{
		PutVictorOnBoth();
		frames_.Run(2);
		Check(AllShowTheirOwn(), "another mod has put Victor on both of their screens: each still shows its own face");
		g_config.victor = false;
		frames_.Run(1);
		Check(victor_.picture.ShowsOriginal() && Shown(jane_) == kJane && Shown(marilyn_) == kMarilyn,
		      "also when Victor's own face is switched off");
		g_config.victor = true;
		frames_.Run(1.5);
	}

	void WrongFacesTest::SnowAfterPulse()
	{
		magic_.Hit(jane_.robot.actor, magic_.pulse);
		frames_.Run(0.3);
		const bool snows = insides::IsSnowOrDarkGlass(jane_.robot.shader.Shown()) && Shown(marilyn_) == kMarilyn;
		bool wasVictor = false;
		for (int i = 0; i < 40; ++i)
		{
			frames_.Run(0.05);
			wasVictor = wasVictor || Shown(jane_) == kVictor;
		}
		frames_.Run(1.5);
		Check(snows && !wasVictor && AllShowTheirOwn(), "a pulse: snow, and then her own face again, never Victor's");
	}

	void WrongFacesTest::LeaveAndReturn()
	{
		game_.player.MoveTo(kEast + 9000);
		frames_.Run(6);
		Check(BothHaveVictorsTexture(), "the player is gone: the game has its texture back");
		game_.player.MoveTo(kEast + 100);
		frames_.Run(2);
		Check(AllShowTheirOwn(), "and is back: their own faces");
	}

	void WrongFacesTest::LoadSave()
	{
		AnnounceLoading();
		Check(BothHaveVictorsTexture(), "loading a save: the game has its texture back");
		frames_.Run(2);
		Check(AllShowTheirOwn(), "and after it their own faces");
	}

	void WrongFacesTest::SwitchOff()
	{
		g_config.jane = false;
		frames_.Run(0.5);
		Check(jane_.robot.shader.Texture() == &victor_.picture && Shown(marilyn_) == kMarilyn,
		      "Jane is switched off in the menu: she has what the game gives her, and nobody else has changed");
		g_config.jane = true;
		frames_.Run(2);
	}

	// The other mod's script has run: that takes a moment in the game as well.
	void WrongFacesTest::GetOwnPictureLate()
	{
		AnnounceLoading();
		PutVictorOnBoth();
		const uint32_t holders = victor_.picture.Holders();
		frames_.Run(0.6);
		jane_.robot.shader.SetTexture(jane_.picture);
		marilyn_.robot.shader.SetTexture(marilyn_.picture);
		ListTextures({&victor_.picture, &jane_.picture, &marilyn_.picture});
		frames_.Run(3);
		Check(AllShowTheirOwn() && jane_.robot.shader.Texture() == &jane_.picture,
		      "a script gives them their own pictures: those are used");
		Check(victor_.picture.Holders() == holders - 2, "and nobody holds on to Victor's texture for them");
	}

	void WrongFacesTest::KeepOtherPicture()
	{
		AnnounceLoading();
		jane_.robot.shader.SetTexture(other_);
		ListTextures({&victor_.picture, &marilyn_.picture, &other_});
		frames_.Run(2);
		Check(jane_.robot.shader.Texture() == &other_ && other_.ShowsOriginal() && Shown(marilyn_) == kMarilyn,
		      "somebody has given Jane a picture that isn't Victor's: it stays");
	}

	// A script that puts Victor there in every frame, after the plugin has had its turn.
	void WrongFacesTest::GiveUp()
	{
		AnnounceLoading();
		PutVictorOnBoth();
		frames_.Run(2);
		int changes = 0;
		bool wasGame = false;
		frames_.afterFrame = [&] {
			const bool isGame = jane_.robot.shader.Texture() == &victor_.picture;
			changes += isGame != wasGame;
			wasGame = isGame;
			jane_.robot.shader.SetTexture(victor_.picture);
		};
		frames_.Run(3);
		frames_.afterFrame = nullptr;
		frames_.Run(3);
		Tell("Jane's picture changes %d times in 3 s", changes);
		Check(changes < 10 && Shown(jane_) == kVictor && Shown(marilyn_) == kMarilyn,
		      "a script puts Victor back again and again: he stays, and the screen doesn't flicker");
		AnnounceLoading();
		frames_.Run(2);
		Check(AllShowTheirOwn(), "after loading a save it is tried once more");
	}
}

void TestWrongFaces()
{
	static WrongFacesTest test;
	test.Run();
}
