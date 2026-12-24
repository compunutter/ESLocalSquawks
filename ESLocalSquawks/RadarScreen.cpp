#include "RadarScreen.hpp"
#include "ListView.hpp"

#include <cstring>
#include <string>

namespace
{

const int kObjectList = 1;
const char* kMenuId = "menu";
const char* kBarId = "header";
const char* kSummaryId = "summary";
const char* kCollapseId = "collapse";
const char* kCloseId = "close";

bool Is(const char* objectId, const char* name)
{
	return objectId != NULL && std::strcmp(objectId, name) == 0;
}

// The parts the list is dragged by.
bool IsHandle(const char* objectId)
{
	return Is(objectId, kBarId) || Is(objectId, kSummaryId);
}

} // namespace

CLocalSquawksScreen::CLocalSquawksScreen(CLocalSquawksPlugin* plugin)
	: m_Plugin(plugin)
	, m_X(8)
	, m_Y(40)
	, m_Grabbed(false)
	, m_GrabDx(0)
	, m_GrabDy(0)
{
}

CLocalSquawksScreen::~CLocalSquawksScreen()
{
	if (m_Plugin != NULL)
		m_Plugin->UnregisterScreen(this);
}

void CLocalSquawksScreen::Detach()
{
	m_Plugin = NULL;
}

bool CLocalSquawksScreen::ParseStored(const char* text, int& value) const
{
	if (text == NULL || text[0] == '\0')
		return false;
	int parsed = 0;
	for (const char* cursor = text; *cursor != '\0'; ++cursor)
	{
		if (*cursor < '0' || *cursor > '9')
			return false;
		parsed = parsed * 10 + (*cursor - '0');
		if (parsed > 10000)
			return false;
	}
	value = parsed;
	return true;
}

void CLocalSquawksScreen::OnAsrContentLoaded(bool Loaded)
{
	(void)Loaded;
	const char* xText = GetDataFromAsr("ESLocalSquawksX");
	const std::string xCopy = xText != NULL ? xText : "";
	const char* yText = GetDataFromAsr("ESLocalSquawksY");
	const std::string yCopy = yText != NULL ? yText : "";

	int parsed = 0;
	if (ParseStored(xCopy.c_str(), parsed))
		m_X = parsed;
	if (ParseStored(yCopy.c_str(), parsed))
		m_Y = parsed;
}

void CLocalSquawksScreen::OnAsrContentToBeSaved(void)
{
	Persist();
}

void CLocalSquawksScreen::Persist()
{
	const std::string x = std::to_string(m_X);
	const std::string y = std::to_string(m_Y);
	SaveDataToAsr("ESLocalSquawksX", "Local squawk list X", x.c_str());
	SaveDataToAsr("ESLocalSquawksY", "Local squawk list Y", y.c_str());
}

void CLocalSquawksScreen::OnButtonDownScreenObject(
	int ObjectType,
	const char* sObjectId,
	POINT Pt,
	RECT Area,
	int Button)
{
	(void)ObjectType;
	(void)Area;
	(void)Button;
	if (m_Plugin == NULL || !IsHandle(sObjectId))
		return;
	m_Grabbed = true;
	m_GrabDx = Pt.x - m_X;
	m_GrabDy = Pt.y - m_Y;
}

void CLocalSquawksScreen::OnMoveScreenObject(
	int ObjectType,
	const char* sObjectId,
	POINT Pt,
	RECT Area,
	bool Released)
{
	(void)ObjectType;
	(void)Area;
	if (!IsHandle(sObjectId))
		return;
	if (!m_Grabbed)
	{
		m_GrabDx = Pt.x - m_X;
		m_GrabDy = Pt.y - m_Y;
		m_Grabbed = true;
	}
	m_X = Pt.x - m_GrabDx;
	m_Y = Pt.y - m_GrabDy;
	if (m_X < 0)
		m_X = 0;
	if (m_Y < 0)
		m_Y = 0;
	if (Released)
	{
		m_Grabbed = false;
		Persist();
	}
}

void CLocalSquawksScreen::OnClickScreenObject(
	int ObjectType,
	const char* sObjectId,
	POINT Pt,
	RECT Area,
	int Button)
{
	(void)ObjectType;
	(void)Pt;
	if (m_Plugin == NULL)
		return;
	m_Grabbed = false;

	const bool left = Button == EuroScopePlugIn::BUTTON_LEFT;
	const bool right = Button == EuroScopePlugIn::BUTTON_RIGHT;
	if ((left && Is(sObjectId, kMenuId)) || (right && IsHandle(sObjectId)))
		m_Plugin->OpenOptions(Area);
	else if (left && Is(sObjectId, kCollapseId))
		m_Plugin->ToggleCollapsed();
	else if (left && Is(sObjectId, kCloseId))
		m_Plugin->HideList();
}

void CLocalSquawksScreen::OnDoubleClickScreenObject(
	int ObjectType,
	const char* sObjectId,
	POINT Pt,
	RECT Area,
	int Button)
{
	(void)ObjectType;
	(void)Pt;
	(void)Area;
	m_Grabbed = false;
	if (m_Plugin != NULL && Button == EuroScopePlugIn::BUTTON_LEFT && Is(sObjectId, kBarId))
		m_Plugin->ToggleCollapsed();
}

void CLocalSquawksScreen::OnFunctionCall(int FunctionId, const char* sItemString, POINT Pt, RECT Area)
{
	(void)sItemString;
	(void)Pt;
	(void)Area;
	if (m_Plugin != NULL)
		m_Plugin->HandleFunction(FunctionId);
}

void CLocalSquawksScreen::OnRefresh(HDC hDC, int Phase)
{
	if (Phase != EuroScopePlugIn::REFRESH_PHASE_AFTER_LISTS)
		return;
	if (m_Plugin == NULL)
		return;

	m_Plugin->EnsureLoaded();
	if (!m_Plugin->Visible())
		return;

	m_Plugin->CollectTraffic();

	ESLocalSquawks::ListContent content;
	content.ranges = m_Plugin->Ranges();
	content.free = m_Plugin->FreeText();
	content.note = m_Plugin->Note();
	content.rows = m_Plugin->Rows();
	content.columns = m_Plugin->Columns();
	content.collapsed = m_Plugin->Collapsed();
	const ESLocalSquawks::ListParts parts = ESLocalSquawks::DrawList(hDC, m_X, m_Y, content);

	AddScreenObject(kObjectList, kBarId, parts.bar, true, "Local squawks");
	if (!IsRectEmpty(&parts.summary))
		AddScreenObject(kObjectList, kSummaryId, parts.summary, true, "Local squawks");
	AddScreenObject(kObjectList, kMenuId, parts.menu, false, "Local squawks: options");
	AddScreenObject(kObjectList, kCollapseId, parts.collapse, false,
		content.collapsed ? "Local squawks: expand" : "Local squawks: collapse");
	AddScreenObject(kObjectList, kCloseId, parts.close, false, "Local squawks: hide, .lsq on shows it again");
}
