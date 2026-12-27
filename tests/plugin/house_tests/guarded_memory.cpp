// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Makes house_tests.exe stop at once if anything reads or writes beyond the end of a picture. Usually nobody would
// notice: behind a picture there is most often other memory of the program.
//
// This replaces the program's operator new. Something as large as a picture gets pages of its own, at the end of which
// it lies, and behind them is one that nobody may touch. A std::vector asks for a few bytes more than it uses, so up to
// 40 bytes too many still go unnoticed.
#include <windows.h>

#include <cstdlib>
#include <new>

namespace
{
	constexpr size_t kLeastBytes = 1 << 20;  // pictures are larger, nearly everything else is smaller
	constexpr size_t kPageBytes = 4096;
	constexpr size_t kAlignment = 16;
	constexpr int kMostBlocks = 1024;

	// The blocks that have a guard. A table without a constructor, because memory is asked for before any has run.
	struct Block
	{
		void* memory;  // null: this place in the table is free
		void* pages;
	};
	Block g_blocks[kMostBlocks];
	SRWLOCK g_lock = SRWLOCK_INIT;

	// Null if there is no more room.
	void* AllocateGuarded(size_t bytes)
	{
		bytes = (bytes + kAlignment - 1) / kAlignment * kAlignment;
		const size_t used = (bytes + kPageBytes - 1) / kPageBytes * kPageBytes;
		char* const pages = static_cast<char*>(VirtualAlloc(nullptr, used + kPageBytes, MEM_RESERVE, PAGE_NOACCESS));
		if (!pages || !VirtualAlloc(pages, used, MEM_COMMIT, PAGE_READWRITE))
			return nullptr;
		void* const memory = pages + used - bytes;
		AcquireSRWLockExclusive(&g_lock);
		int place = 0;
		while (place < kMostBlocks && g_blocks[place].memory)
			++place;
		if (place < kMostBlocks)
			g_blocks[place] = {memory, pages};
		ReleaseSRWLockExclusive(&g_lock);
		return place < kMostBlocks ? memory : nullptr;
	}

	// False if this memory has no guard.
	bool FreeGuarded(void* memory)
	{
		void* pages = nullptr;
		AcquireSRWLockExclusive(&g_lock);
		for (Block& block : g_blocks)
		{
			if (block.memory != memory)
				continue;
			pages = block.pages;
			block = {};
			break;
		}
		ReleaseSRWLockExclusive(&g_lock);
		if (pages)
			VirtualFree(pages, 0, MEM_RELEASE);
		return pages != nullptr;
	}
}

void* operator new(size_t bytes)
{
	void* const memory = bytes >= kLeastBytes ? AllocateGuarded(bytes) : malloc(bytes ? bytes : 1);
	if (!memory)
		throw std::bad_alloc();
	return memory;
}

void operator delete(void* memory) noexcept
{
	if (memory && !FreeGuarded(memory))
		free(memory);
}

void operator delete(void* memory, size_t bytes) noexcept
{
	if (bytes < kLeastBytes)
		free(memory);
	else
		operator delete(memory);
}
