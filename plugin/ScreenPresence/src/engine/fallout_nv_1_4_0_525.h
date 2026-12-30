// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Where things are in the memory of Fallout: New Vegas 1.4.0.525: every address, virtual table, offset and flag that
// this plugin relies on. Only the files of src/engine/ and the tests, which build a made-up game with them, use these
// numbers. The records of the game's data files are in game_data.h.
//
// How the names are made:
//   kAddr_Thing            the address of one of the game's variables
//   kFunc_Class_Name       the address of a function
//   kVtbl_Class            the address of a class's virtual table: the first four bytes of an object, and so its class
//   kSlot_Class_Name       the place of a function in the virtual table of that class, counted from 0
//   kClass_Member          how many bytes into an object a member is
//   kClassFlag_Name        a bit of the flags of that class
//   kSizeOf_Class          the size of an object in bytes
// The comments give the names of the class and the member as the sources have them.
//
// Sources, for reference only; nothing is copied from them:
//   JIP LN NVSE    nvse/GameForms.h, GameObjects.h, GameProcess.h, GameTasks.h, GameSound.h, GameUI.h;
//                  internal/netimmerse.h, Ni_types.h, class_vtbls.h, jip_core.h; functions_jip/jip_fn_minimap.h
//   xNVSE          nvse/nvse/GameAPI.h, GameUI.h
//   the game       what those leave out was read from the game's code; "measured" means seen while the game ran
// What has no source beside it is in JIP LN NVSE. What says "for the tests" is only needed to make up the game.
#pragma once

#include <cstddef>
#include <cstdint>

namespace engine
{
	// ------------------------------------------------ containers

	// NiTPtrMap: a hash table with 32-bit keys. Its buckets are lists of entries: the next entry, the key, the value.
	constexpr size_t kMap_BucketCount = 0x04;
	constexpr size_t kMap_Buckets = 0x08;

	// ------------------------------------------------ forms (records), and references (things in the world)

	constexpr uintptr_t kAddr_Player = 0x11DEA3C;       // PlayerCharacter*
	constexpr uintptr_t kAddr_FormsById = 0x11C54C0;    // NiTPtrMap<TESForm>*

	// TESForm
	constexpr size_t kForm_Type = 0x04;                 // a byte
	constexpr size_t kForm_Flags = 0x08;
	constexpr size_t kForm_Id = 0x0C;
	constexpr uint8_t kFormType_Creature = 0x3C;        // a creature in the world; all Securitrons are creatures
	constexpr uint8_t kFormType_Reference = 0x3A;       // something in the world that isn't an actor; for the tests
	// kFlags_Destroyed. The game's scripts "destroy" Mr. House's screen when it goes to "Connection Lost" for good.
	constexpr uint32_t kFormFlag_Destroyed = 0x00800000;

	// TESObjectREFR
	constexpr size_t kRef_Heading = 0x2C;               // rotation.z: where it faces, clockwise from north, in radians
	constexpr size_t kRef_Position = 0x30;              // three floats
	constexpr size_t kRef_Cell = 0x40;                  // parentCell: TESObjectCELL*
	constexpr size_t kRef_RenderState = 0x64;
	constexpr size_t kSlot_Ref_Animations = 0x79;       // GetAnimData

	// TESObjectREFR::RenderState
	constexpr size_t kRenderState_Root = 0x14;          // rootNode: its 3D, null while it isn't loaded

	// TESObjectCELL
	constexpr size_t kCell_World = 0xC0;                // TESWorldSpace*, null indoors

	// TESTopicInfo: a line of dialogue
	constexpr uint32_t kVtbl_TESTopicInfo = 0x104D5B4;
	constexpr size_t kTopicInfo_Type = 0x23;            // a byte: 0 topic, 2 combat, 4 detection, 6 miscellaneous
	constexpr size_t kTopicInfo_Flags = 0x25;           // flags1, a byte
	constexpr uint8_t kTopicInfoFlag_Random = 0x02;     // "Random" in the GECK: the game chooses one of a group
	constexpr uint8_t kTopicInfoFlag_RandomEnd = 0x20;  // "Random End": the last one of that group

	// ------------------------------------------------ actors and their animations

	// Actor
	constexpr size_t kActor_Process = 0x68;             // baseProcess: BaseProcess*
	constexpr size_t kActor_InCombat = 0x104;           // a bool
	constexpr size_t kActor_LifeState = 0x108;
	constexpr uint32_t kLifeState_Dying = 1;
	constexpr uint32_t kLifeState_Unconscious = 3;      // 2 is dead
	constexpr uintptr_t kFunc_Actor_HealthShare = 0x893590;  // GetHealthPercentage: 0 to 1. Read from the game's code.
	constexpr size_t kActor_Values = 0xA4;              // avOwner: an ActorValueOwner, which is a part of the actor

