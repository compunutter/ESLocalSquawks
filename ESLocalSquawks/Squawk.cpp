#include "Squawk.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace ESLocalSquawks
{
namespace
{

std::string Trim(const std::string& text)
{
	std::size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])))
		++begin;
	std::size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
		--end;
	return text.substr(begin, end - begin);
}

std::string Upper(std::string text)
{
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		unsigned char character = static_cast<unsigned char>(text[i]);
		if (character >= 'a' && character <= 'z')
			text[i] = static_cast<char>(character - 'a' + 'A');
	}
	return text;
}

bool SameText(const std::string& left, const std::string& right)
{
	return Upper(left) == Upper(right);
}

std::vector<std::string> SplitChar(const std::string& text, char separator)
{
	std::vector<std::string> parts;
	std::string current;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == separator)
		{
			parts.push_back(current);
			current.clear();
		}
		else
		{
			current.push_back(text[i]);
		}
	}
	parts.push_back(current);
	return parts;
}

bool IsSeparator(char character)
{
	return character == '\\' || character == '/';
}

char PreferredSeparator(const std::string& text)
{
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\\' || text[i] == '/')
			return text[i];
	}
	return '\\';
}

std::string NormalizePath(const std::string& text)
{
	if (text.empty())
		return text;

	const char separator = PreferredSeparator(text);
	std::vector<std::string> parts;
	std::string current;
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		if (IsSeparator(text[i]))
		{
			parts.push_back(current);
			current.clear();
		}
		else
		{
			current.push_back(text[i]);
		}
	}
	parts.push_back(current);

	std::vector<std::string> stack;
	const bool absolute = !text.empty() && IsSeparator(text[0]);
	const bool drive = parts.size() > 0 && parts[0].size() == 2 && parts[0][1] == ':';
	for (std::size_t i = 0; i < parts.size(); ++i)
	{
		if (parts[i].empty() || parts[i] == ".")
			continue;
		if (parts[i] == "..")
		{
			if (!stack.empty() && stack.back() != "..")
				stack.pop_back();
			else if (!absolute && !drive)
				stack.push_back(parts[i]);
			continue;
		}
		stack.push_back(parts[i]);
	}

	std::string out;
	if (absolute)
		out.push_back(separator);
	for (std::size_t i = 0; i < stack.size(); ++i)
	{
		if (i > 0)
			out.push_back(separator);
		out += stack[i];
	}
	if (out.empty() && absolute)
		out.push_back(separator);
	return out;
}

std::string JoinPath(const std::string& directory, const std::string& relative)
{
	if (directory.empty())
		return NormalizePath(relative);
	const char separator = PreferredSeparator(directory + relative);
	std::string combined = directory;
	if (!IsSeparator(combined[combined.size() - 1]))
		combined.push_back(separator);
	combined += relative;
	return NormalizePath(combined);
}

bool BlankToken(const std::string& text)
{
	return text.empty() || text == "-";
}

bool FrequencyClose(double left, double right)
{
	if (left < 100.0 || right < 100.0)
		return false;
	// 199.980 is EuroScope's "no primary frequency".
	if (left >= 199.0 || right >= 199.0)
		return false;
	double delta = left - right;
	if (delta < 0.0)
		delta = -delta;
	return delta < 0.002;
}

bool CallsignMatches(const std::string& callsign, const PositionLine& line)
{
	const std::string cs = Upper(callsign);
	if (cs.empty())
		return false;
	if (SameText(cs, line.name))
		return true;

	const std::string prefix = BlankToken(line.prefix) ? std::string() : Upper(line.prefix);
	const std::string suffix = BlankToken(line.suffix) ? std::string() : Upper(line.suffix);
	const std::string middle = BlankToken(line.middle) ? std::string() : Upper(line.middle);
	if (prefix.empty() && suffix.empty())
		return false;
	if (!prefix.empty() && (cs.size() < prefix.size() || cs.compare(0, prefix.size(), prefix) != 0))
		return false;
	if (!suffix.empty() && (cs.size() < suffix.size() || cs.compare(cs.size() - suffix.size(), suffix.size(), suffix) != 0))
		return false;
	if (cs.size() < prefix.size() + suffix.size())
		return false;

	if (!middle.empty())
	{
		const std::string mid = cs.substr(prefix.size(), cs.size() - prefix.size() - suffix.size());
		if (mid != "_" + middle + "_" && mid != "_" + middle && mid != middle + "_" && mid != middle)
			return false;
	}
	return true;
}

