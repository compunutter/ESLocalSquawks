#include "Plugin.hpp"
#include "RadarScreen.hpp"
#include "Files.hpp"
#include "RangeDialog.hpp"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace
{

const int kRangeCap = 512;

const int kFunctionHide = 1;
const int kFunctionStrike = 2;
const int kFunctionAll = 3;
const int kFunctionLimit4 = 4;
const int kFunctionLimit6 = 6;
const int kFunctionLimit8 = 8;
const int kFunctionLimit10 = 10;
const int kFunctionLimit12 = 12;
const int kFunctionOneColumn = 21;
const int kFunctionTwoColumns = 22;
const int kFunctionFourColumns = 23;
const int kFunctionReload = 30;
const int kFunctionHideList = 31;
const int kFunctionAuto = 32;
const int kFunctionCollapse = 33;
const int kFunctionSettings = 34;
const int kFunctionAssign = 40;			// the one that can be put on a list column or a tag item
const int kFunctionAssignRange = 1000;	// and the ranges of its menu, counted from here
const int kMostRanges = 1000;

// The timer has no other way to know the plugin.
CLocalSquawksPlugin* g_SettingsFor = NULL;

std::string Trim(const std::string& text)
{
	std::size_t begin = 0;
	while (begin < text.size() && (text[begin] == ' ' || text[begin] == '\t' || text[begin] == '\r' || text[begin] == '\n'))
		++begin;
	std::size_t end = text.size();
	while (end > begin && (text[end - 1] == ' ' || text[end - 1] == '\t' || text[end - 1] == '\r' || text[end - 1] == '\n'))
		--end;
	return text.substr(begin, end - begin);
}

std::string Lower(std::string text)
{
	for (std::size_t i = 0; i < text.size(); ++i)
	{
		unsigned char character = static_cast<unsigned char>(text[i]);
		if (character >= 'A' && character <= 'Z')
			text[i] = static_cast<char>(character - 'A' + 'a');
	}
	return text;
}

bool StartsWith(const std::string& text, const char* prefix, std::string& rest)
{
	const std::string name(prefix);
	if (text.size() < name.size())
		return false;
	if (Lower(text.substr(0, name.size())) != name)
		return false;
	if (text.size() == name.size())
	{
		rest.clear();
		return true;
	}
	if (text[name.size()] != ' ' && text[name.size()] != '\t')
		return false;
	rest = Trim(text.substr(name.size()));
	return true;
}

std::string FirstWord(const std::string& text, std::string& rest)
{
	std::size_t end = 0;
	while (end < text.size() && text[end] != ' ' && text[end] != '\t')
		++end;
	rest = Trim(text.substr(end));
	return text.substr(0, end);
}

std::string EncodePath(const std::string& path)
{
	std::string encoded = path;
	for (std::size_t i = 0; i < encoded.size(); ++i)
	{
		if (encoded[i] == ':')
			encoded[i] = '|';
	}
	return encoded;
}

std::string DecodePath(const std::string& path)
{
	std::string decoded = path;
	for (std::size_t i = 0; i < decoded.size(); ++i)
	{
		if (decoded[i] == '|')
			decoded[i] = ':';
	}
	return decoded;
}

int StoredInt(const char* text, int fallback)
{
	if (text == NULL || text[0] == '\0')
		return fallback;
	int value = 0;
	int sign = 1;
	const char* cursor = text;
	if (*cursor == '-')
	{
		sign = -1;
		++cursor;
	}
	if (*cursor == '\0')
		return fallback;
	for (; *cursor != '\0'; ++cursor)
	{
		if (*cursor < '0' || *cursor > '9')
			return fallback;
		value = value * 10 + (*cursor - '0');
		if (value > 100000)
			return fallback;
	}
	return value * sign;
}

std::string CommandText(const char* sCommandLine)
{
	std::string line = Trim(sCommandLine == NULL ? "" : sCommandLine);
	const std::size_t pipe = line.find('|');
	if (pipe != std::string::npos)
	{
		const std::string after = Trim(line.substr(pipe + 1));
		if (!after.empty())
			line = after;
	}
	while (!line.empty() && line[0] == '.')
		line.erase(line.begin());
	return line;
}

std::string ExistingPath(const std::vector<std::string>& paths)
{
	for (std::size_t i = 0; i < paths.size(); ++i)
	{
		if (ESLocalSquawks::FileExists(paths[i]))
			return paths[i];
	}
	return std::string();
}

} // namespace

CLocalSquawksPlugin::CLocalSquawksPlugin()
	: EuroScopePlugIn::CPlugIn(
		EuroScopePlugIn::COMPATIBILITY_CODE,
		"ESLocalSquawks",
		ESLocalSquawks::kVersion,
		"George Complin",
		"Copyright (C) 2026 George Complin")
	, m_Visible(true)
	, m_Collapsed(false)
	, m_PreferencesLoaded(false)
	, m_UsedMode(ESLocalSquawks::UsedStyle::Strike)
	, m_Limit(0)
	, m_Columns(4)
	, m_Manual(false)
	, m_ManualStart(-1)
	, m_ManualEnd(-1)
	, m_Frequency(0.0)
	, m_Identified(false)
	, m_LoadedStamp(0)
	, m_HaveSnapshot(false)
	, m_SnapFrequency(0.0)
	, m_SnapIdentified(false)
	, m_RangeStart(-1)
	, m_RangeEnd(-1)
	, m_Truncated(false)
	, m_UpdateAtStart(true)
	, m_UpdateStarted(false)
	, m_UpdateAsked(false)
	, m_SettingsTimer(0)
	, m_SettingsOpen(false)
	, m_LastFunction(0)
	, m_LastFunctionTick(0)
{
	m_Note = "Waiting for the position";
	RegisterTagItemFunction("Assign squawk from local range", kFunctionAssign);
}