	// ActorValueOwner: what an actor is like, in numbers
	constexpr size_t kSlot_Values_Get = 3;              // GetActorValue (its code): a float
	// PerceptionCondition, 100 to 0: how much is left of the head. In a Securitron's body part data (BPTD
	// NVSecuritronBodyPartData) the head is the bone Bip01 Screen01, so this is the condition of its screen.
	constexpr uint32_t kActorValue_HeadCondition = 25;

	// BaseProcess: what an actor does; the nearer the player, the more of it is worked out
	constexpr size_t kProcess_Level = 0x28;             // 0 = near the player
	constexpr size_t kSlot_Process_IsAlerted = 199;     // LowProcess::GetAlerted

	// ProcessManager: lists everything that moves
	constexpr uintptr_t kAddr_ProcessManager = 0x11E0E80;
	constexpr size_t kProcesses_Objects = 0x08;         // the data of the array objects: MobileObject**
	constexpr size_t kProcesses_Begin = 0x14;           // beginOffsets[4]: where in it each process level begins,
	constexpr size_t kProcesses_End = 0x24;             // endOffsets[4]: and where it ends

	// AnimData: the animations of an actor
	constexpr size_t kAnimations_Idle = 0x124;          // idleAnim: AnimIdle*, null while no idle plays
	constexpr size_t kAnimations_NextIdle = 0x128;      // queuedIdleAnim
	constexpr uintptr_t kFunc_Animations_PlayIdle = 0x497F20;  // (idle, actor, its group, 3 = at once)
	constexpr uintptr_t kFunc_Animations_StopIdle = 0x498910;  // ends the idle that plays (true, false)

	// AnimIdle: an idle that plays or waits
	constexpr size_t kPlayingIdle_Form = 0x2C;          // idleForm: TESIdleForm*

	// TESIdleForm
	constexpr size_t kIdleForm_Group = 0x38;            // data.groupFlags, a byte
	constexpr uint8_t kIdleForm_GroupBits = 0x3F;       // of that: the group of animations it belongs to

	// The tree of all idles
	constexpr uintptr_t kAddr_IdleManager = 0x11CB6A0;
	// The first idle whose conditions are true for (an actor, its target or null), as the script command PickIdle does.
	constexpr uintptr_t kFunc_IdleManager_Pick = 0x600950;

	// ------------------------------------------------ 3D objects

	// NiRefObject and NiObject: what everything below is
	constexpr size_t kNiObject_References = 0x04;       // how many hold it
	constexpr size_t kSlot_NiObject_Free = 1;           // called when nobody holds it any more
	constexpr size_t kSlot_NiObject_AsNode = 3;         // GetNiNode: itself, or null if it isn't a NiNode
	constexpr size_t kSlot_NiObject_AsGeometry = 6;     // GetNiGeometry

	// NiObjectNET: an object with a name, and with controllers that move or change it
	constexpr size_t kNiObjectNET_Name = 0x08;          // const char*
	constexpr size_t kNiObjectNET_Controllers = 0x0C;   // the first one; each knows the next

	// NiAVObject: something that has a place. "Local" is seen from its parent, "world" is where it is in the end.
	constexpr size_t kNiAVObject_Parent = 0x18;         // NiNode*
	constexpr size_t kNiAVObject_Flags = 0x30;
	constexpr size_t kNiAVObject_LocalPosition = 0x58;  // three floats, and right after them:
	constexpr size_t kNiAVObject_LocalScale = 0x64;
	constexpr size_t kNiAVObject_WorldRotation = 0x68;  // nine floats in rows; the columns are the object's own axes
	constexpr size_t kNiAVObject_WorldPosition = 0x8C;
	constexpr size_t kNiAVObject_WorldScale = 0x98;
	constexpr uint32_t kNiAVObjectFlag_Hidden = 1;      // isn't drawn

	// NiNode: a group of them
	constexpr uint32_t kVtbl_NiNode = 0x109B5AC;        // for the tests
	constexpr size_t kNiNode_Children = 0xA0;           // the data of the array m_children: NiAVObject**, with gaps
	constexpr size_t kNiNode_ChildrenEnd = 0xA6;        // its firstFreeEntry, 16 bits: one past the last that is used
	constexpr size_t kSizeOf_NiNode = 0xAC;