bool ContainsUsed(const std::vector<int>& used, int code)
{
	return std::binary_search(used.begin(), used.end(), code);
}

} // namespace

bool ParseSquawkCode(const std::string& text, int& code)
{
	if (text.size() != 4)
		return false;
	int value = 0;
	for (std::size_t i = 0; i < 4; ++i)
	{
		if (text[i] < '0' || text[i] > '7')
			return false;
		value = value * 10 + (text[i] - '0');
	}
	code = value;
	return true;
}

void CollectCodes(const std::string& text, std::vector<int>& codes)
{
	std::string token;
	for (std::size_t i = 0; i <= text.size(); ++i)
	{
		const bool digit = i < text.size() && text[i] >= '0' && text[i] <= '9';
		if (digit)
		{
			token.push_back(text[i]);
			continue;
		}
		if (!token.empty())
		{
			int code = 0;
			if (ParseSquawkCode(token, code))
				codes.push_back(code);
			token.clear();
		}
	}
}

bool SpansFromPairs(const std::vector<int>& codes, std::vector<CodeSpan>& spans)
{
	if (codes.empty() || (codes.size() % 2) != 0)
		return false;
	for (std::size_t i = 0; i < codes.size(); i += 2)
	{
		if (OctalValue(codes[i]) < 0 || OctalValue(codes[i + 1]) < OctalValue(codes[i]))
			return false;
		CodeSpan span;
		span.start = codes[i];
		span.end = codes[i + 1];
		spans.push_back(span);
	}
	return true;
}

bool ParseRangeList(const std::string& text, std::vector<CodeSpan>& spans)
{
	spans.clear();
	if (text.find(',') != std::string::npos)
	{
		std::size_t cursor = 0;
		while (cursor <= text.size())
		{
			std::size_t cut = text.find(',', cursor);
			if (cut == std::string::npos)
				cut = text.size();
			const std::string piece = text.substr(cursor, cut - cursor);
			cursor = cut + 1;

			std::vector<int> codes;
			CollectCodes(piece, codes);
			if (codes.empty())
			{
				if (cursor > text.size())
					break;
				continue;
			}
			if (codes.size() == 1)
			{
				if (OctalValue(codes[0]) < 0)
					return false;
				CodeSpan span;
				span.start = codes[0];
				span.end = codes[0];
				spans.push_back(span);
			}
			else if (!SpansFromPairs(codes, spans))
			{
				return false;
			}

			if (cursor > text.size())
				break;
		}
		return !spans.empty();
	}

	std::vector<int> codes;
	CollectCodes(text, codes);
	return SpansFromPairs(codes, spans);
}

bool ParseRangeText(const std::string& text, int& start, int& end)
{
	std::vector<CodeSpan> spans;
	if (!ParseRangeList(text, spans) || spans.size() != 1 || spans[0].start == spans[0].end)
		return false;
	start = spans[0].start;
	end = spans[0].end;
	return true;
}

int OctalValue(int display)
{
	if (display < 0 || display > 7777)
		return -1;
	int value = 0;
	int place = 1;
	int remaining = display;
	for (int digit = 0; digit < 4; ++digit)
	{
		int piece = remaining % 10;
		if (piece > 7)
			return -1;
		value += piece * place;
		place *= 8;
		remaining /= 10;
	}
	if (remaining != 0)
		return -1;
	return value;
}

int DisplayFromOctal(int value)
{
	if (value < 0 || value > 4095)
		return -1;
	int display = 0;
	int place = 1;
	int remaining = value;
	while (remaining > 0)
	{
		display += (remaining % 8) * place;
		remaining /= 8;
		place *= 10;
	}
	return display;
}

std::string FormatCode(int code)
{
	std::string text(4, '0');
	int remaining = code;
	for (int i = 3; i >= 0; --i)
	{
		text[static_cast<std::size_t>(i)] = static_cast<char>('0' + (remaining % 10));
		remaining /= 10;
	}
	return text;
}

std::string FormatSpan(const CodeSpan& span)
{
	if (span.start == span.end)
		return FormatCode(span.start);
	return FormatCode(span.start) + "-" + FormatCode(span.end);
}

std::string FormatSpanList(const std::vector<CodeSpan>& spans)
{
	std::string text;
	for (std::size_t i = 0; i < spans.size(); ++i)
	{
		if (i != 0)
			text += ", ";
		text += FormatSpan(spans[i]);
	}
	return text;
}