CLocalSquawksPlugin::~CLocalSquawksPlugin()
{
	if (m_SettingsTimer != 0)
		KillTimer(NULL, m_SettingsTimer);
	if (g_SettingsFor == this)
		g_SettingsFor = NULL;
	for (std::size_t i = 0; i < m_Screens.size(); ++i)
		m_Screens[i]->Detach();
	m_Screens.clear();
}

EuroScopePlugIn::CRadarScreen* CLocalSquawksPlugin::OnRadarScreenCreated(
	const char* sDisplayName,
	bool NeedRadarContent,
	bool GeoReferenced,
	bool CanBeSaved,
	bool CanBeCreated)
{
	(void)sDisplayName;
	(void)NeedRadarContent;
	(void)GeoReferenced;
	(void)CanBeSaved;
	(void)CanBeCreated;

	CLocalSquawksScreen* screen = new CLocalSquawksScreen(this);
	m_Screens.push_back(screen);
	return screen;
}

void CLocalSquawksPlugin::UnregisterScreen(CLocalSquawksScreen* screen)
{
	for (std::vector<CLocalSquawksScreen*>::iterator it = m_Screens.begin(); it != m_Screens.end(); ++it)
	{
		if (*it == screen)
		{
			m_Screens.erase(it);
			return;
		}
	}
}

void CLocalSquawksPlugin::Publish()
{
	for (std::size_t i = 0; i < m_Screens.size(); ++i)
		m_Screens[i]->RequestRefresh();
}

void CLocalSquawksPlugin::Tell(const char* message)
{
	DisplayUserMessage(
		"ESLocalSquawks",
		"ESLocalSquawks",
		message,
		true,
		true,
		false,
		false,
		false);
}

void CLocalSquawksPlugin::LoadPreferences()
{
	if (m_PreferencesLoaded)
		return;
	m_PreferencesLoaded = true;

	const char* visiblePtr = GetDataFromSettings("Visible");
	const std::string visible = visiblePtr != NULL ? visiblePtr : "";
	const char* collapsedPtr = GetDataFromSettings("Collapsed");
	const std::string collapsed = collapsedPtr != NULL ? collapsedPtr : "";
	const char* usedPtr = GetDataFromSettings("Used");
	const std::string used = usedPtr != NULL ? usedPtr : "";
	const char* limitPtr = GetDataFromSettings("Limit");
	const std::string limit = limitPtr != NULL ? limitPtr : "";
	const char* columnsPtr = GetDataFromSettings("ListColumns");
	const std::string columns = columnsPtr != NULL ? columnsPtr : "";
	const char* oldColumnsPtr = GetDataFromSettings("Columns");
	const std::string oldColumns = oldColumnsPtr != NULL ? oldColumnsPtr : "";
	const char* manualPtr = GetDataFromSettings("Manual");
	const std::string manual = manualPtr != NULL ? manualPtr : "";
	const char* startPtr = GetDataFromSettings("RangeStart");
	const std::string start = startPtr != NULL ? startPtr : "";
	const char* endPtr = GetDataFromSettings("RangeEnd");
	const std::string end = endPtr != NULL ? endPtr : "";
	const char* rangesPtr = GetDataFromSettings("Ranges");
	const std::string ranges = rangesPtr != NULL ? rangesPtr : "";
	const char* namesPtr = GetDataFromSettings("RangeNames");
	const std::string names = namesPtr != NULL ? namesPtr : "";
	const char* updatePtr = GetDataFromSettings("UpdateCheck");
	const std::string update = updatePtr != NULL ? updatePtr : "";
	const char* esePtr = GetDataFromSettings("EseFile");
	const std::string ese = esePtr != NULL ? esePtr : "";

	if (visible == "0")
		m_Visible = false;
	m_Collapsed = collapsed == "1";
	m_UpdateAtStart = update != "0";
	if (used == "hide")
		m_UsedMode = ESLocalSquawks::UsedStyle::Hide;
	if (used == "strike")
		m_UsedMode = ESLocalSquawks::UsedStyle::Strike;

	const int storedLimit = StoredInt(limit.c_str(), m_Limit);
	if (storedLimit == 0 || storedLimit == 4 || storedLimit == 6 || storedLimit == 8 || storedLimit == 10 || storedLimit == 12)
		m_Limit = storedLimit;

	// Up to 1.0.2 the setting was "Columns", and always saved. Two was the default then, so
	// only a one says that somebody chose it.
	if (columns.empty() && oldColumns == "1")
		m_Columns = 1;
	const int storedColumns = StoredInt(columns.c_str(), m_Columns);
	if (storedColumns == 1 || storedColumns == 2 || storedColumns == 4)
		m_Columns = storedColumns;

	if (!ese.empty())
		m_EseOverride = DecodePath(ese);

	m_Names = ESLocalSquawks::ParseRangeNames(names);

	// The typed ranges are kept while the position is followed, to go back to.
	if (manual == "1" || !ranges.empty())
	{
		std::vector<ESLocalSquawks::CodeSpan> spans;
		if (!ranges.empty() && ESLocalSquawks::ParseRangeList(ranges, spans))
		{
			m_Manual = manual == "1";
			m_ManualSpans = spans;
			m_ManualStart = spans.front().start;
			m_ManualEnd = spans.front().end;
		}
		else if (manual == "1")
		{
			const int rangeStart = StoredInt(start.c_str(), -1);
			const int rangeEnd = StoredInt(end.c_str(), -1);
			if (ESLocalSquawks::OctalValue(rangeStart) >= 0
				&& ESLocalSquawks::OctalValue(rangeEnd) >= ESLocalSquawks::OctalValue(rangeStart))
			{
				ESLocalSquawks::CodeSpan span;
				span.start = rangeStart;
				span.end = rangeEnd;
				m_Manual = true;
				m_ManualSpans.clear();
				m_ManualSpans.push_back(span);
				m_ManualStart = rangeStart;
				m_ManualEnd = rangeEnd;
			}
		}
	}
}