	// BSFadeNode: the root of a reference's 3D
	constexpr uint32_t kVtbl_BSFadeNode = 0x10A8F90;
	constexpr size_t kFadeNode_Owner = 0xCC;            // linkedObj: TESObjectREFR*

	// NiGeometry: a part that is drawn, and the properties that say how
	constexpr uint32_t kVtbl_NiTriStrips = 0x109CD44;   // the usual kind; for the tests
	constexpr size_t kGeometry_Material = 0xA4;         // NiMaterialProperty*
	constexpr size_t kGeometry_Shader = 0xA8;           // BSShaderProperty*
	constexpr size_t kGeometry_Texturing = 0xB0;        // NiTexturingProperty*

	// NiMaterialProperty
	constexpr uint32_t kVtbl_NiMaterialProperty = 0x109D6C4;
	constexpr size_t kMaterial_Light = 0x28;            // emissiveRGB, three floats: how much it shines by itself
	constexpr size_t kMaterial_Alpha = 0x3C;            // 1 = opaque, 0 = not to be seen
	constexpr size_t kMaterial_Revision = 0x44;         // m_uiRevID: counted up with every change
	constexpr size_t kSizeOf_Material = 0x4C;

	// BSShaderNoLightingProperty: the shader of all the screens. The game's own script command SetSecuritronExpression
	// puts another texture there and sets the state of the last render pass to 0, so that the shader is looked at
	// anew.
	constexpr uint32_t kVtbl_BSShaderNoLightingProperty = 0x10AE670;
	constexpr size_t kShader_LastRenderPass = 0x38;     // lastRenderPassState
	constexpr size_t kShader_Texture = 0x60;            // srcTexture: NiTexture*, held by the shader

	// NiTexturingProperty: how pictures lie on a part. The base map, then others.
	constexpr uint32_t kVtbl_NiTexturingProperty = 0x109C514;
	constexpr size_t kTexturing_Maps = 0x20;            // the data of the array textures: Map**
	constexpr size_t kTexturing_MapsEnd = 0x26;         // its firstFreeEntry, 16 bits

	// NiTexturingProperty::Map
	constexpr size_t kTextureMap_Transform = 0x0C;      // TextureTransform*, see picture_place.h; may be null
	constexpr size_t kSizeOf_TextureMap = 0x10;

	// ------------------------------------------------ controllers: the animations' hands on the 3D

	// NiTimeController
	constexpr size_t kController_Target = 0x2C;         // what it changes
	constexpr size_t kController_Next = 0x30;           // the next one of the same object

	constexpr uint32_t kVtbl_NiControllerManager = 0x109619C;        // chooses the animation; for the tests
	constexpr uint32_t kVtbl_NiMaterialColorController = 0x1098A14;  // writes a material's light
	constexpr uint32_t kVtbl_NiAlphaController = 0x109A76C;          // writes how much of a material is seen
	constexpr uint32_t kVtbl_NiTransformController = 0x109687C;      // moves one bone

	// NiMultiTargetTransformController: moves many bones and hangs on the root of the skeleton. Measured: a Securitron
	// has one that moves 99.
	constexpr uint32_t kVtbl_NiMultiTargetTransformController = 0x1096444;
	constexpr size_t kMultiTarget_Targets = 0x38;       // NiAVObject**
	constexpr size_t kMultiTarget_Count = 0x3C;         // numInterps, 16 bits

	// NiTextureTransformController: moves a picture on its part. A screen has five, one for each number of its place.
	constexpr uint32_t kVtbl_NiTextureTransformController = 0x1098184;
	constexpr size_t kTextureController_Map = 0x3C;     // the map it writes into; null until it first does. Read
	                                                    // from the game's code.
	constexpr size_t kTextureController_IsShaderMap = 0x40;  // shaderMap, a bool: it is one of the maps for shaders
	constexpr size_t kTextureController_MapIndex = 0x44;     // textureSlot: which of the property's maps

	// ------------------------------------------------ textures and Direct3D

	constexpr uintptr_t kAddr_Renderer = 0x11F4748;     // NiDX9Renderer*
	constexpr size_t kRenderer_Device = 0x288;          // IDirect3DDevice9*

	// Every NiTexture is in one list, which other threads change as well: only with its lock.
	constexpr uintptr_t kAddr_TextureList = 0x11F4500;      // TEXTURE_LIST_BGN: the first one
	constexpr uintptr_t kAddr_TextureListLock = 0x11F4580;  // TEXTURE_LIST_CS: CRITICAL_SECTION

	// NiTexture
	constexpr size_t kTexture_Data = 0x24;              // textureData: NiDX9TextureData*, null until it is loaded
	constexpr size_t kTexture_Previous = 0x28;
	constexpr size_t kTexture_Next = 0x2C;