std::vector<int> ExpandRange(int start, int end, int cap, bool& truncated)
{
	truncated = false;
	const int first = OctalValue(start);
	const int last = OctalValue(end);
	if (first < 0 || last < 0 || first > last || cap < 1)
		return std::vector<int>();

	const int total = last - first + 1;
	int count = total;
	if (count > cap)
	{
		truncated = true;
		count = cap;
	}

	std::vector<int> codes;
	codes.reserve(static_cast<std::size_t>(count));
	for (int i = 0; i < count; ++i)
		codes.push_back(DisplayFromOctal(first + i));
	return codes;
}

std::vector<int> ExpandSpans(const std::vector<CodeSpan>& spans, int cap, bool& truncated)
{
	truncated = false;
	std::vector<int> codes;
	if (cap < 1)
		return codes;

	for (std::size_t i = 0; i < spans.size(); ++i)
	{
		const int room = cap - static_cast<int>(codes.size());
		if (room < 1)
		{
			truncated = true;
			break;
		}
		bool part = false;
		const std::vector<int> chunk = ExpandRange(spans[i].start, spans[i].end, room, part);
		if (part)
			truncated = true;
		codes.insert(codes.end(), chunk.begin(), chunk.end());
		if (truncated)
			break;
	}
	return codes;
}

std::vector<PositionLine> ParseEsePositions(const std::string& text)
{
	std::vector<PositionLine> lines;
	bool inPositions = false;
	std::size_t cursor = 0;
	while (cursor <= text.size())
	{
		std::size_t end = text.find('\n', cursor);
		if (end == std::string::npos)
			end = text.size();
		std::string raw = text.substr(cursor, end - cursor);
		if (!raw.empty() && raw[raw.size() - 1] == '\r')
			raw.erase(raw.size() - 1);
		cursor = end + 1;

		const std::string line = Trim(raw);
		if (line.empty())
		{
			if (cursor > text.size())
				break;
			continue;
		}
		if (line[0] == ';' || (line.size() > 1 && line[0] == '/' && line[1] == '/'))
		{
			if (cursor > text.size())
				break;
			continue;
		}
		if (line[0] == '[')
		{
			inPositions = SameText(line, "[POSITIONS]");
			if (cursor > text.size())
				break;
			continue;
		}
		if (!inPositions)
		{
			if (cursor > text.size())
				break;
			continue;
		}

		std::string body = line;
		if (body.size() >= 9 && SameText(body.substr(0, 9), "POSITION:"))
			body = body.substr(9);

		const std::vector<std::string> fields = SplitChar(body, ':');
		if (fields.size() < 7)
		{
			if (cursor > text.size())
				break;
			continue;
		}

		PositionLine parsed;
		parsed.name = Trim(fields[0]);
		parsed.radio = Trim(fields[1]);
		parsed.frequency = 0.0;
		if (!fields[2].empty())
		{
			const std::string frequency = Trim(fields[2]);
			bool numeric = !frequency.empty();
			for (std::size_t i = 0; i < frequency.size(); ++i)
			{
				if ((frequency[i] < '0' || frequency[i] > '9') && frequency[i] != '.')
					numeric = false;
			}
			if (numeric)
				parsed.frequency = std::atof(frequency.c_str());
		}
		parsed.identifier = Trim(fields[3]);
		parsed.middle = Trim(fields[4]);
		parsed.prefix = Trim(fields[5]);
		parsed.suffix = Trim(fields[6]);
		if (fields.size() >= 11)
		{
			for (std::size_t field = 9; field + 1 < fields.size(); field += 2)
			{
				int start = 0;
				int finish = 0;
				if (!ParseSquawkCode(Trim(fields[field]), start) || !ParseSquawkCode(Trim(fields[field + 1]), finish))
					break;
				if (OctalValue(start) < 0 || OctalValue(finish) < OctalValue(start))
					break;
				CodeSpan span;
				span.start = start;
				span.end = finish;
				parsed.spans.push_back(span);
			}
			if (!parsed.spans.empty())
			{
				parsed.squawkStart = parsed.spans.front().start;
				parsed.squawkEnd = parsed.spans.front().end;
				parsed.hasRange = true;
			}
		}
		if (!parsed.name.empty())
			lines.push_back(parsed);

		if (cursor > text.size())
			break;
	}
	return lines;
}

