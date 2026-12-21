#include "RadarScreen.hpp"

#include <cstring>
#include <string>

namespace
{

const int kObjectList = 1;
const char* kHeaderId = "header";

const COLORREF kBody = RGB(0, 0, 0);
const COLORREF kHeader = RGB(40, 40, 40);
const COLORREF kBorder = RGB(120, 120, 120);
const COLORREF kTitle = RGB(210, 210, 210);
const COLORREF kFree = RGB(0, 255, 0);
const COLORREF kUsed = RGB(150, 150, 150);
const COLORREF kNote = RGB(180, 180, 180);

const int kPadX = 6;
const int kHeaderH = 18;
const int kRowH = 16;
const int kColW = 46;
const int kColGap = 10;

HFONT MakeFont(bool strike)
{
	return CreateFontA(
		-14,
		0,
		0,
		0,
		FW_NORMAL,
		FALSE,
		strike ? TRUE : FALSE,
		FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		DEFAULT_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE,
		"EuroScope");
}

} // namespace

CLocalSquawksScreen::CLocalSquawksScreen(CLocalSquawksPlugin* plugin)
	: m_Plugin(plugin)
	, m_X(8)
	, m_Y(40)
	, m_Grabbed(false)
	, m_Moved(false)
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
	if (m_Plugin == NULL || sObjectId == NULL || std::strcmp(sObjectId, kHeaderId) != 0)
		return;
	m_Grabbed = true;
	m_Moved = false;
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
	if (sObjectId == NULL || std::strcmp(sObjectId, kHeaderId) != 0)
		return;
	if (!m_Grabbed)
	{
		m_GrabDx = Pt.x - m_X;
		m_GrabDy = Pt.y - m_Y;
		m_Grabbed = true;
	}
	m_Moved = true;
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
	if (m_Plugin == NULL || sObjectId == NULL || std::strcmp(sObjectId, kHeaderId) != 0)
		return;
	const bool open = Button == EuroScopePlugIn::BUTTON_RIGHT
		|| (Button == EuroScopePlugIn::BUTTON_LEFT && !m_Moved);
	m_Moved = false;
	m_Grabbed = false;
	if (open)
		m_Plugin->OpenOptions(Area);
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

	const std::vector<ESLocalSquawks::CodeRow>& rows = m_Plugin->Rows();
	const std::string title = m_Plugin->Title().empty() ? std::string("Local squawks") : m_Plugin->Title();
	const std::string note = m_Plugin->Note();
	const int columns = m_Plugin->Columns() == 1 ? 1 : 2;
	const int count = static_cast<int>(rows.size());
	const int bodyRows = count == 0 ? 1 : (count + columns - 1) / columns;

	const int saved = SaveDC(hDC);
	HFONT font = MakeFont(false);
	HFONT strike = MakeFont(true);
	if (font == NULL)
	{
		RestoreDC(hDC, saved);
		if (strike != NULL)
			DeleteObject(strike);
		return;
	}

	SetBkMode(hDC, TRANSPARENT);
	HGDIOBJ previous = SelectObject(hDC, font);

	SIZE titleSize;
	titleSize.cx = 80;
	titleSize.cy = 14;
	GetTextExtentPoint32A(hDC, title.c_str(), static_cast<int>(title.size()), &titleSize);

	const int gridWidth = columns * kColW + (columns - 1) * kColGap;
	int width = titleSize.cx;
	if (gridWidth > width)
		width = gridWidth;
	if (!note.empty() && count == 0)
	{
		SIZE noteSize;
		noteSize.cx = 0;
		GetTextExtentPoint32A(hDC, note.c_str(), static_cast<int>(note.size()), &noteSize);
		if (noteSize.cx > width)
			width = noteSize.cx;
	}
	width += kPadX * 2;
	if (width < 80)
		width = 80;

	const int height = kHeaderH + bodyRows * kRowH;
	RECT all;
	all.left = m_X;
	all.top = m_Y;
	all.right = m_X + width;
	all.bottom = m_Y + height;
	RECT head = all;
	head.bottom = m_Y + kHeaderH;

	HBRUSH bodyBrush = CreateSolidBrush(kBody);
	HBRUSH headerBrush = CreateSolidBrush(kHeader);
	HBRUSH frameBrush = CreateSolidBrush(kBorder);
	FillRect(hDC, &all, bodyBrush);
	FillRect(hDC, &head, headerBrush);
	FrameRect(hDC, &all, frameBrush);

	SetTextColor(hDC, kTitle);
	const int titleY = m_Y + (kHeaderH - titleSize.cy) / 2;
	TextOutA(hDC, m_X + kPadX, titleY > m_Y ? titleY : m_Y + 1, title.c_str(), static_cast<int>(title.size()));

	if (count == 0)
	{
		const std::string shown = note.empty() ? std::string("No local range") : note;
		SetTextColor(hDC, kNote);
		TextOutA(hDC, m_X + kPadX, m_Y + kHeaderH + 1, shown.c_str(), static_cast<int>(shown.size()));
	}
	else
	{
		for (int index = 0; index < count; ++index)
		{
			const ESLocalSquawks::CodeRow& row = rows[static_cast<std::size_t>(index)];
			const int column = index % columns;
			const int line = index / columns;
			const int x = m_X + kPadX + column * (kColW + kColGap);
			const int y = m_Y + kHeaderH + line * kRowH + 1;
			SelectObject(hDC, (row.used && strike != NULL) ? strike : font);
			SetTextColor(hDC, row.used ? kUsed : kFree);
			const std::string code = ESLocalSquawks::FormatCode(row.code);
			TextOutA(hDC, x, y, code.c_str(), static_cast<int>(code.size()));
		}
	}

	AddScreenObject(kObjectList, kHeaderId, head, true, "Local squawks");

	SelectObject(hDC, previous);
	RestoreDC(hDC, saved);
	DeleteObject(font);
	if (strike != NULL)
		DeleteObject(strike);
	DeleteObject(bodyBrush);
	DeleteObject(headerBrush);
	DeleteObject(frameBrush);
}
