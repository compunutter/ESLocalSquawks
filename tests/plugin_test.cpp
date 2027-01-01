// Runs the plugin, with its real settings dialog, against just enough of a stand-in for
// EuroScope. It uses a desktop of its own, so nothing appears on the screen.
//   rc /fo plugin.res ESLocalSquawks\ESLocalSquawks.rc
//   cl /EHsc /std:c++17 /DDllSpecEuroScope= "/DESINDEX=void *" /IESLocalSquawks\sdk tests\plugin_test.cpp
//      ESLocalSquawks\Plugin.cpp ESLocalSquawks\RadarScreen.cpp ESLocalSquawks\RangeDialog.cpp ESLocalSquawks\ListView.cpp
//      ESLocalSquawks\Files.cpp ESLocalSquawks\Squawk.cpp ESLocalSquawks\Updates.cpp plugin.res user32.lib gdi32.lib advapi32.lib comctl32.lib
//   plugin_test [folder]		with a folder, writes a picture of the dialog, settings.bmp
//   plugin_test github			only asks the real GitHub which version is the latest

#include "../ESLocalSquawks/Plugin.hpp"
#include "../ESLocalSquawks/resource.h"

#include <commctrl.h>

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>

// The look that the dialog has in EuroScope.
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='x86' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace
{

struct Aircraft
{
	std::string callsign, assigned, worn;
	bool locked;
};

struct Element
{
	std::string left, right;
	int function;
	bool disabled;
};

std::vector<Aircraft> g_Aircraft;
std::map<std::string, std::string> g_Settings;
std::vector<Element> g_Popup;
std::vector<std::string> g_Messages;
std::map<std::string, int> g_Functions;
std::string g_Asel;
std::string g_Picture;
int g_Failed = 0;
int g_Checked = 0;

#define CHECK(condition) \
	do { ++g_Checked; if (!(condition)) { ++g_Failed; std::printf("FAILED line %d: %s\n", __LINE__, #condition); } } while (false)

// Handles are one more than the number of the aircraft, so that none is null.
void* HandleOf(const std::string& callsign)
{
	for (std::size_t i = 0; i < g_Aircraft.size(); ++i)
		if (g_Aircraft[i].callsign == callsign)
			return reinterpret_cast<void*>(i + 1);
	return NULL;
}
void* Handle(std::size_t number)
{
	return reinterpret_cast<void*>(number <= g_Aircraft.size() ? number : 0);
}

// The members of the classes are private, but each is only a handle or two.
template <typename Class> Class With(void* handle)
{
	Class object;
	void* const handles[2] = { handle, handle };
	std::memcpy(static_cast<void*>(&object), handles, sizeof(Class) < sizeof(handles) ? sizeof(Class) : sizeof(handles));
	return object;
}
template <typename Class> std::size_t NumberIn(const Class& object)
{
	std::size_t number = 0;
	std::memcpy(&number, static_cast<const void*>(&object), sizeof(number));
	return number;
}
template <typename Class> Aircraft& Of(const Class& object)
{
	return g_Aircraft[NumberIn(object) - 1];
}

} // namespace

namespace EuroScopePlugIn
{

const char* CRadarTargetPositionData::GetSquawk(void) const { return Of(*this).worn.c_str(); }
CRadarTargetPositionData CRadarTarget::GetPosition(void) const { return With<CRadarTargetPositionData>(Handle(NumberIn(*this))); }
const char* CFlightPlanControllerAssignedData::GetSquawk(void) const { return Of(*this).assigned.c_str(); }
bool CFlightPlanControllerAssignedData::SetSquawk(const char* sSquawk)
{
	if (Of(*this).locked)
		return false;
	Of(*this).assigned = sSquawk;
	return true;
}
const char* CFlightPlan::GetCallsign(void) const { return Of(*this).callsign.c_str(); }
CFlightPlanControllerAssignedData CFlightPlan::GetControllerAssignedData(void) const { return With<CFlightPlanControllerAssignedData>(Handle(NumberIn(*this))); }

const char* CController::GetCallsign(void) const { return "EGDY_APP"; }
const char* CController::GetPositionId(void) const { return "DYA"; }
double CController::GetPrimaryFrequency(void) const { return 127.35; }
bool CController::GetPositionIdentified(void) const { return true; }
const char* CController::GetSectorFileName(void) const { return ""; }

CPlugIn::CPlugIn(int, const char*, const char*, const char*, const char*) : m_pPluginData(NULL) {}
CPlugIn::~CPlugIn(void) {}
const char* CPlugIn::GetDataFromSettings(const char* sVariableName)
{
	const auto found = g_Settings.find(sVariableName);
	return found == g_Settings.end() ? NULL : found->second.c_str();
}
void CPlugIn::SaveDataToSettings(const char* sVariableName, const char*, const char* sValue)
{
	CHECK(std::strchr(sValue, ':') == NULL);
	g_Settings[sVariableName] = sValue;
}
void CPlugIn::DisplayUserMessage(const char*, const char*, const char* sMessage, bool, bool, bool, bool, bool) { g_Messages.push_back(sMessage); }
void CPlugIn::RegisterTagItemFunction(const char* sDisplayName, int Code) { g_Functions[sDisplayName] = Code; }
void CPlugIn::OpenPopupList(RECT, const char*, int) { g_Popup.clear(); }
void CPlugIn::AddPopupListElement(const char* sString1, const char* sString2, int FunctionId, bool, int, bool Disabled, bool)
{
	g_Popup.push_back({ sString1, sString2, FunctionId, Disabled });
}
CController CPlugIn::ControllerMyself(void) const { return With<CController>(reinterpret_cast<void*>(1)); }
CFlightPlan CPlugIn::FlightPlanSelect(const char* sCallsign) const { return With<CFlightPlan>(HandleOf(sCallsign)); }
CFlightPlan CPlugIn::FlightPlanSelectASEL(void) const { return With<CFlightPlan>(HandleOf(g_Asel)); }
CFlightPlan CPlugIn::FlightPlanSelectFirst(void) const { return With<CFlightPlan>(Handle(1)); }
CFlightPlan CPlugIn::FlightPlanSelectNext(CFlightPlan Current) const { return With<CFlightPlan>(Handle(NumberIn(Current) + 1)); }
CRadarTarget CPlugIn::RadarTargetSelectFirst(void) const { return With<CRadarTarget>(Handle(1)); }
CRadarTarget CPlugIn::RadarTargetSelectNext(CRadarTarget Current) const { return With<CRadarTarget>(Handle(NumberIn(Current) + 1)); }

CRadarScreen::CRadarScreen(void) {}
void CRadarScreen::AddScreenObject(int, const char*, RECT, bool, const char*) {}
void CRadarScreen::RequestRefresh(void) {}
const char* CRadarScreen::GetDataFromAsr(const char*) { return NULL; }
void CRadarScreen::SaveDataToAsr(const char*, const char*, const char*) {}

} // namespace EuroScopePlugIn

namespace
{

// EuroScope tells the screen and the plugin about the same click.
void Call(CLocalSquawksPlugin& plugin, int function)
{
	const RECT area = {};
	const POINT point = {};
	plugin.HandleFunction(function, area);
	plugin.OnFunctionCall(function, "", point, area);
}

std::string OpenMenu(CLocalSquawksPlugin& plugin, const std::string& callsign)
{
	Sleep(260);		// clicks closer than that are taken for the same one
	g_Asel = callsign;
	g_Popup.clear();
	Call(plugin, g_Functions["Assign squawk from local range"]);
	std::string text;
	for (const Element& element : g_Popup)
		text += element.left + "|" + element.right + (element.disabled ? "|off;" : ";");
	return text;
}

std::string AssignedTo(const std::string& callsign)
{
	return g_Aircraft[reinterpret_cast<std::size_t>(HandleOf(callsign)) - 1].assigned;
}

// The codes that the list crosses out, as of its next drawing.
std::string Crossed(CLocalSquawksPlugin& plugin)
{
	plugin.CollectTraffic();
	std::string text;
	for (const ESLocalSquawks::CodeRow& row : plugin.Rows())
		if (row.used)
			text += ESLocalSquawks::FormatCode(row.code) + ";";
	return text;
}

std::function<void(HWND)> g_Steps;
int g_Dialogs = 0;

void CALLBACK Act(HWND, UINT, UINT_PTR timer, DWORD)
{
	const HWND dialog = FindWindowA(NULL, "Local squawk ranges");
	if (dialog == NULL)
		return;
	KillTimer(NULL, timer);
	++g_Dialogs;
	g_Steps(dialog);
}

// Runs messages for a while, and the steps once the dialog is there. They have to close it.
void WithDialog(const std::function<void(HWND)>& steps)
{
	g_Steps = steps;
	SetTimer(NULL, 0, 20, Act);
	const ULONGLONG until = GetTickCount64() + 700;
	while (GetTickCount64() < until)
	{
		MSG message;
		while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
			if (!IsDialogMessageA(message.hwnd, &message))
				DispatchMessageA(&message);
		Sleep(5);
	}
}

void Press(HWND dialog, int control) { SendDlgItemMessageA(dialog, control, BM_CLICK, 0, 0); }
void Type(HWND dialog, int control, const char* text) { SetDlgItemTextA(dialog, control, text); }
bool Enabled(HWND dialog, int control) { return IsWindowEnabled(GetDlgItem(dialog, control)) != FALSE; }
void Choose(HWND dialog, int row) { ListView_SetItemState(GetDlgItem(dialog, IDC_RANGES), row, LVIS_SELECTED, LVIS_SELECTED); }
std::string Read(HWND dialog, int control)
{
	char text[256] = "";
	GetDlgItemTextA(dialog, control, text, sizeof(text));
	return text;
}
std::string Cells(HWND dialog)
{
	std::string text;
	const HWND list = GetDlgItem(dialog, IDC_RANGES);
	for (int row = 0; row < ListView_GetItemCount(list); ++row)
	{
		for (int column = 0; column < 4; ++column)
		{
			char cell[64] = "";
			LVITEMA item = {};
			item.iSubItem = column;
			item.pszText = cell;
			item.cchTextMax = sizeof(cell);
			SendMessageA(list, LVM_GETITEMTEXTA, row, reinterpret_cast<LPARAM>(&item));
			text += std::string(cell) + (column < 3 ? "|" : ";");
		}
	}
	return text;
}

void SavePicture(HWND dialog, const std::string& path)
{
	RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
	RECT box;
	GetWindowRect(dialog, &box);
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(info.bmiHeader);
	info.bmiHeader.biWidth = box.right - box.left;
	info.bmiHeader.biHeight = box.bottom - box.top;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = NULL;
	const HDC dc = CreateCompatibleDC(NULL);
	const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
	const HGDIOBJ old = SelectObject(dc, bitmap);
	SendMessageA(dialog, WM_PRINT, reinterpret_cast<WPARAM>(dc), PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
	GdiFlush();
	const DWORD size = info.bmiHeader.biWidth * info.bmiHeader.biHeight * 4;
	BITMAPFILEHEADER file = {};
	file.bfType = 0x4D42;
	file.bfOffBits = sizeof(file) + sizeof(info.bmiHeader);
	file.bfSize = file.bfOffBits + size;
	if (FILE* const out = std::fopen(path.c_str(), "wb"))
	{
		std::fwrite(&file, sizeof(file), 1, out);
		std::fwrite(&info.bmiHeader, sizeof(info.bmiHeader), 1, out);
		std::fwrite(bits, 1, size, out);
		std::fclose(out);
	}
	SelectObject(dc, old);
	DeleteObject(bitmap);
	DeleteDC(dc);
}

void Run(const std::string& ese)
{
	std::string stored = ese;
	stored[stored.find(':')] = '|';
	g_Settings["EseFile"] = stored;
	g_Aircraft = {
		{ "NAVY1", "", "7402", false },
		{ "NAVY2", "7403", "", false },		// a departure that is not squawking yet
		{ "NAVY3", "", "", false },
		{ "BAW4", "2201", "2201", true } };

	CLocalSquawksPlugin plugin;
	const int assign = g_Functions["Assign squawk from local range"];
	CHECK(assign > 0);

	// Worn or only assigned, a code is crossed out. Other ways of assigning count too.
	plugin.EnsureLoaded();
	CHECK(Crossed(plugin) == "7402;7403;" && plugin.FreeText() == "29 free");
	g_Aircraft[2].assigned = "7410";
	CHECK(Crossed(plugin) == "7402;7403;7410;" && plugin.FreeText() == "28 free");
	g_Aircraft[2].worn = "7410";
	CHECK(Crossed(plugin) == "7402;7403;7410;" && plugin.FreeText() == "28 free");
	g_Aircraft[2].assigned = g_Aircraft[2].worn = "";
	CHECK(Crossed(plugin) == "7402;7403;" && plugin.FreeText() == "29 free");
	plugin.OnCompileCommand(".lsq hide");
	plugin.CollectTraffic();
	CHECK(!plugin.Rows().empty() && plugin.Rows()[0].code == 7404);
	plugin.OnCompileCommand(".lsq strike");

	// The position has two ranges, without names.
	CHECK(OpenMenu(plugin, "NAVY3") == "7402-7436|27 free;4320-4321|2 free;Edit ranges...|;");
	g_Asel = "BAW4";		// the menu stays about the aircraft that was clicked
	Call(plugin, g_Popup[0].function);
	CHECK(AssignedTo("NAVY3") == "7404");
	CHECK(Crossed(plugin) == "7402;7403;7404;");
	CHECK(AssignedTo("BAW4") == "2201");
	Call(plugin, g_Popup[1].function);
	CHECK(AssignedTo("NAVY3") == "7404");	// a menu is good for one choice

	OpenMenu(plugin, "NAVY1");
	Call(plugin, g_Popup[1].function);
	CHECK(AssignedTo("NAVY1") == "4320");
	OpenMenu(plugin, "NAVY2");
	Call(plugin, g_Popup[1].function);
	CHECK(AssignedTo("NAVY2") == "4321");
	CHECK(OpenMenu(plugin, "NAVY3") == "7402-7436|27 free;4320-4321|none free|off;Edit ranges...|;");

	g_Messages.clear();
	OpenMenu(plugin, "BAW4");
	Call(plugin, g_Popup[0].function);
	CHECK(AssignedTo("BAW4") == "2201" && g_Messages.size() == 1);
	g_Messages.clear();
	CHECK(OpenMenu(plugin, "").empty() && g_Messages.size() == 1);

	// Names for the ranges of the position. Opened from the menu, once.
	OpenMenu(plugin, "NAVY3");
	Call(plugin, g_Popup.back().function);
	WithDialog([](HWND dialog)
	{
		CHECK(Read(dialog, IDC_FOLLOW) == "Follow the &position (EGDY_APP)");
		CHECK(Cells(dialog) == "|7402|7436|29;|4320|4321|2;");
		CHECK(Enabled(dialog, IDC_NAME) && !Enabled(dialog, IDC_FROM) && !Enabled(dialog, IDC_ADD) && !Enabled(dialog, IDC_REMOVE));
		Type(dialog, IDC_NAME, "Radar");
		Choose(dialog, 1);
		Type(dialog, IDC_NAME, " Tower: A,B ");
		Press(dialog, IDOK);
	});
	CHECK(g_Dialogs == 1);
	CHECK(plugin.Ranges() == std::vector<std::string>({ "Radar 7402-7436", "Tower: A,B 4320-4321" }));
	CHECK(g_Settings["Manual"] == "0" && g_Settings["Ranges"].empty());
	CHECK(OpenMenu(plugin, "NAVY3") == "Radar 7402-7436|27 free;Tower: A,B 4320-4321|none free|off;Edit ranges...|;");

	// Own ranges start as a copy of those of the position.
	plugin.OnCompileCommand(".lsq settings");
	WithDialog([](HWND dialog)
	{
		Press(dialog, IDC_OWN);
		CHECK(Cells(dialog) == "Radar|7402|7436|29;Tower: A,B|4320|4321|2;");
		Press(dialog, IDC_ADD);
		CHECK(GetFocus() == GetDlgItem(dialog, IDC_NAME));
		Type(dialog, IDC_NAME, "Zone");
		Type(dialog, IDC_FROM, "4378");
		Press(dialog, IDOK);
		CHECK(IsWindow(dialog) && Read(dialog, IDC_MESSAGE).find("4378 is not a squawk") == 0);
		CHECK(GetFocus() == GetDlgItem(dialog, IDC_FROM));
		Type(dialog, IDC_FROM, "4377");
		Type(dialog, IDC_TO, "4370");
		Press(dialog, IDOK);
		CHECK(IsWindow(dialog) && Read(dialog, IDC_MESSAGE) == "The last code is before the first one.");
		Type(dialog, IDC_FROM, "7402");
		Type(dialog, IDC_TO, "7436");
		Press(dialog, IDOK);
		CHECK(IsWindow(dialog) && Read(dialog, IDC_MESSAGE) == "7402-7436 is in the list twice.");
		Type(dialog, IDC_FROM, "4370");
		Type(dialog, IDC_TO, "4377");
		Press(dialog, IDC_UP);
		CHECK(Cells(dialog) == "Radar|7402|7436|29;Zone|4370|4377|8;Tower: A,B|4320|4321|2;");
		Choose(dialog, 2);
		Type(dialog, IDC_NAME, "Tower");
		if (!g_Picture.empty())
			SavePicture(dialog, g_Picture + "\\settings.bmp");
		Press(dialog, IDC_REMOVE);
		Press(dialog, IDOK);
	});
	CHECK(g_Dialogs == 2);
	CHECK(plugin.Ranges() == std::vector<std::string>({ "Radar 7402-7436", "Zone 4370-4377*" }));
	OpenMenu(plugin, "NAVY3");
	Call(plugin, g_Popup[1].function);
	CHECK(AssignedTo("NAVY3") == "4370");

	// Cancel changes nothing.
	plugin.OnCompileCommand(".lsq settings");
	WithDialog([](HWND dialog)
	{
		Press(dialog, IDC_REMOVE);
		Press(dialog, IDCANCEL);
	});
	CHECK(plugin.Ranges().size() == 2);

	// The next session has the same ranges, and those of the position come back with their names.
	CLocalSquawksPlugin next;
	next.EnsureLoaded();
	CHECK(next.Ranges() == plugin.Ranges());
	next.OnCompileCommand(".lsq auto");
	CHECK(next.Ranges() == std::vector<std::string>({ "Radar 7402-7436", "Tower: A,B 4320-4321" }));
	CLocalSquawksPlugin last;
	last.OnCompileCommand(".lsq settings");
	WithDialog([](HWND dialog)
	{
		Press(dialog, IDC_OWN);
		CHECK(Cells(dialog) == "Radar|7402|7436|29;Zone|4370|4377|8;");
		Press(dialog, IDCANCEL);
	});
	CHECK(g_Dialogs == 4);
}

std::string g_Latest;
int g_Asks = 0;
int g_Pages = 0;

// Seconds of EuroScope, until the answer has been told. Then what was said.
std::string Seconds(CLocalSquawksPlugin& plugin)
{
	g_Messages.clear();
	for (int i = 0; i < 20; ++i)
	{
		plugin.OnTimer(2);
		Sleep(5);
	}
	std::string text;
	for (const std::string& message : g_Messages)
		text += message + ";";
	return text;
}

void Updates()
{
	using ESLocalSquawks::UpdateCheck;
	CHECK(UpdateCheck::VersionIn("https://github.com/compunutter/ESLocalSquawks/releases/tag/v1.10.2") == "1.10.2");
	for (const char* wrong : { "", "https://github.com/login", "/releases/tag/v", "/releases/tag/v1.4", "/releases/tag/v1.4.0-beta", "/releases/tag/v1.4.0/x" })
		CHECK(UpdateCheck::VersionIn(wrong).empty());
	CHECK(UpdateCheck::IsNewer("1.10.0", "1.9.9") && UpdateCheck::IsNewer("2.0.0", "1.9.9") && UpdateCheck::IsNewer("1.4.1", "1.4.0"));
	CHECK(!UpdateCheck::IsNewer("1.4.0", "1.4.0") && !UpdateCheck::IsNewer("1.3.9", "1.4.0") && !UpdateCheck::IsNewer("", "1.4.0"));

	UpdateCheck::Ask = [] { ++g_Asks; return g_Latest; };
	UpdateCheck::OpenPage = [] { ++g_Pages; };
	const std::string mine = ESLocalSquawks::kVersion;
	g_Settings.clear();

	// At the start only a newer version is worth a message, and it does not open anything.
	g_Latest = "99.0.0";
	CLocalSquawksPlugin plugin;
	CHECK(Seconds(plugin).find("ESLocalSquawks 99.0.0 is available. You have " + mine + ". Type .lsq update") == 0);
	CHECK(g_Asks == 1 && g_Pages == 0 && Seconds(plugin).empty() && g_Asks == 1);
	for (const char* quiet : { "", ESLocalSquawks::kVersion, "1.0.0" })
	{
		g_Latest = quiet;
		CLocalSquawksPlugin other;
		CHECK(Seconds(other).empty());
	}
	CHECK(g_Asks == 4);

	// By hand there is always an answer.
	g_Latest = "99.0.0";
	plugin.OnCompileCommand(".lsq update");
	CHECK(Seconds(plugin).find("Its page opens in your browser") != std::string::npos && g_Pages == 1);
	g_Latest = mine;
	plugin.OnCompileCommand(".lsq update");
	CHECK(Seconds(plugin) == "ESLocalSquawks " + mine + " is the latest version;");
	g_Latest = "";
	plugin.OnCompileCommand(".lsq update");
	CHECK(Seconds(plugin) == "GitHub could not be reached to look for a new version;" && g_Pages == 1);

	// Turned off, the next start does not ask. By hand it still does.
	g_Latest = "99.0.0";
	g_Asks = 0;
	plugin.OnCompileCommand(".lsq update OFF");
	CLocalSquawksPlugin off;
	CHECK(Seconds(off).empty() && g_Asks == 0);
	off.OnCompileCommand(".lsq update");
	CHECK(!Seconds(off).empty() && g_Asks == 1);
	off.OnCompileCommand(".lsq update on");
	CLocalSquawksPlugin on;
	CHECK(!Seconds(on).empty() && g_Asks == 2);
	g_Settings.clear();
}

DWORD WINAPI Work(void* desktop)
{
	SetThreadDesktop(static_cast<HDESK>(desktop));
	char folder[MAX_PATH] = "";
	GetTempPathA(sizeof(folder), folder);
	const std::string ese = std::string(folder) + "ESLocalSquawksTest.ese";
	if (FILE* const file = std::fopen(ese.c_str(), "wb"))
	{
		std::fputs("[POSITIONS]\nEGDY_APP:Yeovil Radar:127.350:DYA:-:EGDY:APP:-:-:7402:7436:4320:4321:N051.00.33.000:W002.38.19.000\n", file);
		std::fclose(file);
	}
	Updates();
	Run(ese);
	DeleteFileA(ese.c_str());
	return 0;
}

} // namespace

int main(int argc, char** argv)
{
	if (argc > 1 && std::strcmp(argv[1], "github") == 0)
	{
		const std::string latest = ESLocalSquawks::UpdateCheck::Ask();
		std::printf("latest release: %s\n", latest.c_str());
		return latest.empty() ? 1 : 0;
	}
	g_Picture = argc > 1 ? argv[1] : "";
	const HDESK desktop = CreateDesktopA("ESLocalSquawksTest", NULL, NULL, 0, GENERIC_ALL, NULL);
	const HANDLE thread = desktop != NULL ? CreateThread(NULL, 0, &Work, desktop, 0, NULL) : NULL;
	if (thread == NULL || WaitForSingleObject(thread, 60000) != WAIT_OBJECT_0)
	{
		std::puts("FAILED: did not finish");
		return 2;
	}
	std::printf("%d checks, %d failed\n", g_Checked, g_Failed);
	return g_Failed == 0 ? 0 : 1;
}