int MatchScore(const PositionLine& line, const ControllerIdentity& who)
{
	int score = 0;
	if (CallsignMatches(who.callsign, line))
	{
		score += 100;
		if (!BlankToken(line.prefix))
			score += static_cast<int>(line.prefix.size());
		if (!BlankToken(line.suffix))
			score += static_cast<int>(line.suffix.size());
		if (!BlankToken(line.middle))
			score += 5;
	}
	if (who.identified && !who.positionId.empty() && SameText(who.positionId, line.identifier))
		score += 200;
	if (FrequencyClose(who.frequency, line.frequency))
		score += 40;
	// Frequency on its own is not enough: several positions can share one.
	if (score < 100)
		return 0;
	return score;
}

const PositionLine* BestPosition(
	const std::vector<PositionLine>& lines,
	const ControllerIdentity& who)
{
	const PositionLine* best = NULL;
	int bestScore = 0;
	for (std::size_t i = 0; i < lines.size(); ++i)
	{
		const int score = MatchScore(lines[i], who);
		if (score > bestScore)
		{
			bestScore = score;
			best = &lines[i];
		}
	}
	return best;
}

std::vector<CodeRow> BuildRows(
	const std::vector<int>& range,
	const std::vector<int>& used,
	UsedStyle style,
	int limit,
	const std::vector<CodeSpan>& spans)
{
	std::vector<int> sorted = used;
	std::sort(sorted.begin(), sorted.end());
	sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

	std::vector<CodeRow> rows;
	std::size_t span = 0;
	int spanFirst = 0;	// where the current span starts in range
	for (std::size_t i = 0; i < range.size(); ++i)
	{
		// Counted rather than looked up by code, because spans may overlap.
		while (span + 1 < spans.size())
		{
			const int length = OctalValue(spans[span].end) - OctalValue(spans[span].start) + 1;
			if (static_cast<int>(i) < spanFirst + length)
				break;
			spanFirst += length;
			++span;
		}
		const bool worn = ContainsUsed(sorted, range[i]);
		if (worn && style == UsedStyle::Hide)
			continue;
		CodeRow row;
		row.code = range[i];
		row.used = worn;
		row.span = static_cast<int>(span);
		rows.push_back(row);
		if (limit > 0 && static_cast<int>(rows.size()) >= limit)
			break;
	}
	return rows;
}

int CountFree(const std::vector<int>& range, const std::vector<int>& used)
{
	std::vector<int> sorted = used;
	std::sort(sorted.begin(), sorted.end());
	sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
	int freeCodes = 0;
	for (std::size_t i = 0; i < range.size(); ++i)
	{
		if (!ContainsUsed(sorted, range[i]))
			++freeCodes;
	}
	return freeCodes;
}

std::vector<int> AssignableCodes(const CodeSpan& span, const std::vector<int>& taken)
{
	std::vector<int> sorted = taken;
	sorted.push_back(7500);
	sorted.push_back(7600);
	sorted.push_back(7700);
	std::sort(sorted.begin(), sorted.end());

	bool truncated = false;
	std::vector<int> codes;
	for (const int code : ExpandRange(span.start, span.end, 4096, truncated))
	{
		if (!ContainsUsed(sorted, code))
			codes.push_back(code);
	}
	return codes;
}

std::string NameOf(const RangeNames& names, const CodeSpan& span)
{
	const RangeNames::const_iterator found = names.find(std::make_pair(span.start, span.end));
	return found == names.end() ? std::string() : found->second;
}

std::string FormatNamedSpan(const CodeSpan& span, const RangeNames& names)
{
	const std::string name = NameOf(names, span);
	return name.empty() ? FormatSpan(span) : name + " " + FormatSpan(span);
}

std::string FormatRangeNames(const RangeNames& names)
{
	const char* digits = "0123456789ABCDEF";
	std::string text;
	for (const RangeNames::value_type& entry : names)
	{
		if (entry.second.empty())
			continue;
		if (!text.empty())
			text += ",";
		text += FormatCode(entry.first.first) + "-" + FormatCode(entry.first.second) + "=";
		for (const char character : entry.second)
		{
			const unsigned char byte = static_cast<unsigned char>(character);
			if (byte < 0x20 || byte > 0x7E || std::string(":%,=|").find(character) != std::string::npos)
			{
				text += '%';
				text += digits[byte / 16];
				text += digits[byte % 16];
			}
			else
				text += character;
		}
	}
	return text;
}

