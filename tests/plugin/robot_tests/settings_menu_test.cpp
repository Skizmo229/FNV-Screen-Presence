// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// The settings menu in the game: what is changed there counts at once, and gets into ScreenPresence.ini without
// disturbing anything else in it. Both files are copies of the real ones, and the menu's is written as MCM Extender
// writes it.
#include "life_test.h"

#include "screen_presence.h"
#include "settings/config.h"
#include "shared/checks.h"
#include "shared/files.h"
#include "test_settings.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>

namespace
{
	using MenuValues = std::map<std::string, double>;

	constexpr size_t kSettingsInMenu = 61;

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

	// The pause menu closes: MCM Extender writes all values, with six decimals.
	void CloseMenu(const std::wstring& path, const MenuValues& values)
	{
		constexpr DWORD kUntilTimeOfFileChangesMs = 20;
		std::string text = "[ScreenPresence]\r\n";
		for (const auto& [name, value] : values)
			text += name + " = " + std::to_string(value) + "\r\n";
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
			g_settingsMenu = SettingsMenu{};
		}

	private:
		void Start();
		void CloseUnchanged();
		void SwitchFaceOff();
		void ChangeSeveral();
		void MakeAsLightAsBefore();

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
}

void TestSettingsMenu(LifeScene& scene)
{
	MenuTest(scene).Run();
}