	// NiSourceTexture: one that comes from a file
	constexpr uint32_t kVtbl_NiSourceTexture = 0x109B9EC;
	constexpr size_t kSourceTexture_Path = 0x30;        // ddsPath1: const char*
	constexpr size_t kSizeOf_SourceTexture = 0x48;

	// NiDX9TextureData, here always a NiDX9SourceTextureData
	constexpr uint32_t kVtbl_NiDX9SourceTextureData = 0x10ED37C;
	constexpr size_t kTextureData_Owner = 0x08;         // owningTexture: NiTexture*
	constexpr size_t kTextureData_Picture = 0x64;       // d3dBaseTexture: IDirect3DBaseTexture9*, held by it
	constexpr size_t kSizeOf_TextureData = 0x70;

	// ------------------------------------------------ sounds

	// BSAudioManager. Another thread plays the sounds; the lists change only while it holds the locks.
	constexpr uintptr_t kAddr_AudioManager = 0x11F6EF0;
	constexpr size_t kAudio_PlayingSounds = 0x54;       // NiTPtrMap<BSGameSound>, by the sounds' ids
	constexpr size_t kAudio_SoundObjects = 0x84;        // soundPlayingObjects: NiTPtrMap<NiAVObject>, their sources
	constexpr size_t kAudio_Locks[] = {0xAC, 0xC4, 0xDC, 0xF4, 0x10C};  // CRITICAL_SECTIONs
	// InitSoundPath, for the game GetSoundHandleByFilename: makes a sound of (a BSSoundHandle to fill in, the file
	// below Data\Sound, flags, a sound record or null).
	constexpr uintptr_t kFunc_AudioManager_MakeSound = 0xAE5A50;
	constexpr uint32_t kSoundFlags_InTheWorld = 0x102;  // kFlag_3D and bit 8: the flags that the game gives a shot
	constexpr uint32_t kSoundFlags_InMenus = 0x121;     // 2D, bit 8, and 0x20: it also plays while the world stands still

	// BSGameSound, BSWin32GameSound
	constexpr size_t kGameSound_State = 0x10;           // stateFlags
	constexpr size_t kGameSound_Path = 0x36;            // filePath, 254 characters
	constexpr size_t kGameSound_Position = 0x218;       // originWorldPos, three floats
	// Bit 5 of the state. Measured: the game lists a voice 0.3 to 1 s before it can be heard, and this bit comes on
	// when it starts; from then to its end it is exactly the file's length. While the game is paused (Esc, the
	// console) it is off again, and comes back when the voice goes on.
	constexpr uint32_t kGameSoundFlag_Playing = 0x20;

	// BSSoundHandle, see sounds.h. SetPosition, SetObjectToFollow and Play are in JIP LN NVSE; the others were read
	// from the game's code.
	constexpr uintptr_t kFunc_Sound_Play = 0xAD8830;            // (false = not again and again)
	constexpr uintptr_t kFunc_Sound_Stop = 0xAD88F0;
	constexpr uintptr_t kFunc_Sound_SetAttenuation = 0xAD89B0;  // SetStaticAttenuation (hundredths of a decibel)
	constexpr uintptr_t kFunc_Sound_SetPosition = 0xAD8B60;     // (x, y, z)
	constexpr uintptr_t kFunc_Sound_SetReach = 0xAD8BE0;        // SetMinMax (full loudness up to, silence from)
	constexpr uintptr_t kFunc_Sound_SetFading = 0xAD8C20;       // SetAttenuationCurve (five steps from near to far)
	constexpr uintptr_t kFunc_Sound_Follow = 0xAD8F20;          // SetObjectToFollow (NiAVObject*)

	// ------------------------------------------------ menus and messages

	constexpr uintptr_t kAddr_ConsoleIsOpen = 0x11DEA2E;    // a bool
	constexpr uintptr_t kAddr_MenuVisibility = 0x11F308F;   // MENU_VISIBILITY: a bool for each menu, by its number
	constexpr size_t kMenu_Dialogue = 1009;                 // DialogMenu: what one can say
	constexpr size_t kMenu_Pause = 1013;                    // StartMenu: behind Esc

	// QueueUIMessage of xNVSE and JIP LN NVSE: (text, a face or 0, a picture, a sound or null, seconds, at once or in
	// turn).
	constexpr uintptr_t kFunc_QueueMessage = 0x7052F0;
	constexpr uintptr_t kAddr_UsualMessagePicture = 0x1049638;  // the path of the picture beside most messages
}
