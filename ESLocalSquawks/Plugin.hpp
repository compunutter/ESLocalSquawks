#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <EuroScopePlugIn.h>

#include "Squawk.hpp"

#include <string>
#include <vector>

class CLocalSquawksScreen;

class CLocalSquawksPlugin : public EuroScopePlugIn::CPlugIn
{
public:
	CLocalSquawksPlugin();
	virtual ~CLocalSquawksPlugin();

	virtual EuroScopePlugIn::CRadarScreen* OnRadarScreenCreated(
		const char* sDisplayName,
		bool NeedRadarContent,
		bool GeoReferenced,
		bool CanBeSaved,
		bool CanBeCreated);

	virtual bool OnCompileCommand(const char* sCommandLine);
	virtual void OnTimer(int Counter);
	virtual void OnControllerPositionUpdate(EuroScopePlugIn::CController Controller);
	virtual void OnFunctionCall(int FunctionId, const char* sItemString, POINT Pt, RECT Area);

	bool Visible() const { return m_Visible; }
	bool Collapsed() const { return m_Collapsed; }
	ESLocalSquawks::UsedStyle UsedMode() const { return m_UsedMode; }
	int Limit() const { return m_Limit; }
	int Columns() const { return m_Columns; }

	const std::vector<std::string>& Ranges() const { return m_RangeLines; }
	const std::string& FreeText() const { return m_FreeText; }
	const std::string& Note() const { return m_Note; }
	const std::vector<ESLocalSquawks::CodeRow>& Rows() const { return m_Rows; }

	void CollectTraffic();
	void EnsureLoaded();
	void OpenOptions(RECT area);
	void HandleFunction(int functionId);
	void HideList();
	void ToggleCollapsed();
	void UnregisterScreen(CLocalSquawksScreen* screen);
	void LoadPreferences();

private:
	void Publish();
	void Tell(const char* message);
	void SavePreferences();
	void RememberIdentity();
	void TakeSnapshot();
	bool SnapshotIdentity() const;
	void LoadRange(bool announce);
	std::string LocateEse(std::string& failure) const;
	std::string ActiveProfile() const;
	void ApplyManualRange(bool announce);
	void ClearRange();
	void RebuildRows();
	std::string StatusLine() const;
	bool TakeCommand(const char* sCommandLine);

	bool m_Visible;
	bool m_Collapsed;
	bool m_PreferencesLoaded;
	ESLocalSquawks::UsedStyle m_UsedMode;
	int m_Limit;
	int m_Columns;

	bool m_Manual;
	int m_ManualStart;
	int m_ManualEnd;
	std::vector<ESLocalSquawks::CodeSpan> m_ManualSpans;
	std::string m_EseOverride;

	std::string m_Callsign;
	std::string m_PositionId;
	double m_Frequency;
	bool m_Identified;

	std::string m_LoadedEse;
	unsigned long long m_LoadedStamp;
	bool m_HaveSnapshot;
	std::string m_SnapCallsign;
	std::string m_SnapPositionId;
	double m_SnapFrequency;
	bool m_SnapIdentified;
	std::string m_PositionName;
	int m_RangeStart;
	int m_RangeEnd;
	bool m_Truncated;
	std::vector<ESLocalSquawks::CodeSpan> m_Spans;
	std::vector<int> m_Range;
	std::vector<int> m_Used;
	std::vector<ESLocalSquawks::CodeRow> m_Rows;
	std::vector<std::string> m_RangeLines;
	std::string m_FreeText;
	std::string m_Note;
	std::string m_Failure;

	int m_LastFunction;
	unsigned long m_LastFunctionTick;

	std::vector<CLocalSquawksScreen*> m_Screens;
};
