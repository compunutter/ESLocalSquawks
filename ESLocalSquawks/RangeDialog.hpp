#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "Squawk.hpp"

#include <string>
#include <vector>

namespace ESLocalSquawks
{

struct RangeSettings
{
	bool follow = true;						// the ranges of the position, not the typed ones
	std::string position;					// its name, or why it has no ranges
	std::vector<CodeSpan> positionSpans;
	std::vector<CodeSpan> ownSpans;
	RangeNames names;
};

// Lets the user edit the settings. False when that was cancelled, and then nothing is changed.
// Needs nothing from EuroScope.
bool EditRanges(HWND owner, RangeSettings& settings);

} // namespace ESLocalSquawks
