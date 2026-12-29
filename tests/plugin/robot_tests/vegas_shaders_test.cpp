// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See vegas_shaders_test.h. A texture is known by who holds it: the test holds each one as well, so that none is gone
// before it has been looked at.
#include "vegas_shaders_test.h"

#include "made_up_game/game.h"
#include "made_up_game/graphics.h"
#include "screens/screen_texture.h"
#include "screens/vegas_shaders.h"
#include "shared/checks.h"

#include <cstdint>
#include <vector>

namespace
{
	using namespace made_up_game;

	constexpr UINT kSize = 64;
	constexpr UINT kLevels = 2;
	constexpr double kLong = 60;
	constexpr uint32_t kGrey = 0xFF808080;

	class VegasShadersTest
	{
	public:
		void Run()
		{
			vegas_shaders::SetHere(false);
			ReleaseWithoutIt();
			vegas_shaders::SetHere(true);
			vegas_shaders::Frame(now_);
			FillAndRead();
			KeepAndUseAgain();
			KeepWhileTheGameHasIt();
			ReleaseInAnotherCell();
			ReleaseAtTheEnd();
			vegas_shaders::SetHere(false);
		}

	private:
		// How many hold it besides the test, which stops holding it.
		static ULONG OthersWith(IDirect3DTexture9* texture) { return texture->Release(); }

		// A texture of ours, which the test holds as well.
		IDirect3DTexture9* MakeAndHold(ScreenTexture& ours, UINT size = kSize)
		{
			if (!ours.EnsureSize(size, size, kLevels))
				return nullptr;
			ours.Texture()->AddRef();
			return ours.Texture();
		}

		void PassFrames(double seconds)
		{
			for (const double end = now_ + seconds; now_ < end; now_ += 0.5)
				vegas_shaders::Frame(now_);
		}

		void ReleaseWithoutIt()
		{
			IDirect3DTexture9* const texture = MakeAndHold(first_);
			first_.Free();
			Check(texture && OthersWith(texture) == 0, "without Vegas Shaders a texture is released at once");
		}

		void FillAndRead()
		{
			std::vector<uint8_t> grey((kSize * kSize + kSize * kSize / 4) * sizeof(uint32_t), 0x80);
			first_.EnsureSize(kSize, kSize, kLevels);
			first_.Upload(grey);
			D3DLOCKED_RECT locked = {};
			const bool isThere = SUCCEEDED(first_.Texture()->LockRect(1, &locked, nullptr, D3DLOCK_READONLY)) &&
			                     (*static_cast<const uint32_t*>(locked.pBits) | 0xFF000000) == kGrey;
			first_.Texture()->UnlockRect(1);
			Check(isThere && first_.Uploads() == 1, "with it a texture is filled as always");
			first_.Free();
		}

		void KeepAndUseAgain()
		{
			IDirect3DTexture9* const texture = MakeAndHold(first_);
			texture->Release();
			first_.Free();
			PassFrames(kLong);
			second_.EnsureSize(kSize / 2, kSize / 2, kLevels);
			Check(second_.Texture() != texture, "it is kept, but not used for another size");
			second_.EnsureSize(kSize, kSize, kLevels);
			Check(second_.Texture() == texture, "whoever needs one of that size gets it");
			first_.EnsureSize(kSize, kSize, kLevels);
			Check(first_.Texture() != texture, "and nobody else at the same time");
			first_.Free();
			second_.Free();
		}

		void KeepWhileTheGameHasIt()
		{
			IDirect3DTexture9* const texture = MakeAndHold(first_, kSize * 2);
			first_.Free();
			first_.EnsureSize(kSize * 2, kSize * 2, kLevels);
			Check(first_.Texture() != texture, "one that somebody else still has isn't used again");
			first_.Free();
			texture->Release();
		}

		void ReleaseInAnotherCell()
		{
			IDirect3DTexture9* const texture = MakeAndHold(first_);
			first_.Free();
			game_.player.EnterRoom(otherRoom_);
			PassFrames(3);
			game_.player.EnterRoom(game_.room);
			PassFrames(kLong);
			texture->AddRef();
			Check(OthersWith(texture) == 2, "a short time in another cell isn't enough");
			game_.player.EnterRoom(otherRoom_);
			PassFrames(kLong);
			Check(OthersWith(texture) == 0, "a while after the player has entered another cell it is released");
		}

		void ReleaseAtTheEnd()
		{
			IDirect3DTexture9* const texture = MakeAndHold(first_);
			first_.Free();
			vegas_shaders::Leave();
			Check(OthersWith(texture) == 0, "and when the game exits");
		}

		Game game_;
		Graphics graphics_;
		GameObject otherRoom_;
		ScreenTexture first_{"first"};
		ScreenTexture second_{"second"};
		double now_ = 100;
	};
}

void TestVegasShaders()
{
	static VegasShadersTest test;
	test.Run();
}
