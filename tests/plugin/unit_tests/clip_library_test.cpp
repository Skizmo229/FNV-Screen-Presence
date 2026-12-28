// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Screen Presence contributors
//
// video/clip_library.h: what it knows about the clips of a folder from their names and from the lists beside them. The
// clips here are empty files with short names.
#include "unit_tests.h"

#include "shared/checks.h"
#include "temporary_folder.h"
#include "video/clip_library.h"

#include <string>
#include <vector>

namespace
{
	void ReadClips(const TemporaryFolder& folder, const std::vector<std::string>& clips, ClipLibrary& library)
	{
		for (const std::string& clip : clips)
			folder.Write(clip + ".mp4", "");
		library.Read(folder.Path());
	}

	// The lists say in which order the lines come, how long they are, and what else is known about them.
	void ClipsWithLists()
	{
		const TemporaryFolder folder;
		folder.Write("_order.txt", "a_1_2:3.5 a_1_1:4.25 a_1_3:5\nb_1_1:6\n");
		folder.Write("_lead.txt", "a_1_2 350\na_1_1 1000\n");
		folder.Write("_late.txt", "a_1_1\n");
		folder.Write("_pause.txt", "a_1_2 2100\n");
		ClipLibrary library;
		ReadClips(folder, {"a_1_1", "a_1_2", "a_1_3_rest", "b_1_1", "_idle"}, library);
		Check(library.Has(L"a_1_1") && library.Has(L"_idle") && !library.Has(L"a_1_3") && !library.Has(L""),
		      "a library has the clips of its folder, and no others");
		Check(library.LineAfter(L"a_1_2") == L"a_1_1" && library.LineAfter(L"a_1_1") == L"a_1_3" &&
		          library.LineAfter(L"a_1_3").empty() && library.LineAfter(L"b_1_1").empty(),
		      "the lines of a speech come in the order of _order.txt, also those without a clip");
		Check(library.Speeches() == std::vector<std::wstring>{L"a_1_2", L"b_1_1"},
		      "each speech is there with its first line");
		Check(library.VoiceSeconds(L"a_1_1") == 4.25 && library.VoiceSeconds(L"c") == 0 &&
		          library.LeadMs(L"a_1_1") == 1000 && library.LeadMs(L"b_1_1") == 0,
		      "how long voices and their leads are; 0 if it isn't known");
		Check(library.BeginsWithShutEyes(L"a_1_1") && !library.BeginsWithShutEyes(L"a_1_2"),
		      "the clips in _late.txt begin with shut eyes");
		Check(library.RestsAtMs(L"a_1_2") == 2100 && library.RestsAtMs(L"a_1_1") == 0,
		      "_pause.txt says when he may rest before the next line");
		Check(library.RestAfterSpeech(L"a_1_2") == L"a_1_3_rest" && library.RestAfterSpeech(L"b_1_1") == L"_idle" &&
		          library.OwnRest(L"b_1_1").empty(),
		      "after a speech comes the rest of its last line, else the idle");
		library.Forget(L"b_1_1");
		Check(!library.Has(L"b_1_1") && library.Has(L"a_1_1"), "a clip that can't be played is forgotten");
	}

	// Without _order.txt the numbers at the end of the names count.
	void ClipsWithoutLists()
	{
		const TemporaryFolder folder;
		ClipLibrary library;
		ReadClips(folder, {"a_1_1", "a_1_2", "a_1_2_rest", "b_1_1"}, library);
		Check(library.LineAfter(L"a_1_1") == L"a_1_2" && library.RestAfterSpeech(L"a_1_1") == L"a_1_2_rest",
		      "without an order, the lines go by their numbers");
		Check(library.Speeches() == std::vector<std::wstring>{L"a_1_1", L"b_1_1"},
		      "without an order, a speech begins where no line comes before");
		Check(library.RestAfterSpeech(L"b_1_1").empty(), "no rest and no idle: nothing comes after a speech");
	}

	void TheSceneToOffer()
	{
		const TemporaryFolder folder;
		folder.Write("_scene.txt", "b_1_1\n\nmissing_1_1\na_1_2 and a remark\n");
		ClipLibrary library;
		ReadClips(folder, {"a_1_1", "a_1_2", "b_1_1"}, library);
		Check(library.Speeches() == std::vector<std::wstring>{L"b_1_1", L"a_1_2"},
		      "_scene.txt says which speeches are offered, and in which order");
	}
}

void TestClipLibrary()
{
	ClipsWithLists();
	ClipsWithoutLists();
	TheSceneToOffer();
}