void CLocalSquawksPlugin::SavePreferences()
{
	SaveDataToSettings("Visible", "Show the local squawk list", m_Visible ? "1" : "0");
	SaveDataToSettings("Collapsed", "Show only the title bar of the local squawk list", m_Collapsed ? "1" : "0");
	SaveDataToSettings(
		"Used",
		"Hide or strike squawk codes in use",
		m_UsedMode == ESLocalSquawks::UsedStyle::Hide ? "hide" : "strike");
	SaveDataToSettings("Limit", "How many squawk codes to show (0 is all)", std::to_string(m_Limit).c_str());
	SaveDataToSettings("ListColumns", "Local squawk list columns", std::to_string(m_Columns).c_str());
	SaveDataToSettings("Manual", "Use a typed squawk range instead of the position", m_Manual ? "1" : "0");
	SaveDataToSettings(
		"Ranges",
		"Manual squawk ranges",
		ESLocalSquawks::FormatSpanList(m_ManualSpans).c_str());
	SaveDataToSettings("RangeNames", "Names of the squawk ranges", ESLocalSquawks::FormatRangeNames(m_Names).c_str());
	SaveDataToSettings(
		"RangeStart",
		"Manual squawk range start",
		m_Manual && !m_ManualSpans.empty() ? std::to_string(m_ManualSpans.front().start).c_str() : "");
	SaveDataToSettings(
		"RangeEnd",
		"Manual squawk range end",
		m_Manual && !m_ManualSpans.empty() ? std::to_string(m_ManualSpans.front().end).c_str() : "");
	SaveDataToSettings("UpdateCheck", "Look for a new version of ESLocalSquawks when EuroScope starts", m_UpdateAtStart ? "1" : "0");
	SaveDataToSettings("EseFile", "ESE file override", EncodePath(m_EseOverride).c_str());
}

void CLocalSquawksPlugin::RememberIdentity()
{
	EuroScopePlugIn::CController me = ControllerMyself();
	if (!me.IsValid())
	{
		m_Callsign.clear();
		m_PositionId.clear();
		m_Frequency = 0.0;
		m_Identified = false;
		return;
	}
	m_Callsign = me.GetCallsign() != NULL ? me.GetCallsign() : "";
	m_PositionId = me.GetPositionId() != NULL ? me.GetPositionId() : "";
	m_Frequency = me.GetPrimaryFrequency();
	m_Identified = me.GetPositionIdentified();
}

std::string CLocalSquawksPlugin::ActiveProfile() const
{
	const std::string command = ESLocalSquawks::CommandLineProfile();
	if (ESLocalSquawks::FileExists(command))
		return command;

	const std::string registry = ESLocalSquawks::RegistryProfile();
	if (ESLocalSquawks::FileExists(registry))
		return registry;

	const std::string fromExe = ESLocalSquawks::NewestProfile(ESLocalSquawks::ExecutableDirectory());
	if (!fromExe.empty())
		return fromExe;
	return ESLocalSquawks::NewestProfile(ESLocalSquawks::WorkingDirectory());
}

std::string CLocalSquawksPlugin::LocateEse(std::string& failure) const
{
	failure.clear();
	const std::string exe = ESLocalSquawks::ExecutableDirectory();
	const std::string cwd = ESLocalSquawks::WorkingDirectory();
	const std::string profile = ActiveProfile();
	const std::string profileDir = ESLocalSquawks::DirectoryOf(profile);

	if (!m_EseOverride.empty())
	{
		if (ESLocalSquawks::FileExists(m_EseOverride))
			return m_EseOverride;
		const std::string sibling = ESLocalSquawks::EseSibling(m_EseOverride);
		if (ESLocalSquawks::FileExists(sibling))
			return sibling;
		failure = "ESE override was not found";
		return std::string();
	}

	std::string published;
	EuroScopePlugIn::CController me = ControllerMyself();
	if (me.IsValid() && me.GetSectorFileName() != NULL)
		published = me.GetSectorFileName();

	if (!published.empty())
	{
		std::string sector = published;
		if (!ESLocalSquawks::FileExists(sector))
		{
			sector = ExistingPath(ESLocalSquawks::CandidatePaths(profileDir, exe, cwd, published));
		}
		if (!sector.empty())
		{
			if (sector.size() >= 4 && Lower(sector.substr(sector.size() - 4)) == ".ese")
				return sector;
			const std::string sibling = ESLocalSquawks::EseSibling(sector);
			if (ESLocalSquawks::FileExists(sibling))
				return sibling;
		}
	}

	if (!profile.empty())
	{
		const std::string text = ESLocalSquawks::ReadTextFile(profile, 1024 * 1024);
		const std::vector<ESLocalSquawks::ProfileEntry> entries = ESLocalSquawks::ParseProfile(text);
		const std::string sectorValue = ESLocalSquawks::ProfileValue(entries, "Settings", "sector");
		if (!sectorValue.empty())
		{
			std::string sector = sectorValue;
			if (!ESLocalSquawks::FileExists(sector))
				sector = ExistingPath(ESLocalSquawks::CandidatePaths(profileDir, exe, cwd, sectorValue));
			if (!sector.empty())
			{
				const std::string sibling = ESLocalSquawks::EseSibling(sector);
				if (ESLocalSquawks::FileExists(sibling))
					return sibling;
				failure = "Sector file has no .ese beside it";
				return std::string();
			}
			failure = "Sector file from the profile was not found";
			return std::string();
		}
	}

	failure = "Could not find the ESE file. .lsq file <path>";
	return std::string();
}

