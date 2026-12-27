// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Two tables join the names in ScreenPresence.ini to the members of Config. What isn't in the file keeps its usual
// value.
#include "config.h"

#include "../glass/glass_shape.h"
#include "../util/log.h"
#include "../util/paths.h"

#include <windows.h>

#include <algorithm>

Config g_config;

namespace
{
	constexpr wchar_t kSection[] = L"ScreenPresence";

	struct Switch
	{
		const wchar_t* key;
		bool Config::*member;
	};

	constexpr Switch kSwitches[] = {
		{L"AutoPlay", &Config::autoPlay},
		{L"Victor", &Config::victor},
		{L"Jane", &Config::jane},
		{L"Police", &Config::police},
		{L"Army", &Config::army},
		{L"YesMan", &Config::yesMan},
		{L"Muggy", &Config::muggy},
		{L"BrokenRobots", &Config::brokenRobots},
		{L"EyesFollow", &Config::eyesFollow},
		{L"Suspicious", &Config::suspicious},
		{L"VictorAllLines", &Config::victorAllLines},
		{L"RedAlert", &Config::redAlert},
		{L"Siren", &Config::siren},
		{L"HitFlinch", &Config::hitFlinch},
		{L"HeavyHits", &Config::heavyHits},
		{L"LowHealth", &Config::lowHealth},
		{L"DeathScreen", &Config::deathScreen},
		{L"Reboot", &Config::reboot},
		{L"Smoke", &Config::smoke},
		{L"ScreenEffects", &Config::screenEffects},
		{L"ScreenGlitches", &Config::screenGlitches},
		{L"GlitchSlips", &Config::glitchSlips},
		{L"GlitchRolls", &Config::glitchRolls},
		{L"GlitchLights", &Config::glitchLights},
		{L"OriginalGlitches", &Config::originalGlitches},
		{L"HitRolls", &Config::hitRolls},
		{L"RedAlertTear", &Config::redAlertTear},
		{L"GlassFollows", &Config::glassFollows},
		{L"GlassShine", &Config::glassShine},
		{L"PenthouseCameras", &Config::penthouseCameras},
		{L"CameraPan", &Config::cameraPan},
		{L"BigScreenRolls", &Config::bigScreenRolls},
		{L"BigScreenLine", &Config::bigScreenLine},
		{L"JumpGlitches", &Config::jumpGlitches},
	};

	struct Number
	{
		const wchar_t* key;
		int Config::*member;
		int least;
		int most;
	};

	constexpr Number kNumbers[] = {
		{L"VideoDelayMs", &Config::videoDelayMs, -10000, 10000},
		{L"PlayKey", &Config::playKey, 0, 255},
		{L"StopKey", &Config::stopKey, 0, 255},
		{L"SirenVolume", &Config::sirenVolume, 0, 200},
		{L"HeavyHitPercent", &Config::heavyHitPercent, 1, 100},
		{L"LowHealthPercent", &Config::lowHealthPercent, 1, 100},
		{L"RebootSeconds", &Config::rebootSeconds, 1, 10},
		{L"GlitchFrom", &Config::glitchFrom, 1, 3600},
		{L"GlitchTo", &Config::glitchTo, 1, 3600},
		{L"ScreenGlitchStrength", &Config::glitchStrength, 10, 200},
		{L"ScreenGlitchLength", &Config::glitchLength, 25, 400},
		{L"CrackleVolume", &Config::crackleVolume, 0, 200},
		{L"BrokenGlitches", &Config::brokenGlitches, 0, 200},
		{L"CrtGlass", &Config::crtGlass, 0, 200},
		{L"CameraNoise", &Config::cameraNoise, 0, 200},
		{L"CameraSwitchEvery", &Config::cameraSwitchEvery, 0, 3600},
		{L"CameraLostEvery", &Config::cameraLostEvery, 0, 3600},
		{L"BigScreenRollEvery", &Config::bigScreenRollEvery, 0, 3600},
		{L"BigScreenFlicker", &Config::bigScreenFlicker, 0, 400},
		{L"BigScreenGlass", &Config::bigScreenGlass, 0, 200},
		{L"JumpGlitchFrom", &Config::jumpGlitchFrom, 0, 1000},
	};

	std::wstring ReadText(const std::wstring& file, const wchar_t* key, const wchar_t* usual)
	{
		wchar_t text[1024];
		GetPrivateProfileStringW(kSection, key, usual, text, static_cast<DWORD>(std::size(text)), file.c_str());
		return text;
	}

	int ReadNumber(const std::wstring& file, const wchar_t* key, int usual)
	{
		return static_cast<int>(GetPrivateProfileIntW(kSection, key, usual, file.c_str()));
	}

	// Which sirens may sound: the digits 1 to 8 of what the setting says.
	std::string ReadSirenSounds(const std::wstring& file)
	{
		std::string sounds;
		for (wchar_t letter : ReadText(file, L"SirenSounds", L"6"))
			if (letter >= L'1' && letter <= L'8')
				sounds += static_cast<char>(letter);
		return sounds;
	}

	// ScreenEffects=0: one switch for people who can't bear flickering pictures.
	void SwitchOffEffects(Config& config)
	{
		for (bool Config::*effect : {&Config::screenGlitches, &Config::originalGlitches, &Config::hitRolls,
		                             &Config::redAlertTear, &Config::heavyHits, &Config::lowHealth, &Config::reboot,
		                             &Config::bigScreenRolls, &Config::bigScreenLine, &Config::jumpGlitches})
			config.*effect = false;
		for (int Config::*effect : {&Config::brokenGlitches, &Config::cameraNoise, &Config::cameraLostEvery,
		                            &Config::bigScreenFlicker})
			config.*effect = 0;
		Log("config: all screen effects are off");
	}
}

void LoadConfig()
{
	const std::wstring file = SettingsFile();
	Config config;
	std::string line;
	for (const Switch& setting : kSwitches)
	{
		config.*setting.member = ReadNumber(file, setting.key, config.*setting.member) != 0;
		line += " " + Narrow(setting.key) + "=" + (config.*setting.member ? "1" : "0");
	}
	for (const Number& setting : kNumbers)
	{
		int& value = config.*setting.member;
		value = std::clamp(ReadNumber(file, setting.key, value), setting.least, setting.most);
		line += " " + Narrow(setting.key) + "=" + std::to_string(value);
	}
	config.clipFolder = FolderFromSettings(L"ClipDir");
	config.audioFolder = FolderFromSettings(L"AudioDir");
	config.textureName = Narrow(ReadText(file, L"TextureName", L"nvpenthousemetalconsolescreenhouse.dds"));
	config.sirenSounds = ReadSirenSounds(file);
	config.siren = config.siren && config.sirenVolume > 0 && !config.sirenSounds.empty();
	Log("config: %s", Narrow(file).c_str());
	Log("config:%s SirenSounds=%s", line.c_str(), config.sirenSounds.c_str());
	Log("config: ClipDir=%s AudioDir=%s", Narrow(config.clipFolder).c_str(), Narrow(config.audioFolder).c_str());
	if (!config.screenEffects)
		SwitchOffEffects(config);
	g_config = config;
	crt_glass::SetStrengthPercent(crt_glass::kRobotScreen, config.crtGlass);
	crt_glass::SetStrengthPercent(crt_glass::kBigScreen, config.bigScreenGlass);
}
