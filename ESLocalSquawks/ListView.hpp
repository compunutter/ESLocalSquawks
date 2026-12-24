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

struct ListContent
{
	std::vector<std::string> ranges;	// one line each, empty when there is no range
	std::string free;					// "40 free"
	std::string note;					// shown when there are no codes
	std::vector<CodeRow> rows;
	int columns = 4;
	bool collapsed = false;
};

// Where the parts that can be clicked ended up.
struct ListParts
{
	RECT all;
	RECT menu;
	RECT bar;		// the title, between the buttons
	RECT collapse;
	RECT close;
	RECT summary;	// the ranges, empty while collapsed
};

// Draws the list with its top left corner at x, y. Needs nothing from EuroScope.
ListParts DrawList(HDC dc, int x, int y, const ListContent& content);

} // namespace ESLocalSquawks
