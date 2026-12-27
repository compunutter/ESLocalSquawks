#include "../ESLocalSquawks/Squawk.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace
{

int g_Failures = 0;

void Expect(bool ok, const char* name)
{
	if (!ok)
	{
		std::cerr << "FAIL " << name << "\n";
		++g_Failures;
	}
}

void ExpectEq(const char* name, int got, int want)
{
	if (got != want)
	{
		std::cerr << "FAIL " << name << " got " << got << " want " << want << "\n";
		++g_Failures;
	}
}

void ExpectEq(const char* name, const std::string& got, const std::string& want)
{
	if (got != want)
	{
		std::cerr << "FAIL " << name << " got [" << got << "] want [" << want << "]\n";
		++g_Failures;
	}
}

} // namespace

int main()
{
	using namespace ESLocalSquawks;

	int code = 0;
	Expect(ParseSquawkCode("7201", code) && code == 7201, "parse 7201");
	Expect(!ParseSquawkCode("7208", code), "reject digit 8");
	Expect(!ParseSquawkCode("720", code), "reject short code");
	Expect(!ParseSquawkCode("07201", code), "reject five digits");

	int start = 0;
	int end = 0;
	Expect(ParseRangeText("5530 5535", start, end) && start == 5530 && end == 5535, "range with a space");
	Expect(ParseRangeText("5530-5535", start, end) && start == 5530 && end == 5535, "range with a hyphen");
	Expect(ParseRangeText("5530 5535 ESLocalSquawks", start, end) && start == 5530 && end == 5535, "range ignores a trailing callsign");
	Expect(ParseRangeText("5530|5535", start, end) && end == 5535, "range split by a bar");
	Expect(!ParseRangeText("5535 5530", start, end), "inverted typed range");
	Expect(!ParseRangeText("5538 5539", start, end), "digit 8 is not a squawk");
	Expect(!ParseRangeText("5530", start, end), "one code is not a range");

	ExpectEq("7207 octal", OctalValue(7207), 7 * 512 + 2 * 64 + 7);
	ExpectEq("7210 octal", OctalValue(7210), OctalValue(7207) + 1);
	ExpectEq("display 7210", DisplayFromOctal(OctalValue(7207) + 1), 7210);
	ExpectEq("format", FormatCode(201), std::string("0201"));

	bool truncated = true;
	std::vector<int> block = ExpandRange(7207, 7210, 64, truncated);
	Expect(!truncated, "small range is not truncated");
	ExpectEq("block size", static_cast<int>(block.size()), 2);
	ExpectEq("block first", block[0], 7207);
	ExpectEq("block second", block[1], 7210);

	block = ExpandRange(7201, 7277, 512, truncated);
	ExpectEq("7201-7277 count", static_cast<int>(block.size()), 63);
	Expect(!truncated, "63 codes fit");
	ExpectEq("range starts", block.front(), 7201);
	ExpectEq("range ends", block.back(), 7277);

	block = ExpandRange(7201, 7204, 2, truncated);
	Expect(truncated, "cap truncates");
	ExpectEq("capped size", static_cast<int>(block.size()), 2);

	block = ExpandRange(7277, 7201, 64, truncated);
	Expect(block.empty(), "inverted range is empty");
	block = ExpandRange(7208, 7210, 64, truncated);
	Expect(block.empty(), "illegal start is empty");

	const char* ese =
		"; comment\n"
		"[POSITIONS]\n"
		"EGLL_N_APP:London Control:119.730:LN:N:EGLL:APP:-:-:7201:7277\n"
		"EGLL_S_APP:London Control:119.430:LS:S:EGLL:APP:-:-:7301:7377\n"
		"EGLL_DEL:Heathrow Delivery:121.970:DL:-:EGLL:DEL:-:-:7201:7207\n"
		"LHCC:Budapest Radar:133.200:BUD:-:LHCC:CTR:-:-::\n"
		"ARGES_TOP:Bucharest Radar:121.170:AST:A:LRBB:CTR:-:-:5401:5477\n"
		"[SIDS]\n"
		"EGLL_N_APP:should not parse:119.730:LN:N:EGLL:APP:-:-:1111:1111\n";

	const std::vector<PositionLine> positions = ParseEsePositions(ese);
	ExpectEq("position count", static_cast<int>(positions.size()), 5);
	Expect(positions[0].hasRange, "heathrow north has a range");
	ExpectEq("north span count", static_cast<int>(positions[0].spans.size()), 1);
	Expect(positions[0].spans[0].start == 7201 && positions[0].spans[0].end == 7277, "north span matches the first pair");

	const char* multi =
		"[POSITIONS]\n"
		"EGKK_APP:Gatwick Director:126.820:KK:D:EGKK:APP:-:-:7200:7207:7210:7217:N051.08.51.000:W000.11.24.000\n"
		"EGKK_ONE:Gatwick:126.820:K1:D:EGKK:APP:-:-:7200:7207:N051.08.51.000:W000.11.24.000\n"
		"EGKK_BAD:Gatwick:126.825:K2:D:EGKK:APP:-:-:7200:7207:7217:7210:7301:7307\n"
		"EGKK_TWO:Gatwick:126.825:K3:D:EGKK:APP:-:-:7301:7304:7310:7312\n";
	const std::vector<PositionLine> more = ParseEsePositions(multi);
	ExpectEq("multi count", static_cast<int>(more.size()), 4);
	ExpectEq("two spans before the visibility point", static_cast<int>(more[0].spans.size()), 2);
	Expect(more[0].hasRange && more[0].squawkStart == 7200 && more[0].squawkEnd == 7207, "first pair stays the primary range");
	Expect(more[0].spans[1].start == 7210 && more[0].spans[1].end == 7217, "second pair is kept");
	ExpectEq("visibility point stops the scan", static_cast<int>(more[1].spans.size()), 1);
	ExpectEq("inverted pair stops the scan", static_cast<int>(more[2].spans.size()), 1);
	Expect(more[2].spans[0].end == 7207, "codes after an inverted pair are ignored");
	ExpectEq("two spans and no visibility point", static_cast<int>(more[3].spans.size()), 2);
	Expect(more[3].spans[1].start == 7310 && more[3].spans[1].end == 7312, "second span without a visibility point");

	std::vector<CodeSpan> spans;
	Expect(ParseRangeList("7201-7207,7301-7310", spans), "comma ranges");
	ExpectEq("comma count", static_cast<int>(spans.size()), 2);
	Expect(spans[0].start == 7201 && spans[0].end == 7207 && spans[1].start == 7301 && spans[1].end == 7310, "comma values");
	Expect(ParseRangeList("7201 7207 7301 7310", spans), "paired codes");
	ExpectEq("paired count", static_cast<int>(spans.size()), 2);
	Expect(ParseRangeList("7201, 7305", spans), "single codes");
	Expect(spans.size() == 2 && spans[0].start == 7201 && spans[0].end == 7201 && spans[1].start == 7305, "a comma piece with one code is that code");
	Expect(!ParseRangeList("7201 7207 7301", spans), "an odd number of codes is not a range list");
	Expect(!ParseRangeList("7201-7207,7310-7301", spans), "an inverted piece rejects the list");
	Expect(ParseRangeList("5530 5535 ESLocalSquawks", spans) && spans.size() == 1, "a trailing name is not a code");
	Expect(!ParseRangeText("7201 7207 7301 7310", start, end), "two ranges are not a single range");

	CodeSpan only;
	only.start = 7201;
	only.end = 7201;
	ExpectEq("format one code", FormatSpan(only), std::string("7201"));
	ExpectEq("format span", FormatSpan(spans[0]), std::string("5530-5535"));
	spans[0].start = 7200;
	spans[0].end = 7207;
	spans.resize(2);
	spans[1].start = 7301;
	spans[1].end = 7310;
	ExpectEq("format list", FormatSpanList(spans), std::string("7200-7207, 7301-7310"));

	bool spanTruncated = false;
	std::vector<CodeSpan> blocks;
	CodeSpan firstSpan;
	firstSpan.start = 7201;
	firstSpan.end = 7204;
	CodeSpan secondSpan;
	secondSpan.start = 7301;
	secondSpan.end = 7304;
	blocks.push_back(firstSpan);
	blocks.push_back(secondSpan);
	std::vector<int> joined = ExpandSpans(blocks, 512, spanTruncated);
	Expect(!spanTruncated, "both spans fit");
	ExpectEq("joined size", static_cast<int>(joined.size()), 8);
	ExpectEq("joined first", joined.front(), 7201);
	ExpectEq("joined across the gap", joined[4], 7301);
	ExpectEq("joined last", joined.back(), 7304);
	joined = ExpandSpans(blocks, 6, spanTruncated);
	Expect(spanTruncated, "the cap stops in the second span");
	ExpectEq("capped joined size", static_cast<int>(joined.size()), 6);
	ExpectEq("capped joined last", joined.back(), 7302);
	joined = ExpandSpans(blocks, 4, spanTruncated);
	Expect(spanTruncated, "a full first span still counts as truncated");
	ExpectEq("first span only", static_cast<int>(joined.size()), 4);
	ExpectEq("stopped at the end of the first span", joined.back(), 7204);
	ExpectEq("north end", positions[0].squawkEnd, 7277);
	Expect(!positions[3].hasRange, "empty range is not a range");
	ExpectEq("bucharest id", positions[4].identifier, std::string("AST"));

	ControllerIdentity north;
	north.callsign = "EGLL_N_APP";
	north.frequency = 119.730;
	north.positionId = "LN";
	north.identified = true;
	const PositionLine* match = BestPosition(positions, north);
	Expect(match != NULL && match->squawkStart == 7201, "north callsign matches the north range");

	ControllerIdentity south;
	south.callsign = "EGLL_S_APP";
	south.frequency = 119.430;
	const PositionLine* southMatch = BestPosition(positions, south);
	Expect(southMatch != NULL && southMatch->squawkStart == 7301, "south does not take the north range");

	ControllerIdentity delivery;
	delivery.callsign = "egll_del";
	delivery.frequency = 121.970;
	const PositionLine* deliveryMatch = BestPosition(positions, delivery);
	Expect(deliveryMatch != NULL && deliveryMatch->squawkEnd == 7207, "delivery matches with a blank middle letter");

	ControllerIdentity bucharest;
	bucharest.callsign = "LRBB_A_CTR";
	bucharest.frequency = 121.170;
	bucharest.positionId = "AST";
	bucharest.identified = true;
	const PositionLine* bucharestMatch = BestPosition(positions, bucharest);
	Expect(bucharestMatch != NULL && bucharestMatch->squawkStart == 5401, "prefix/middle/suffix login matches");

	ControllerIdentity observer;
	observer.callsign = "EGLL_OBS";
	observer.frequency = 199.980;
	Expect(BestPosition(positions, observer) == NULL, "observer matches nothing");

	std::vector<int> range = ExpandRange(7201, 7210, 64, truncated);
	std::vector<int> used;
	used.push_back(7202);
	used.push_back(7207);
	used.push_back(9999);

	std::vector<CodeRow> struck = BuildRows(range, used, UsedStyle::Strike, 0);
	ExpectEq("strike keeps every code", static_cast<int>(struck.size()), static_cast<int>(range.size()));
	Expect(struck[1].code == 7202 && struck[1].used, "7202 is struck");
	Expect(struck[0].code == 7201 && !struck[0].used, "7201 stays free");

	std::vector<CodeRow> hidden = BuildRows(range, used, UsedStyle::Hide, 0);
	ExpectEq("hide drops two", static_cast<int>(hidden.size()), static_cast<int>(range.size()) - 2);
	ExpectEq("hide starts at the next free code", hidden[0].code, 7201);
	ExpectEq("7202 is gone", hidden[1].code, 7203);

	std::vector<CodeRow> first = BuildRows(range, used, UsedStyle::Hide, 4);
	ExpectEq("first four free", static_cast<int>(first.size()), 4);
	ExpectEq("first free code", first[0].code, 7201);
	ExpectEq("fourth free code", first[3].code, 7205);

	std::vector<CodeRow> firstStruck = BuildRows(range, used, UsedStyle::Strike, 4);
	ExpectEq("first four of the block", firstStruck[3].code, 7204);
	Expect(firstStruck[1].used, "the used code inside the window stays");

	ExpectEq("free count", CountFree(range, used), static_cast<int>(range.size()) - 2);
	ExpectEq("without spans it is one range", struck.back().span, 0);

	std::vector<CodeSpan> yeovilton;
	Expect(ParseRangeList("7402-7436,4320-4327,4370-4377", yeovilton), "three ranges");
	bool threeTruncated = false;
	const std::vector<int> three = ExpandSpans(yeovilton, 512, threeTruncated);
	const std::vector<CodeRow> split = BuildRows(three, std::vector<int>(), UsedStyle::Strike, 0, yeovilton);
	ExpectEq("three ranges of codes", static_cast<int>(split.size()), 45);
	Expect(split[28].code == 7436 && split[28].span == 0, "7436 ends the first range");
	Expect(split[29].code == 4320 && split[29].span == 1, "4320 starts the second range");
	Expect(split[36].code == 4327 && split[36].span == 1, "4327 ends the second range");
	Expect(split[37].code == 4370 && split[37].span == 2, "4370 starts the third range");

	const std::vector<int> second = ExpandSpans({ yeovilton[1] }, 512, threeTruncated);
	const std::vector<CodeRow> gap = BuildRows(three, second, UsedStyle::Hide, 0, yeovilton);
	Expect(gap[28].span == 0 && gap[29].code == 4370 && gap[29].span == 2, "a range with no free code is skipped");

	std::vector<CodeSpan> overlap;
	Expect(ParseRangeList("7201-7203,7202-7204", overlap), "overlapping ranges");
	const std::vector<CodeRow> twice = BuildRows(
		ExpandSpans(overlap, 512, threeTruncated), std::vector<int>(), UsedStyle::Strike, 0, overlap);
	Expect(twice[2].span == 0 && twice[3].code == 7202 && twice[3].span == 1, "overlapping ranges stay apart");

	CodeSpan named;
	named.start = 7476;
	named.end = 7503;
	const std::vector<int> assignable = AssignableCodes(named, { 7501, 7476 });
	Expect(assignable == std::vector<int>({ 7477, 7502, 7503 }), "assignable codes skip taken and emergency ones");
	named.end = 7476;
	Expect(AssignableCodes(named, { 7476 }).empty(), "a full range has nothing to assign");

	RangeNames names;
	names[std::make_pair(7402, 7436)] = "Radar: A,B=100%";
	names[std::make_pair(12, 17)] = "Caf\xE9";
	const std::string stored = FormatRangeNames(names);
	ExpectEq("stored names", stored, std::string("0012-0017=Caf%E9,7402-7436=Radar%3A A%2CB%3D100%25"));
	Expect(ParseRangeNames(stored) == names, "names survive the settings file");
	Expect(ParseRangeNames("").empty(), "no names");
	Expect(ParseRangeNames("junk,7401=x,7402-7436=").empty(), "damaged names are dropped");
	named.start = 7402;
	named.end = 7436;
	names[std::make_pair(7402, 7436)] = "Radar";
	ExpectEq("named span", FormatNamedSpan(named, names), std::string("Radar 7402-7436"));
	ExpectEq("span without a name", FormatNamedSpan(named, RangeNames()), std::string("7402-7436"));

	const char* profile =
		"LastSession\tcallsign\tEGLL_N_APP\n"
		"Settings\tSettingsfile\t\\..\\Data\\Settings\\General.txt\n"
		"Settings\tsector\tUK\\Data\\Sector\\UK_2026_12.sct\n";
	const std::vector<ProfileEntry> entries = ParseProfile(profile);
	ExpectEq(
		"sector path",
		ProfileValue(entries, "Settings", "sector"),
		std::string("UK\\Data\\Sector\\UK_2026_12.sct"));
	ExpectEq(
		"general settings key",
		ProfileValue(entries, "Settings", "Settingsfile"),
		std::string("\\..\\Data\\Settings\\General.txt"));

	const std::vector<std::string> relative = CandidatePaths(
		"C:\\EuroScope\\UK\\Leeds",
		"C:\\EuroScope",
		"C:\\EuroScope",
		"\\..\\Data\\Settings\\General.txt");
	ExpectEq("profile-relative count", static_cast<int>(relative.size()), 1);
	ExpectEq(
		"profile-relative settings",
		relative[0],
		std::string("C:\\EuroScope\\UK\\Data\\Settings\\General.txt"));

	const std::vector<std::string> sector = CandidatePaths(
		"C:\\EuroScope\\UK\\Leeds",
		"C:\\EuroScope",
		"C:\\EuroScope",
		"UK\\Data\\Sector\\UK_2026_12.sct");
	Expect(!sector.empty(), "sector has candidates");
	ExpectEq(
		"sector against the executable",
		sector[0],
		std::string("C:\\EuroScope\\UK\\Data\\Sector\\UK_2026_12.sct"));
	ExpectEq("ese sibling", EseSibling(sector[0]), std::string("C:\\EuroScope\\UK\\Data\\Sector\\UK_2026_12.ese"));
	ExpectEq("sct2 sibling", EseSibling("D:\\Pack\\UK.sct2"), std::string("D:\\Pack\\UK.ese"));

	const std::vector<std::string> absolute = CandidatePaths(
		"C:\\EuroScope\\UK\\Leeds",
		"C:\\EuroScope",
		"C:\\EuroScope",
		"D:\\Sectors\\UK.sct");
	ExpectEq("absolute path", absolute.size() == 1 ? absolute[0] : std::string(), std::string("D:\\Sectors\\UK.sct"));

	if (g_Failures != 0)
	{
		std::cerr << g_Failures << " failure(s)\n";
		return 1;
	}
	std::cout << "squawk ok\n";
	return 0;
}
