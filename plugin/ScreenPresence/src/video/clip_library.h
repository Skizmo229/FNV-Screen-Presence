// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// Which videos there are in a folder, and what is known about them. clip_player.h asks it what follows what.
//
// The clips have the names of the game's voice files, <topic>_<record>_<response>.mp4:
//   - The responses of one record are one speech and come one after the other. _order.txt says in which order, because
//     it isn't always that of the numbers: one speech in a line, each clip as <name>:<seconds of its voice>. A folder
//     without such speeches goes by the numbers.
//   - _late.txt lists the clips that begin with his eyes shut.
//   - _lead.txt has, for each clip, how many milliseconds pass from when the game lists its voice until it can be
//     heard.
//   - _pause.txt lists the clips after which the next line of the speech goes on in the same piece of footage, each
//     with the moment in it at which he may rest before that, in milliseconds: he is quiet then, and his eyes are open.
//   - _scene.txt, if there is one, lists the first clips of the speeches to offer, in order.
//   - <name>_rest.mp4 is what he does after a speech while he waits for an answer: a loop that goes on from the clip's
//     last picture.
//   - _idle.mp4 is a longer loop, for when nobody talks to him, for a speech without a rest of its own, and for after a
//     rest.
//   - _portrait.bmp is the first picture of the idle, which is also what the game's own texture of the screen shows.
// The tools in tools/screenpresence/house write these files.
#pragma once

#include "pixels.h"

#include <windows.h>

#include <map>
#include <string>
#include <vector>

// The picture of the screen when no video plays.
struct StillPicture
{
	PixelBuffer pixels;  // empty if there is none
	UINT width = 0;
	UINT height = 0;
};

class ClipLibrary
{
public:
	static constexpr const wchar_t* kIdle = L"_idle";  // the name of the idle

	// Reads the folder, instead of the one before. The still picture is read only once.
	void Read(const std::wstring& folder);

	// Whether there is a clip of this name; none has an empty name.
	bool Has(const std::wstring& name) const;

	// Never offers this clip again, because it can't be played. Until the next Read().
	void Forget(const std::wstring& name);

	std::wstring PathOf(const std::wstring& name) const;

	// The first clip of each speech, or of those in _scene.txt.
	const std::vector<std::wstring>& Speeches() const { return speeches_; }

	// The name of the line after this one in the same speech, whether there is a clip of it or not. Empty after the
	// last one.
	std::wstring LineAfter(const std::wstring& name) const { return Neighbour(name, 1); }

	// The rest that belongs to this line alone. Empty if it has none.
	std::wstring OwnRest(const std::wstring& name) const;

	// What he does when he stops talking in this line: the rest of the speech's last line, else the idle. Empty if
	// there is neither.
	std::wstring RestAfterSpeech(const std::wstring& name) const;

	// How long its voice is. 0 = not known.
	double VoiceSeconds(const std::wstring& name) const;

	// How long it takes from when the game lists its voice until it is heard. 0 = not known.
	int LeadMs(const std::wstring& name) const;

	// The moment of the clip at which he may rest before the next line, in milliseconds. 0 = there is none.
	int RestsAtMs(const std::wstring& name) const;

	// Whether the clip begins with his eyes shut.
	bool BeginsWithShutEyes(const std::wstring& name) const;

	const StillPicture& Still() const { return still_; }

private:
	void ReadOrder();
	void ListFiles();
	void FindSpeeches();
	std::wstring Neighbour(const std::wstring& name, int step) const;
	std::wstring LastOfSpeech(const std::wstring& name) const;

	std::wstring folder_;
	std::vector<std::wstring> names_;     // of all clips, sorted
	std::vector<std::wstring> speeches_;
	std::map<std::wstring, std::wstring> after_;   // the next line of the same speech
	std::map<std::wstring, std::wstring> before_;
	std::map<std::wstring, double> voiceSeconds_;
	std::map<std::wstring, int> leadMs_;
	std::map<std::wstring, int> restsAtMs_;
	std::vector<std::wstring> eyesShut_;
	StillPicture still_;
};
