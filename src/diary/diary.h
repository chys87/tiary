// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2009, 2018, 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/


#ifndef TIARY_DIARY_DIARY_H
#define TIARY_DIARY_DIARY_H

#include "common/datetime.h"
#include "common/containers.h"
#include <string>
#include <string_view>
#include <vector>


namespace tiary {

struct DiaryEntry;
typedef std::vector<DiaryEntry *> DiaryEntryList;

struct DiaryEntry
{
	typedef WStringLocaleOrderedSet LabelList;

	DateTime local_time; // Local date and time
	std::wstring title;
	std::wstring text;
	LabelList labels;
};



struct RecentFile
{
	std::wstring filename;
	unsigned focus_entry;
};

inline bool operator == (const RecentFile &rf, std::wstring_view name) {
	return (rf.filename == name);
}

// New files are in the front
typedef std::vector<RecentFile> RecentFileList;

/**
 * @brief	Whether a label name is legal
 *
 * Legal label names must be nonempty, must not contain commas
 * (which separate labels in the entry-labels dialog), and must not
 * begin or end with whitespace. Names violating these rules are
 * rejected when loading a diary file, so they must never be saved.
 */
bool is_legal_label_name(std::wstring_view);


} // namespace tiary


#endif // Include guard