void CLocalSquawksPlugin::ClearRange()
{
	m_Range.clear();
	m_Spans.clear();
	m_RangeStart = -1;
	m_RangeEnd = -1;
	m_Truncated = false;
}

void CLocalSquawksPlugin::ApplyManualRange(bool announce)
{
	m_Spans = m_ManualSpans;
	if (m_Spans.empty())
	{
		m_Range.clear();
		m_RangeStart = -1;
		m_RangeEnd = -1;
		m_Truncated = false;
	}
	else
	{
		m_RangeStart = m_Spans.front().start;
		m_RangeEnd = m_Spans.front().end;
		m_ManualStart = m_RangeStart;
		m_ManualEnd = m_RangeEnd;
		m_Range = ESLocalSquawks::ExpandSpans(m_Spans, kRangeCap, m_Truncated);
	}
	m_PositionName.clear();
	m_Failure.clear();
	m_LoadedEse.clear();
	m_LoadedStamp = 0;
	RebuildRows();
	if (announce)
		Tell(StatusLine().c_str());
	Publish();
	TakeSnapshot();
}

void CLocalSquawksPlugin::RebuildRows()
{
	m_Rows = ESLocalSquawks::BuildRows(m_Range, m_Used, m_UsedMode, m_Limit, m_Spans);
	m_RangeLines.clear();
	m_FreeText.clear();
	if (m_Spans.empty())
	{
		m_Note = m_Failure.empty() ? "No local range" : m_Failure;
		return;
	}

	for (std::size_t i = 0; i < m_Spans.size(); ++i)
		m_RangeLines.push_back(ESLocalSquawks::FormatNamedSpan(m_Spans[i], m_Names));
	if (m_Manual)
		m_RangeLines.back() += "*";
	if (m_Truncated)
		m_RangeLines.push_back("first 512");
	m_FreeText = std::to_string(ESLocalSquawks::CountFree(m_Range, m_Used)) + " free";

	if (m_Range.empty())
		m_Note = "Range is empty";
	else if (m_Rows.empty())
		m_Note = "None free";
	else
		m_Note.clear();
}

void CLocalSquawksPlugin::TakeSnapshot()
{
	m_HaveSnapshot = true;
	m_SnapCallsign = m_Callsign;
	m_SnapPositionId = m_PositionId;
	m_SnapFrequency = m_Frequency;
	m_SnapIdentified = m_Identified;
}

bool CLocalSquawksPlugin::SnapshotIdentity() const
{
	if (!m_HaveSnapshot)
		return false;
	if (m_Callsign != m_SnapCallsign || m_PositionId != m_SnapPositionId)
		return false;
	if (m_Identified != m_SnapIdentified)
		return false;
	return std::fabs(m_Frequency - m_SnapFrequency) <= 0.002;
}

void CLocalSquawksPlugin::EnsureLoaded()
{
	if (m_HaveSnapshot)
		return;
	LoadRange(false);
}

