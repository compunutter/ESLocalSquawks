#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

// Pure squawk-range logic. No EuroScope or Win32 types, so it can be tested
// on its own. Codes are the four displayed digits (7201), not the octal value.

namespace ESLocalSquawks
{

enum class UsedStyle
{
	Hide,
	Strike
};

struct CodeSpan
{
	int start;
	int end;

	CodeSpan()
		: start(-1)
		, end(-1)
	{
	}

	bool operator==(const CodeSpan& other) const
	{
		return start == other.start && end == other.end;
	}

	bool operator!=(const CodeSpan& other) const
	{
		return !(*this == other);
	}
};

// The names given to ranges, by their first and last code. They are kept apart from the ranges
// so that those of the ESE can have one too.
typedef std::map<std::pair<int, int>, std::string> RangeNames;

struct PositionLine
{
	std::string name;
	std::string radio;
	double frequency;
	std::string identifier;
	std::string middle;
	std::string prefix;
	std::string suffix;
	int squawkStart;
	int squawkEnd;
	bool hasRange;
	std::vector<CodeSpan> spans;

	PositionLine()
		: frequency(0.0)
		, squawkStart(-1)
		, squawkEnd(-1)
		, hasRange(false)
	{
	}
};

struct ControllerIdentity
{
	std::string callsign;
	std::string positionId;
	double frequency;
	bool identified;

	ControllerIdentity()
		: frequency(0.0)
		, identified(false)
	{
	}
};

struct CodeRow
{
	int code;
	bool used;
	int span;	// which range the code came from, counted from 0
};

struct ProfileEntry
{
	std::string section;
	std::string key;
	std::string value;
};

// A displayed code is four digits, each 0-7. Returns false otherwise.
bool ParseSquawkCode(const std::string& text, int& code);

// Octal magnitude of a displayed code. 7207 -> 3719, 7210 -> 3720.
int OctalValue(int display);
int DisplayFromOctal(int value);

// Inclusive. Walks in octal order, so 7207 is followed by 7210.
// cap limits how many codes are returned. truncated is set when the
// range was longer than cap. An inverted or illegal range is empty.
std::vector<int> ExpandRange(int start, int end, int cap, bool& truncated);

// Concatenate spans, still stopping at cap.
std::vector<int> ExpandSpans(const std::vector<CodeSpan>& spans, int cap, bool& truncated);

std::vector<PositionLine> ParseEsePositions(const std::string& text);

// 0 means no match. Higher is better. Callsign and position id dominate
// frequency, and a more specific prefix/suffix beats a shorter one.
int MatchScore(const PositionLine& line, const ControllerIdentity& who);

// Null when nothing scores.
const PositionLine* BestPosition(
	const std::vector<PositionLine>& lines,
	const ControllerIdentity& who);

// limit 0 keeps every code. Otherwise the first `limit` rows after the
// hide filter. Strike mode keeps used codes and flags them. range is
// what ExpandSpans made of spans. Without spans it is all one range.
std::vector<CodeRow> BuildRows(
	const std::vector<int>& range,
	const std::vector<int>& used,
	UsedStyle style,
	int limit,
	const std::vector<CodeSpan>& spans = std::vector<CodeSpan>());

int CountFree(const std::vector<int>& range, const std::vector<int>& used);

// The codes of the span that can be given to an aircraft, in order: not taken, and not one
// of the emergency codes 7500, 7600 and 7700. Not limited like the list is.
std::vector<int> AssignableCodes(const CodeSpan& span, const std::vector<int>& taken);

std::vector<ProfileEntry> ParseProfile(const std::string& text);
std::string ProfileValue(
	const std::vector<ProfileEntry>& entries,
	const std::string& section,
	const std::string& key);

// Paths EuroScope might mean by a profile value. The caller checks which
// one exists. A value that starts with \. or /. is relative to the profile
// file (EuroScope's own rule). Other relative values are tried against the
// executable directory, the working directory and the profile directory.
std::vector<std::string> CandidatePaths(
	const std::string& profileDirectory,
	const std::string& executableDirectory,
	const std::string& workingDirectory,
	const std::string& raw);

// UK.sct / UK.sct2 -> UK.ese, with the same separators.
std::string EseSibling(const std::string& sectorPath);

std::string FormatCode(int code);
std::string FormatSpan(const CodeSpan& span);
std::string FormatSpanList(const std::vector<CodeSpan>& spans);

// Empty when the range has no name.
std::string NameOf(const RangeNames& names, const CodeSpan& span);

// "Radar 7402-7436", or only the codes.
std::string FormatNamedSpan(const CodeSpan& span, const RangeNames& names);

// "7402-7436=Radar,4320-4327=Tower". The settings file of EuroScope takes no colon and only
// printable characters, so in a name those and the separators are written as %3A.
std::string FormatRangeNames(const RangeNames& names);
RangeNames ParseRangeNames(const std::string& text);

// First two squawk codes in the text, as one range. Digits are kept and
// every other character is a separator, so "5530 5535", "5530-5535" and a
// trailing callsign all work. False when it is not exactly one ordered range.
bool ParseRangeText(const std::string& text, int& start, int& end);

// One or more ranges. A comma separates ranges ("7201-7207,7301-7310").
// Without a comma, codes are paired ("7201 7207 7301 7310"). A comma piece
// with one code is that code alone. False when a pair is inverted or a
// piece cannot be paired.
bool ParseRangeList(const std::string& text, std::vector<CodeSpan>& spans);

} // namespace ESLocalSquawks
