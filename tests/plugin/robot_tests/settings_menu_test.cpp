// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings menu in the game: what is changed there counts at once, and gets into ScreenPresence.ini without
// disturbing anything else in it. Both files are copies of the real ones, and the menu's is written as MCM Extender
// writes it.
#include "life_test.h"

#include "screen_presence.h"
#include "seen_colour.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"
#include "test_settings.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace
{
	using namespace made_up_game;
	using MenuValues = std::map<std::string, double>;

	constexpr size_t kSettingsInMenu = 101;  // three of them for each custom colour
	constexpr uint32_t kPlaysInMenus = 0x121;

	// A text in which something is replaced, once. If it isn't there, the result is something that no check expects.
	std::string Replaced(std::string text, const std::string& from, const std::string& to)
	{
		const size_t place = text.find(from);
		if (place == std::string::npos)
			return "not there: " + from;
		return text.replace(place, from.size(), to);
	}

	std::string WithoutSpaces(std::string text)
	{
		text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
		return text;
	}

	MenuValues ReadValues(const std::string& text)
	{
		MenuValues values;
		size_t begin = text.find('\n') + 1;  // behind the name of the section
		while (begin < text.size())
		{
			const size_t end = (std::min)(text.find('\n', begin), text.size());
			const std::string line = text.substr(begin, end - begin);
			const size_t equals = line.find('=');
			if (equals != std::string::npos)
				values[line.substr(0, equals)] = atof(line.c_str() + equals + 1);
			begin = end + 1;
		}
		return values;
	}

	// The pause menu closes, or a script of ours saves what has just been changed: MCM Extender writes all values.
	// sirenChoices: how often a siren has been chosen, which a script of ours writes.
	void CloseMenu(const std::wstring& path, const MenuValues& values, int sirenChoices = 0)
	{
		constexpr DWORD kUntilTimeOfFileChangesMs = 20;
		std::string text = "[ScreenPresence]\r\n";
		for (const auto& [name, value] : values)
			text += name + " = " + std::to_string(value) + "\r\n";
		if (sirenChoices)
			text += "[Menu]\r\nSirenChosen = " + std::to_string(sirenChoices) + "\r\n";
		Sleep(kUntilTimeOfFileChangesMs);
		WriteText(path, text);
	}

	class MenuTest
	{
	public:
		explicit MenuTest(LifeScene& scene) :
			scene_(scene), face_(scene.kind.isOn == &Config::police ? "Police" : "Army"),
			valuesPath_(TestFolder() + L"\\menu_values.ini")
		{
		}

		void Run()
		{
			Start();
			CloseUnchanged();
			SwitchFaceOff();
			ChangeSeveral();
			MakeAsLightAsBefore();
			ChangeColour();
			ChooseSiren();
			g_settingsMenu = SettingsMenu{};
		}

	private:
		void Start();
		void CloseUnchanged();
		void SwitchFaceOff();
		void ChangeSeveral();
		void MakeAsLightAsBefore();
		void ChangeColour();
		void ChooseSiren();
		std::string TakeSirens();

		std::string SettingsText() const { return ReadText(settings_.Path()); }

		LifeScene& scene_;
		const std::string face_;  // how the settings call these robots
		OwnSettings settings_{DeliveredSettings(), L"menu_settings.ini"};
		const std::wstring valuesPath_;
		std::string byHand_;      // the settings file as its owner has changed it
		MenuValues menu_;
		double brightness_ = 0;   // of a screen, at first
	};

	void MenuTest::Start()
	{
		byHand_ = Replaced(SettingsText(), "GlitchFrom=16", "GlitchFrom=12");
		byHand_ = Replaced(byHand_, "SirenSounds=6", "SirenSounds=37");
		byHand_ = Replaced(byHand_, "CrtGlass=100", "CrtGlass=0");
		byHand_ = Replaced(byHand_, "BigScreenGlass=100", "BigScreenGlass=0");
		byHand_ = Replaced(byHand_, "\nScanLines=50", "\nScanLines=0");
		byHand_ = Replaced(byHand_, "BigScreenScanLines=50", "BigScreenScanLines=0");
		WriteText(settings_.Path(), byHand_);
		WriteText(valuesPath_, ReadText(DeliveredMenuValues()));
		LoadConfig();
		g_settingsMenu.Open(settings_.Path(), valuesPath_);
		const std::string values = WithoutSpaces(ReadText(valuesPath_));
		const auto has = [&values](const char* line) { return values.find(line) != std::string::npos; };
		Check(has("GlitchFrom=12") && has("SirenSounds=2") && has("Victor=1") && SettingsText() == byHand_ &&
		          g_config.glitchFrom == 12,
		      "the menu: when the game starts it gets what the ini says, and the ini stays as it is");
		menu_ = ReadValues(values);
	}

	void MenuTest::CloseUnchanged()
	{
		scene_.Run(2);
		CloseMenu(valuesPath_, menu_);
		scene_.Run(0.7);
		Tell("%zu settings in the menu", menu_.size());
		Check(menu_.size() == kSettingsInMenu && SettingsText() == byHand_ && !scene_.HasGameTexture(0) &&
		          !scene_.HasGameTexture(2),
		      "it closes and nothing was changed: nothing happens");
		brightness_ = scene_.BrightnessOf(0);
	}

	void MenuTest::SwitchFaceOff()
	{
		menu_[face_] = 0;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(0.7);
		Check(scene_.AllShowGamePicture() && !(g_config.*scene_.kind.isOn) &&
		          SettingsText() == Replaced(byHand_, "\n" + face_ + "=1", "\n" + face_ + "=0"),
		      "these faces are switched off: at once the game's own picture, and in the ini only that value changes");
		scene_.Run(1);
	}

	void MenuTest::ChangeSeveral()
	{
		menu_[face_] = 1;
		menu_[face_ + "Brightness"] = 60;
		menu_["GlitchFrom"] = 100;
		menu_["GlitchTo"] = 200;
		menu_["SirenSounds"] = 0;
		menu_["SirenVolume"] = 50;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		const double darker = scene_.BrightnessOf(0);
		Tell("how light his picture is: %.0f, with 60 %% %.0f", brightness_, darker);
		Check(!scene_.HasGameTexture(0) && !scene_.HasGameTexture(2) && darker < 0.75 * brightness_ &&
		          darker > 0.45 * brightness_,
		      "on again and darker: their faces are back, as dark as that");
		std::string expected = Replaced(byHand_, face_ + "Brightness=100", face_ + "Brightness=60");
		expected = Replaced(expected, "GlitchFrom=12", "GlitchFrom=100");
		expected = Replaced(expected, "GlitchTo=24", "GlitchTo=200");
		expected = Replaced(expected, "SirenSounds=37", "SirenSounds=1");
		expected = Replaced(expected, "SirenVolume=100", "SirenVolume=50");
		Check(SettingsText() == expected && g_config.glitchFrom == 100 && g_config.glitchTo == 200 &&
		          g_config.sirenSounds == "1" && g_config.sirenVolume == 50,
		      "several at once: all of them count, and the ini's comments and all other values are still there");
	}

	void MenuTest::MakeAsLightAsBefore()
	{
		menu_[face_ + "Brightness"] = 100;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		Check(fabs(scene_.BrightnessOf(0) - brightness_) < 0.12 * brightness_, "and as light as before");
	}

	// While the menu is still open: the game stands still, but the robots can be seen behind it.
	void MenuTest::ChangeColour()
	{
		const std::string before = SettingsText();
		scene_.game.SetConsoleOpen(true);
		menu_[face_ + "Color"] = 4;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		const bool isViolet = scene_.LookAt(0) && IsInColour(scene_.seen, SeenColour::kViolet) &&
		                      SettingsText() == Replaced(before, face_ + "Color=0", face_ + "Color=4");
		Check(isViolet, "their screens get a custom colour while the menu is still open");
		menu_[face_ + "Red"] = 255;
		menu_[face_ + "Green"] = 173;
		menu_[face_ + "Blue"] = 63;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		Check(scene_.LookAt(0) && IsInColour(scene_.seen, SeenColour::kAmber), "and another one");
		menu_["AllColor"] = 3;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		Check(scene_.LookAt(0) && IsInColour(scene_.seen, SeenColour::kBlue), "and the one of all robots");
		scene_.game.SetConsoleOpen(false);
		menu_["AllColor"] = 0;
		menu_[face_ + "Color"] = 0;
		CloseMenu(valuesPath_, menu_);
		scene_.Run(3);
		Check(scene_.LookAt(0) && IsInColour(scene_.seen, SeenColour::kGrey), "and their usual one");
	}

	// The sirens that have been played since the last time, as "4" or "44".
	std::string MenuTest::TakeSirens()
	{
		std::string sirens;
		for (const RequestedSound& sound : scene_.game.audio.requested)
		{
			const size_t name = sound.file.find("_siren_0");
			if (name != std::string::npos && sound.isPlayed && !sound.source && sound.flags == kPlaysInMenus)
				sirens += sound.file[name + strlen("_siren_0")];
		}
		scene_.game.audio.requested.clear();
		return sirens;
	}

	void MenuTest::ChooseSiren()
	{
		scene_.game.SetConsoleOpen(true);
		scene_.game.audio.requested.clear();
		menu_["SirenSounds"] = 3;
		CloseMenu(valuesPath_, menu_, 1);
		scene_.Run(0.2);
		Check(TakeSirens() == "4", "a siren is chosen in the menu: it is heard at once, though the game stands still");
		CloseMenu(valuesPath_, menu_, 2);
		scene_.Run(0.2);
		Check(TakeSirens() == "4", "the same one is chosen again: it is heard again");
		menu_["GlitchTo"] = 150;
		CloseMenu(valuesPath_, menu_, 2);
		scene_.Run(0.2);
		Check(TakeSirens().empty() && g_config.glitchTo == 150, "something else is changed: no siren");
		scene_.game.SetConsoleOpen(false);
		scene_.Run(1);
	}
}

void TestSettingsMenu(LifeScene& scene)
{
	MenuTest(scene).Run();
}