void CLocalSquawksPlugin::LoadRange(bool announce)
{
	LoadPreferences();
	RememberIdentity();

	if (m_Manual)
	{
		const bool changed = m_Spans != m_ManualSpans || !m_PositionName.empty();
		if (!m_HaveSnapshot || changed)
			ApplyManualRange(announce);
		else if (announce)
			Tell(StatusLine().c_str());
		TakeSnapshot();
		return;
	}

	std::string failure;
	const std::string ese = LocateEse(failure);
	if (ese.empty())
	{
		const bool changed = !m_Spans.empty() || !m_PositionName.empty() || m_Failure != failure;
		if (!announce && m_HaveSnapshot && SnapshotIdentity() && !changed)
			return;

		ClearRange();
		m_PositionName.clear();
		m_Failure = failure;
		m_LoadedEse.clear();
		m_LoadedStamp = 0;
		RebuildRows();
		if (announce || changed)
			Tell(failure.c_str());
		Publish();
		TakeSnapshot();
		return;
	}

	const unsigned long long stamp = ESLocalSquawks::FileStamp(ese);
	const bool sameFile = ese == m_LoadedEse && stamp == m_LoadedStamp && stamp != 0;
	if (!announce && sameFile && SnapshotIdentity())
		return;

	if (m_Callsign.empty())
	{
		const std::string failureText = "Connect, or .lsq range 7201 7277";
		ClearRange();
		m_PositionName.clear();
		m_Failure = failureText;
		m_LoadedEse = ese;
		m_LoadedStamp = stamp;
		RebuildRows();
		if (announce)
			Tell(failureText.c_str());
		Publish();
		TakeSnapshot();
		return;
	}

	const std::string text = ESLocalSquawks::ReadTextFile(ese, 16 * 1024 * 1024);
	if (text.empty())
	{
		const std::string failureText = "Could not read the ESE file";
		const bool changed = m_Failure != failureText || !m_Spans.empty();
		m_Failure = failureText;
		ClearRange();
		m_PositionName.clear();
		m_LoadedEse = ese;
		m_LoadedStamp = stamp;
		RebuildRows();
		if (announce || changed)
			Tell(failureText.c_str());
		Publish();
		TakeSnapshot();
		return;
	}

	ESLocalSquawks::ControllerIdentity who;
	who.callsign = m_Callsign;
	who.positionId = m_PositionId;
	who.frequency = m_Frequency;
	who.identified = m_Identified;

	const std::vector<ESLocalSquawks::PositionLine> positions = ESLocalSquawks::ParseEsePositions(text);
	const ESLocalSquawks::PositionLine* match = ESLocalSquawks::BestPosition(positions, who);
	m_LoadedEse = ese;
	m_LoadedStamp = stamp;

	if (match == NULL)
	{
		const std::string failureText = "No position match for " + m_Callsign;
		const bool changed = m_Failure != failureText || !m_Spans.empty() || !m_PositionName.empty();
		ClearRange();
		m_PositionName.clear();
		m_Failure = failureText;
		RebuildRows();
		if (announce || changed)
			Tell(failureText.c_str());
		Publish();
		TakeSnapshot();
		return;
	}
	if (!match->hasRange)
	{
		const std::string failureText = match->name + " has no squawk range in the ESE";
		const bool changed = m_Failure != failureText || !m_Spans.empty() || m_PositionName != match->name;
		ClearRange();
		m_PositionName = match->name;
		m_Failure = failureText;
		RebuildRows();
		if (announce || changed)
			Tell(failureText.c_str());
		Publish();
		TakeSnapshot();
		return;
	}

	const bool changed = m_Spans != match->spans
		|| m_PositionName != match->name
		|| !m_Failure.empty();
	m_PositionName = match->name;
	m_Spans = match->spans;
	m_RangeStart = match->squawkStart;
	m_RangeEnd = match->squawkEnd;
	m_Range = ESLocalSquawks::ExpandSpans(m_Spans, kRangeCap, m_Truncated);
	m_Failure.clear();
	RebuildRows();
	if (announce || changed)
		Tell(StatusLine().c_str());
	Publish();
	TakeSnapshot();
}

// Codes that are worn, and those that are assigned but not worn yet, such as by a departure.
void CLocalSquawksPlugin::CollectTraffic()
{
	std::vector<int> used;
	for (EuroScopePlugIn::CRadarTarget target = RadarTargetSelectFirst();
		target.IsValid();
		target = RadarTargetSelectNext(target))
	{
		EuroScopePlugIn::CRadarTargetPositionData position = target.GetPosition();
		const char* squawk = position.GetSquawk();
		int code = 0;
		if (squawk != NULL && ESLocalSquawks::ParseSquawkCode(squawk, code))
			used.push_back(code);
	}
	for (EuroScopePlugIn::CFlightPlan plan = FlightPlanSelectFirst();
		plan.IsValid();
		plan = FlightPlanSelectNext(plan))
	{
		const char* squawk = plan.GetControllerAssignedData().GetSquawk();
		int code = 0;
		if (squawk != NULL && ESLocalSquawks::ParseSquawkCode(squawk, code))
			used.push_back(code);
	}
	if (used != m_Used)
	{
		m_Used.swap(used);
		RebuildRows();
	}
}

std::string CLocalSquawksPlugin::StatusLine() const
{
	std::ostringstream line;
	line << (m_Visible ? "List ON" : "List OFF");
	if (!m_Spans.empty())
	{
		for (std::size_t i = 0; i < m_Spans.size(); ++i)
			line << (i == 0 ? "  " : ", ") << ESLocalSquawks::FormatNamedSpan(m_Spans[i], m_Names);
		if (!m_PositionName.empty())
			line << "  " << m_PositionName;
		if (m_Manual)
			line << "  manual";
		line << "  " << ESLocalSquawks::CountFree(m_Range, m_Used) << " free";
	}
	else if (!m_Failure.empty())
	{
		line << "  " << m_Failure;
	}
	line << (m_UsedMode == ESLocalSquawks::UsedStyle::Hide ? "  hide" : "  strike");
	line << (m_Limit == 0 ? "  all" : "  first " + std::to_string(m_Limit));
	line << (m_Columns == 1 ? "  1 column" : "  " + std::to_string(m_Columns) + " columns");
	return line.str();
}

