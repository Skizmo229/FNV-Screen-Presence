// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See graphics.h.
#include "graphics.h"

#include <cstdio>
#include <stdexcept>
#include <string>

namespace
{
	constexpr int kWindowSize = 64;  // nobody sees it
	constexpr DWORD kBehaviour = D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_FPU_PRESERVE;

	HRESULT MakeOrdinaryDevice(HWND window, D3DPRESENT_PARAMETERS& parameters, IDirect3DDevice9*& device)
	{
		IDirect3D9* direct3D = Direct3DCreate9(D3D_SDK_VERSION);
		if (!direct3D)
			return E_FAIL;
		return direct3D->CreateDevice(0, D3DDEVTYPE_HAL, window, kBehaviour, &parameters, &device);
	}

	// While another program has the whole screen, only this kind can be made.
	HRESULT MakeOtherDevice(HWND window, D3DPRESENT_PARAMETERS& parameters, IDirect3DDevice9*& device)
	{
		IDirect3D9Ex* direct3D = nullptr;
		HRESULT result = Direct3DCreate9Ex(D3D_SDK_VERSION, &direct3D);
		if (FAILED(result))
			return result;
		IDirect3DDevice9Ex* other = nullptr;
		result = direct3D->CreateDeviceEx(0, D3DDEVTYPE_HAL, window, kBehaviour, &parameters, nullptr, &other);
		device = other;
		return result;
	}
}

namespace made_up_game
{
	Graphics::Graphics()
	{
		HWND window = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, kWindowSize, kWindowSize, nullptr, nullptr, nullptr,
		                            nullptr);
		D3DPRESENT_PARAMETERS parameters = {};
		parameters.Windowed = TRUE;
		parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
		parameters.hDeviceWindow = window;
		parameters.BackBufferWidth = kWindowSize;
		parameters.BackBufferHeight = kWindowSize;
		HRESULT result = MakeOrdinaryDevice(window, parameters, device_);
		if (FAILED(result))
		{
			printf("no ordinary Direct3D device (%08lX), trying the other kind\n", result);
			result = MakeOtherDevice(window, parameters, device_);
		}
		if (FAILED(result))
			throw std::runtime_error("no Direct3D device: error " + std::to_string(result));
		renderer_.At<void*>(engine::kRenderer_Device) = device_;
		engine::Global<void*>(engine::kAddr_Renderer) = &renderer_;
	}

	GameTexture::GameTexture(const Graphics& graphics, const char* path, const TextureSize& size) :
		NiObject(engine::kVtbl_NiSourceTexture)
	{
		const HRESULT result = graphics.Device()->CreateTexture(size.width, size.height, size.levels, 0, D3DFMT_DXT1,
		                                                        D3DPOOL_MANAGED, &original_, nullptr);
		if (FAILED(result))  // the other kind of device can't do it
			throw std::runtime_error("Windows gives no ordinary Direct3D device now, so nothing can be tested. Does a"
			                         " game fill the screen? Try again later");
		data_.Class() = engine::kVtbl_NiDX9SourceTextureData;
		data_.At<void*>(engine::kTextureData_Picture) = original_;
		At<void*>(engine::kTexture_Data) = &data_;
		SetPath(path);
	}

	ULONG GameTexture::HoldersOfOriginal() const
	{
		original_->AddRef();
		return original_->Release();
	}

	void GameTexture::LoadAgain()
	{
		IDirect3DTexture9*& picture = data_.At<IDirect3DTexture9*>(engine::kTextureData_Picture);
		if (picture == original_)
			return;
		picture->Release();
		picture = original_;
	}

	void ListTextures(std::initializer_list<GameTexture*> textures)
	{
		void* next = nullptr;
		for (GameTexture* texture : textures)
		{
			texture->At<void*>(engine::kTexture_Next) = next;
			next = texture;
		}
		engine::Global<void*>(engine::kAddr_TextureList) = next;
	}
}