RangeNames ParseRangeNames(const std::string& text)
{
	RangeNames names;
	for (const std::string& entry : SplitChar(text, ','))
	{
		const std::size_t equals = entry.find('=');
		std::vector<int> codes;
		CollectCodes(entry.substr(0, equals), codes);
		if (equals == std::string::npos || codes.size() != 2)
			continue;

		std::string name;
		for (std::size_t i = equals + 1; i < entry.size(); ++i)
		{
			if (entry[i] == '%' && i + 2 < entry.size()
				&& std::isxdigit(static_cast<unsigned char>(entry[i + 1]))
				&& std::isxdigit(static_cast<unsigned char>(entry[i + 2])))
			{
				name += static_cast<char>(std::strtol(entry.substr(i + 1, 2).c_str(), NULL, 16));
				i += 2;
			}
			else
				name += entry[i];
		}
		if (!Trim(name).empty())
			names[std::make_pair(codes[0], codes[1])] = Trim(name);
	}
	return names;
}

std::vector<ProfileEntry> ParseProfile(const std::string& text)
{
	std::vector<ProfileEntry> entries;
	std::size_t cursor = 0;
	while (cursor <= text.size())
	{
		std::size_t end = text.find('\n', cursor);
		if (end == std::string::npos)
			end = text.size();
		std::string raw = text.substr(cursor, end - cursor);
		if (!raw.empty() && raw[raw.size() - 1] == '\r')
			raw.erase(raw.size() - 1);
		cursor = end + 1;

		if (!Trim(raw).empty() && Trim(raw)[0] != ';')
		{
			const std::vector<std::string> fields = SplitChar(raw, '\t');
			if (fields.size() >= 3)
			{
				ProfileEntry entry;
				entry.section = Trim(fields[0]);
				entry.key = Trim(fields[1]);
				entry.value = fields[2];
				// Keep inner spaces in the path, but drop a trailing CR already handled.
				while (!entry.value.empty() && (entry.value[entry.value.size() - 1] == ' ' || entry.value[entry.value.size() - 1] == '\t'))
					entry.value.erase(entry.value.size() - 1);
				entries.push_back(entry);
			}
		}
		if (cursor > text.size())
			break;
	}
	return entries;
}

std::string ProfileValue(
	const std::vector<ProfileEntry>& entries,
	const std::string& section,
	const std::string& key)
{
	for (std::size_t i = 0; i < entries.size(); ++i)
	{
		if (SameText(entries[i].section, section) && SameText(entries[i].key, key))
			return entries[i].value;
	}
	return std::string();
}

std::vector<std::string> CandidatePaths(
	const std::string& profileDirectory,
	const std::string& executableDirectory,
	const std::string& workingDirectory,
	const std::string& raw)
{
	std::vector<std::string> paths;
	const std::string trimmed = Trim(raw);
	if (trimmed.empty())
		return paths;

	const bool rooted = IsSeparator(trimmed[0]) || (trimmed.size() > 1 && trimmed[1] == ':');
	const bool profileRelative =
		trimmed.size() > 1 && IsSeparator(trimmed[0]) && trimmed[1] == '.';

	if (profileRelative)
	{
		paths.push_back(JoinPath(profileDirectory, trimmed.substr(1)));
		return paths;
	}
	if (rooted)
	{
		paths.push_back(NormalizePath(trimmed));
		return paths;
	}

	if (!executableDirectory.empty())
		paths.push_back(JoinPath(executableDirectory, trimmed));
	if (!workingDirectory.empty())
		paths.push_back(JoinPath(workingDirectory, trimmed));
	if (!profileDirectory.empty())
		paths.push_back(JoinPath(profileDirectory, trimmed));

	std::string parent = profileDirectory;
	for (int level = 0; level < 3 && !parent.empty(); ++level)
	{
		const std::string next = JoinPath(parent, "..");
		if (next == parent || next.empty())
			break;
		parent = next;
		paths.push_back(JoinPath(parent, trimmed));
	}
	return paths;
}

std::string EseSibling(const std::string& sectorPath)
{
	std::string path = sectorPath;
	const std::size_t slash = path.find_last_of("\\/");
	const std::size_t dot = path.find_last_of('.');
	if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
		path.erase(dot);
	path += ".ese";
	return path;
}

} // namespace ESLocalSquawks