void CLocalSquawksPlugin::OpenOptions(RECT area)
{
	OpenPopupList(area, "Local squawks", 1);
	const int on = EuroScopePlugIn::POPUP_ELEMENT_CHECKED;
	const int off = EuroScopePlugIn::POPUP_ELEMENT_UNCHECKED;
	const bool hide = m_UsedMode == ESLocalSquawks::UsedStyle::Hide;
	AddPopupListElement("Hide used codes", "", kFunctionHide, false, hide ? on : off, false, false);
	AddPopupListElement("Cross out used codes", "", kFunctionStrike, false, hide ? off : on, false, false);
	AddPopupListElement("All codes", "", kFunctionAll, false, m_Limit == 0 ? on : off, false, false);
	AddPopupListElement("First 4", "", kFunctionLimit4, false, m_Limit == 4 ? on : off, false, false);
	AddPopupListElement("First 6", "", kFunctionLimit6, false, m_Limit == 6 ? on : off, false, false);
	AddPopupListElement("First 8", "", kFunctionLimit8, false, m_Limit == 8 ? on : off, false, false);
	AddPopupListElement("First 10", "", kFunctionLimit10, false, m_Limit == 10 ? on : off, false, false);
	AddPopupListElement("First 12", "", kFunctionLimit12, false, m_Limit == 12 ? on : off, false, false);
	AddPopupListElement("One column", "", kFunctionOneColumn, false, m_Columns == 1 ? on : off, false, false);
	AddPopupListElement("Two columns", "", kFunctionTwoColumns, false, m_Columns == 2 ? on : off, false, false);
	AddPopupListElement("Four columns", "", kFunctionFourColumns, false, m_Columns == 4 ? on : off, false, false);
	AddPopupListElement("Use position range", "", kFunctionAuto, false, m_Manual ? off : on, false, false);
	AddPopupListElement("Edit ranges...", "", kFunctionSettings, false, EuroScopePlugIn::POPUP_ELEMENT_NO_CHECKBOX, false, false);
	AddPopupListElement("Reload", "", kFunctionReload, false, EuroScopePlugIn::POPUP_ELEMENT_NO_CHECKBOX, false, false);
	AddPopupListElement(m_Collapsed ? "Expand" : "Collapse", "", kFunctionCollapse, false, EuroScopePlugIn::POPUP_ELEMENT_NO_CHECKBOX, false, false);
	AddPopupListElement("Hide list", "", kFunctionHideList, false, EuroScopePlugIn::POPUP_ELEMENT_NO_CHECKBOX, false, true);
}

// The ranges that the sector file has for the position, also while the typed ones are used.
// Without any, name is the reason.
bool CLocalSquawksPlugin::ReadPosition(std::vector<ESLocalSquawks::CodeSpan>& spans, std::string& name) const
{
	const std::string ese = LocateEse(name);
	if (ese.empty())
		return false;
	if (m_Callsign.empty())
	{
		name = "not connected";
		return false;
	}
	ESLocalSquawks::ControllerIdentity who;
	who.callsign = m_Callsign;
	who.positionId = m_PositionId;
	who.frequency = m_Frequency;
	who.identified = m_Identified;
	const std::vector<ESLocalSquawks::PositionLine> positions =
		ESLocalSquawks::ParseEsePositions(ESLocalSquawks::ReadTextFile(ese, 16 * 1024 * 1024));
	const ESLocalSquawks::PositionLine* match = ESLocalSquawks::BestPosition(positions, who);
	name = match == NULL ? "no match for " + m_Callsign : match->name;
	if (match == NULL || !match->hasRange)
		return false;
	spans = match->spans;
	return true;
}

// Not from within the call of EuroScope: its popup list is still open then, and the same
// choice is reported to the screen and to the plugin.
void CLocalSquawksPlugin::OpenSettingsSoon()
{
	if (m_SettingsOpen || m_SettingsTimer != 0)
		return;
	g_SettingsFor = this;
	m_SettingsTimer = SetTimer(NULL, 0, 50, SettingsTimer);
}

void CALLBACK CLocalSquawksPlugin::SettingsTimer(HWND window, UINT message, UINT_PTR timer, DWORD time)
{
	(void)window;
	(void)message;
	(void)time;
	KillTimer(NULL, timer);
	if (g_SettingsFor == NULL)
		return;
	g_SettingsFor->m_SettingsTimer = 0;
	g_SettingsFor->OpenSettings();
}

void CLocalSquawksPlugin::OpenSettings()
{
	LoadPreferences();
	RememberIdentity();

	ESLocalSquawks::RangeSettings settings;
	settings.follow = !m_Manual;
	settings.ownSpans = m_ManualSpans;
	settings.names = m_Names;
	ReadPosition(settings.positionSpans, settings.position);

	const HWND active = GetActiveWindow();
	m_SettingsOpen = true;
	const bool saved = ESLocalSquawks::EditRanges(
		active != NULL ? GetAncestor(active, GA_ROOTOWNER) : NULL, settings);
	m_SettingsOpen = false;
	if (!saved)
		return;

	m_Names = settings.names;
	m_Manual = !settings.follow;
	m_ManualSpans = settings.ownSpans;
	SavePreferences();
	if (m_Manual)
	{
		ApplyManualRange(true);
		return;
	}
	m_HaveSnapshot = false;
	m_LoadedEse.clear();
	m_LoadedStamp = 0;
	LoadRange(true);
}

void CLocalSquawksPlugin::OpenAssignMenu(RECT area)
{
	EnsureLoaded();
	m_AssignCallsign.clear();
	m_AssignSpans.clear();

	// EuroScope selects the aircraft that was clicked before it calls the function.
	const EuroScopePlugIn::CFlightPlan plan = FlightPlanSelectASEL();
	const char* callsign = plan.IsValid() ? plan.GetCallsign() : NULL;
	if (callsign == NULL || callsign[0] == '\0')
	{
		Tell("Select an aircraft with a flight plan first");
		return;
	}
	m_AssignCallsign = callsign;
	m_AssignSpans = m_Spans;
	if (m_AssignSpans.size() > static_cast<std::size_t>(kMostRanges))
		m_AssignSpans.resize(kMostRanges);

	const int plain = EuroScopePlugIn::POPUP_ELEMENT_NO_CHECKBOX;
	CollectTraffic();
	OpenPopupList(area, ("Squawk " + m_AssignCallsign).c_str(), 2);
	for (std::size_t i = 0; i < m_AssignSpans.size(); ++i)
	{
		const std::size_t available = ESLocalSquawks::AssignableCodes(m_AssignSpans[i], m_Used).size();
		const std::string name = ESLocalSquawks::FormatNamedSpan(m_AssignSpans[i], m_Names);
		const std::string count = available == 0 ? "none free" : std::to_string(available) + " free";
		AddPopupListElement(name.c_str(), count.c_str(), kFunctionAssignRange + static_cast<int>(i), false, plain, available == 0, false);
	}
	if (m_AssignSpans.empty())
		AddPopupListElement("No local range", "", kFunctionAssignRange, false, plain, true, false);
	AddPopupListElement("Edit ranges...", "", kFunctionSettings, false, plain, false, true);
}

