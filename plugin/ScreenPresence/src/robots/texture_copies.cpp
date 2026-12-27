// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// See texture_copies.h.
#include "texture_copies.h"

engine::TextureCopy* TextureCopies::Find(const void* texture) const
{
	for (const auto& copy : copies_)
		if (copy->Is(texture))
			return copy.get();
	return nullptr;
}

engine::TextureCopy& TextureCopies::TakeFree()
{
	for (const auto& copy : copies_)
		if (copy->IsFree())
			return *copy;
	copies_.push_back(std::make_unique<engine::TextureCopy>());
	return *copies_.back();
}

void TextureCopies::Clean()
{
	for (const auto& copy : copies_)
		copy->Clean();
}
