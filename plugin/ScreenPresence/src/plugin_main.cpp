// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// ScreenPresence.dll, an xNVSE plugin: what xNVSE calls when it loads the plugin. Everything else is in
// screen_presence.cpp.
#include "engine/pulse_hits.h"
#include "nvse/nvse_plugin_api.h"
#include "screen_presence.h"
#include "util/log.h"
#include "util/paths.h"

#include <windows.h>

namespace
{
	constexpr UInt32 kPluginVersion = 4;
}

// xNVSE asks who this is. Refuses the editor, and every game but the one whose addresses are in engine/.
extern "C" __declspec(dllexport) bool NVSEPlugin_Query(const NVSEInterface* nvse, PluginInfo* info)
{
	info->infoVersion = PluginInfo::kInfoVersion;
	info->name = "ScreenPresence";
	info->version = kPluginVersion;
	return !nvse->isEditor && nvse->runtimeVersion == RUNTIME_VERSION_1_4_0_525;
}

extern "C" __declspec(dllexport) bool NVSEPlugin_Load(const NVSEInterface* nvse)
{
	OpenLog(FolderOf(nullptr) + L"\\ScreenPresence.log");
	Log("ScreenPresence 1.0.8 loaded");
	StartScreenPresence();
	engine::FindEvents(*nvse);
	auto* messages = static_cast<NVSEMessagingInterface*>(nvse->QueryInterface(kInterface_Messaging));
	if (!messages || !messages->RegisterListener(nvse->GetPluginHandle(), "NVSE", HandleMessage))
	{
		Log("couldn't register for NVSE messages");
		return false;
	}
	return true;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
		g_module = instance;
	return TRUE;
}