void CLocalSquawksPlugin::Assign(std::size_t index)
{
	if (m_AssignCallsign.empty() || index >= m_AssignSpans.size())
		return;
	const std::string callsign = m_AssignCallsign;
	const ESLocalSquawks::CodeSpan span = m_AssignSpans[index];
	m_AssignCallsign.clear();
	m_AssignSpans.clear();

	EuroScopePlugIn::CFlightPlan plan = FlightPlanSelect(callsign.c_str());
	if (!plan.IsValid())
	{
		Tell((callsign + " has no flight plan any more").c_str());
		return;
	}
	// Looked up again, because a code may have gone while the menu was open.
	CollectTraffic();
	const std::vector<int> codes = ESLocalSquawks::AssignableCodes(span, m_Used);
	if (codes.empty())
	{
		Tell(("No free code in " + ESLocalSquawks::FormatNamedSpan(span, m_Names)).c_str());
		return;
	}
	const std::string code = ESLocalSquawks::FormatCode(codes.front());
	if (!plan.GetControllerAssignedData().SetSquawk(code.c_str()))
		Tell(("EuroScope did not accept squawk " + code + " for " + callsign + ". Is another controller tracking it?").c_str());
}

void CLocalSquawksPlugin::HideList()
{
	m_Visible = false;
	SavePreferences();
	Tell("List hidden. .lsq on");
	Publish();
}

void CLocalSquawksPlugin::ToggleCollapsed()
{
	m_Collapsed = !m_Collapsed;
	SavePreferences();
	Publish();
}

void CLocalSquawksPlugin::HandleFunction(int functionId, RECT area)
{
	const unsigned long now = GetTickCount();
	if (functionId == m_LastFunction && now - m_LastFunctionTick < 250)
		return;
	m_LastFunction = functionId;
	m_LastFunctionTick = now;

	if (functionId >= kFunctionAssignRange && functionId < kFunctionAssignRange + kMostRanges)
	{
		Assign(static_cast<std::size_t>(functionId - kFunctionAssignRange));
		return;
	}

	bool structural = false;
	switch (functionId)
	{
	case kFunctionHide:
		m_UsedMode = ESLocalSquawks::UsedStyle::Hide;
		structural = true;
		break;
	case kFunctionStrike:
		m_UsedMode = ESLocalSquawks::UsedStyle::Strike;
		structural = true;
		break;
	case kFunctionAll:
		m_Limit = 0;
		structural = true;
		break;
	case kFunctionLimit4:
	case kFunctionLimit6:
	case kFunctionLimit8:
	case kFunctionLimit10:
	case kFunctionLimit12:
		m_Limit = functionId;
		structural = true;
		break;
	case kFunctionOneColumn:
		m_Columns = 1;
		break;
	case kFunctionTwoColumns:
		m_Columns = 2;
		break;
	case kFunctionFourColumns:
		m_Columns = 4;
		break;
	case kFunctionReload:
		m_HaveSnapshot = false;
		m_LoadedEse.clear();
		m_LoadedStamp = 0;
		LoadRange(true);
		SavePreferences();
		return;
	case kFunctionHideList:
		HideList();
		return;
	case kFunctionSettings:
		OpenSettingsSoon();
		return;
	case kFunctionAssign:
		OpenAssignMenu(area);
		return;
	case kFunctionCollapse:
		ToggleCollapsed();
		return;
	case kFunctionAuto:
		m_Manual = false;
		m_HaveSnapshot = false;
		m_LoadedEse.clear();
		m_LoadedStamp = 0;
		SavePreferences();
		LoadRange(true);
		return;
	default:
		return;
	}

	if (structural)
		RebuildRows();
	SavePreferences();
	Tell(StatusLine().c_str());
	Publish();
}

void CLocalSquawksPlugin::RunUpdate(const std::string& text)
{
	if (text.empty())
	{
		m_UpdateAsked = true;
		m_Update.Start();
		return;
	}
	if (text != "on" && text != "off")
	{
		Tell("Usage: .lsq update   or   .lsq update on|off");
		return;
	}
	m_UpdateAtStart = text == "on";
	SavePreferences();
	Tell(m_UpdateAtStart
		? "ESLocalSquawks looks for a new version when EuroScope starts"
		: "ESLocalSquawks no longer looks for a new version. To do it by hand: .lsq update");
}

