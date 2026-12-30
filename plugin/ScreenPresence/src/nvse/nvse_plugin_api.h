// The part of xNVSE's plugin interface that this plugin uses, transcribed from nvse/nvse/PluginAPI.h and
// nvse_version.h of xNVSE (https://github.com/xNVSE/NVSE), so that the plugin builds without the whole source tree of
// xNVSE. The declarations are the work of the NVSE and xNVSE authors and not covered by the licence of this project;
// see THIRD-PARTY-NOTICES.md.
//
// The names, the layouts and the numbers have to be exactly those of xNVSE: the two talk to each other through them.
#pragma once

#include <cstdint>

typedef uint32_t UInt32;
typedef UInt32 PluginHandle;

struct CommandInfo;

// How xNVSE writes the version of the game, and the only one that this plugin knows.
#define MAKE_NEW_VEGAS_VERSION(major, minor, build) \
	((((major) & 0xFF) << 24) | (((minor) & 0xFF) << 16) | (((build) & 0xFFF) << 4))
#define RUNTIME_VERSION_1_4_0_525 MAKE_NEW_VEGAS_VERSION(4, 0, 525)

// What QueryInterface can be asked for. (xNVSE has more of them.)
enum
{
	kInterface_Messaging = 2,
	kInterface_EventManager = 8,
};

// What xNVSE hands to a plugin when it loads it. More members follow in xNVSE; they aren't used here.
struct NVSEInterface
{
	UInt32 nvseVersion;
	UInt32 runtimeVersion;  // of the game, see above
	UInt32 editorVersion;
	UInt32 isEditor;        // the plugin is being loaded by the GECK
	bool (*RegisterCommand)(CommandInfo* info);
	void (*SetOpcodeBase)(UInt32 opcode);
	void* (*QueryInterface)(UInt32 id);
	PluginHandle (*GetPluginHandle)();  // only while the plugin is being loaded
};

// Messages from xNVSE to a plugin that has registered a listener for the sender "NVSE".
struct NVSEMessagingInterface
{
	struct Message
	{
		const char* sender;
		UInt32 type;
		UInt32 dataLen;
		void* data;
	};
	typedef void (*EventCallback)(Message* message);

	// The type of a message. The order gives the numbers. (xNVSE has more after these.)
	enum
	{
		kMessage_PostLoad,
		kMessage_ExitGame,            // to Windows, from a menu
		kMessage_ExitToMainMenu,
		kMessage_LoadGame,
		kMessage_SaveGame,
		kMessage_ScriptPrecompile,
		kMessage_PreLoadGame,         // a save is about to be read
		kMessage_ExitGame_Console,    // to Windows, with the console command qqq
		kMessage_PostLoadGame,
		kMessage_PostPostLoad,
		kMessage_RuntimeScriptError,
		kMessage_DeleteGame,
		kMessage_RenameGame,
		kMessage_RenameNewGame,
		kMessage_NewGame,
		kMessage_DeleteGameName,
		kMessage_RenameGameName,
		kMessage_RenameNewGameName,
		kMessage_DeferredInit,        // the game has loaded its data
		kMessage_ClearScriptDataCache,
		kMessage_MainGameLoop,        // once per frame
	};

	UInt32 version;
	bool (*RegisterListener)(PluginHandle listener, const char* sender, EventCallback handler);
	bool (*Dispatch)(PluginHandle sender, UInt32 messageType, void* data, UInt32 dataLen, const char* receiver);
};

// Lets a plugin listen to what happens in the game. More members follow in xNVSE; they aren't used here.
struct NVSEEventManagerInterface
{
	// For the events of the game itself, thisObj is null, and parameters are two pointers: whom it happens to, and the
	// form that belongs to the event.
	typedef void (*NativeEventHandler)(void* thisObj, void* parameters);

	bool (*RegisterEvent)(const char* name, uint8_t numParams, uint8_t* paramTypes, UInt32 flags);
	bool (*DispatchEvent)(const char* eventName, void* thisObj, ...);
	int8_t (*DispatchEventAlt)(const char* eventName, void* resultCallback, void* anyData, void* thisObj, ...);
	bool (*SetNativeEventHandler)(const char* eventName, NativeEventHandler func);
	bool (*RemoveNativeEventHandler)(const char* eventName, NativeEventHandler func);
};

// What a plugin tells xNVSE about itself.
struct PluginInfo
{
	enum
	{
		kInfoVersion = 1,
	};

	UInt32 infoVersion;
	const char* name;
	UInt32 version;
};