void CLocalSquawksPlugin::TellUpdate()
{
	std::string version;
	if (!m_Update.Finished(version))
		return;
	const bool asked = m_UpdateAsked;
	m_UpdateAsked = false;
	const std::string mine = ESLocalSquawks::kVersion;
	if (ESLocalSquawks::UpdateCheck::IsNewer(version, mine))
	{
		Tell(("ESLocalSquawks " + version + " is available. You have " + mine
			+ (asked ? ". Its page opens in your browser: " : ". Type .lsq update to open its page: ")
			+ ESLocalSquawks::kReleases).c_str());
		if (asked)
			ESLocalSquawks::UpdateCheck::OpenPage();
	}
	else if (asked && version.empty())
		Tell("GitHub could not be reached to look for a new version");
	else if (asked)
		Tell(("ESLocalSquawks " + mine + " is the latest version").c_str());
}

bool CLocalSquawksPlugin::TakeCommand(const char* sCommandLine)
{
	if (sCommandLine == NULL)
		return false;
	const std::string line = CommandText(sCommandLine);

	std::string argument;
	if (!StartsWith(line, "lsq", argument))
		return false;

	LoadPreferences();
	std::string rest;
	const std::string verb = Lower(FirstWord(argument, rest));

	if (verb.empty())
	{
		Tell(StatusLine().c_str());
		return true;
	}
	if (verb == "on")
	{
		m_Visible = true;
		SavePreferences();
		Tell(StatusLine().c_str());
		Publish();
		return true;
	}
	if (verb == "off")
	{
		HideList();
		return true;
	}
	if (verb == "hide")
	{
		HandleFunction(kFunctionHide);
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "strike" || verb == "cross")
	{
		HandleFunction(kFunctionStrike);
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "all")
	{
		HandleFunction(kFunctionAll);
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "4" || verb == "6" || verb == "8" || verb == "10" || verb == "12")
	{
		HandleFunction(std::atoi(verb.c_str()));
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "col" || verb == "cols" || verb == "column" || verb == "columns")
	{
		const std::string which = Lower(FirstWord(rest, rest));
		if (which == "1")
			HandleFunction(kFunctionOneColumn);
		else if (which == "2")
			HandleFunction(kFunctionTwoColumns);
		else if (which == "4")
			HandleFunction(kFunctionFourColumns);
		else
			Tell("Usage: .lsq col 1|2|4");
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "range")
	{
		std::vector<ESLocalSquawks::CodeSpan> spans;
		if (!ESLocalSquawks::ParseRangeList(rest, spans))
		{
			Tell("Usage: .lsq range 7201 7277   or   .lsq range 7201-7207,7301-7310");
			return true;
		}
		m_Manual = true;
		m_ManualSpans = spans;
		m_ManualStart = spans.front().start;
		m_ManualEnd = spans.front().end;
		SavePreferences();
		ApplyManualRange(true);
		return true;
	}
	if (verb == "settings" || verb == "edit")
	{
		OpenSettingsSoon();
		return true;
	}
	if (verb == "update")
	{
		RunUpdate(Lower(rest));
		return true;
	}
	if (verb == "auto")
	{
		HandleFunction(kFunctionAuto);
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "reload")
	{
		HandleFunction(kFunctionReload);
		m_LastFunctionTick = 0;
		return true;
	}
	if (verb == "file")
	{
		if (rest.empty())
		{
			Tell("Usage: .lsq file <path to the .ese>");
			return true;
		}
		m_EseOverride = rest;
		m_Manual = false;
		m_HaveSnapshot = false;
		m_LoadedEse.clear();
		m_LoadedStamp = 0;
		SavePreferences();
		LoadRange(true);
		return true;
	}

	Tell("Usage: .lsq on|off|hide|strike|all|4|6|8|10|12|col 1|2|4|range 7201-7207,7301-7310|auto|settings|reload|file <path>|update");
	return true;
}

bool CLocalSquawksPlugin::OnCompileCommand(const char* sCommandLine)
{
	return TakeCommand(sCommandLine);
}

void CLocalSquawksPlugin::OnTimer(int Counter)
{
	if (Counter % 30 == 1)
		LoadRange(false);

	// Not in the constructor, where the settings cannot be read yet.
	if (!m_UpdateStarted)
	{
		m_UpdateStarted = true;
		LoadPreferences();
		if (m_UpdateAtStart)
			m_Update.Start();
	}
	TellUpdate();
}

void CLocalSquawksPlugin::OnControllerPositionUpdate(EuroScopePlugIn::CController Controller)
{
	if (!Controller.IsValid())
		return;
	EuroScopePlugIn::CController me = ControllerMyself();
	if (!me.IsValid() || me.GetCallsign() == NULL || Controller.GetCallsign() == NULL)
		return;
	if (std::string(Controller.GetCallsign()) != me.GetCallsign())
		return;

	const std::string previous = m_Callsign;
	const double previousFrequency = m_Frequency;
	const std::string previousId = m_PositionId;
	const bool previousIdentified = m_Identified;
	RememberIdentity();
	const bool changed = previous != m_Callsign
		|| previousId != m_PositionId
		|| previousIdentified != m_Identified
		|| std::fabs(previousFrequency - m_Frequency) > 0.002;
	if (!changed)
		return;
	LoadRange(false);
}

// Whoever assigned it, and by whatever means. The list collects the codes when it is drawn.
void CLocalSquawksPlugin::OnFlightPlanControllerAssignedDataUpdate(EuroScopePlugIn::CFlightPlan FlightPlan, int DataType)
{
	(void)FlightPlan;
	if (DataType == EuroScopePlugIn::CTR_DATA_TYPE_SQUAWK)
		Publish();
}

void CLocalSquawksPlugin::OnFunctionCall(int FunctionId, const char* sItemString, POINT Pt, RECT Area)
{
	(void)sItemString;
	(void)Pt;
	HandleFunction(FunctionId, Area);
}
