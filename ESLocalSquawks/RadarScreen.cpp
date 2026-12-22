#include "RadarScreen.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace
{

const int kObjectList = 1;
const char* kHeaderId = "header";

const COLORREF kBody = RGB(0, 0, 0);
const COLORREF kHeader = RGB(100, 100, 100);
const COLORREF kHeaderHi = RGB(186, 186, 186);
const COLORREF kHeaderLo = RGB(40, 40, 40);
const COLORREF kBorder = RGB(140, 140, 140);
const COLORREF kTitle = RGB(255, 255, 255);
const COLORREF kFree = RGB(0, 255, 0);
const COLORREF kUsed = RGB(150, 150, 150);
const COLORREF kNote = RGB(180, 180, 180);

const int kPadX = 4;
const int kColGap = 6;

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

std::vector<std::string> SplitLines(const std::string& text)
{
	std::vector<std::string> lines;
	std::string line;
	for (std::size_t i = 0; i <= text.size(); ++i)
	{
		if (i == text.size() || text[i] == '\n')
		{
			lines.push_back(line);
			line.clear();
			continue;
		}
		if (text[i] != '\r')
			line.push_back(text[i]);
	}
	if (lines.empty())
		lines.push_back(std::string());
	return lines;
}

int TextWidth(HDC hdc, const std::string& text)
{
	SIZE size;
	size.cx = 0;
	size.cy = 0;
	if (!text.empty())
		GetTextExtentPoint32A(hdc, text.c_str(), static_cast<int>(text.size()), &size);
	return size.cx;
}

std::vector<std::string> WrapWords(HDC hdc, const std::string& text, int maxWidth)
{
	std::vector<std::string> lines;
	std::string line;
	std::string word;
	for (std::size_t i = 0; i <= text.size(); ++i)
	{
		const bool boundary = i == text.size() || text[i] == ' ' || text[i] == '\n';
		if (!boundary)
		{
			word.push_back(text[i]);
			continue;
		}
		if (!word.empty())
		{
			const std::string trial = line.empty() ? word : line + " " + word;
			if (!line.empty() && TextWidth(hdc, trial) > maxWidth)
			{
				lines.push_back(line);
				line = word;
			}
			else
			{
				line = trial;
			}
			word.clear();
		}
		if (i < text.size() && text[i] == '\n')
		{
			lines.push_back(line);
			line.clear();
		}
	}
	if (!line.empty())
		lines.push_back(line);
	if (lines.empty())
		lines.push_back(std::string());
	return lines;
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
	const std::string title = m_Plugin->Title().empty() ? std::string("SQ") : m_Plugin->Title();
	const std::string note = m_Plugin->Note();
	const int columns = m_Plugin->Columns() == 1 ? 1 : 2;
	const int count = static_cast<int>(rows.size());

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

	SIZE sample;
	sample.cx = 28;
	sample.cy = 14;
	GetTextExtentPoint32A(hDC, "0000", 4, &sample);
	const int colW = sample.cx > 8 ? sample.cx : 8;
	const int textH = sample.cy > 8 ? sample.cy : 12;
	const int rowH = textH + 1;

	const std::vector<std::string> headerLines = SplitLines(title);
	int contentW = colW;
	if (count > 0)
		contentW = columns * colW + (columns - 1) * kColGap;
	for (std::size_t i = 0; i < headerLines.size(); ++i)
	{
		const int lineWidth = TextWidth(hDC, headerLines[i]);
		if (lineWidth > contentW)
			contentW = lineWidth;
	}

	std::vector<std::string> noteLines;
	if (count == 0)
	{
		const std::string shown = note.empty() ? std::string("No local range") : note;
		noteLines = WrapWords(hDC, shown, contentW > 168 ? contentW : 168);
		for (std::size_t i = 0; i < noteLines.size(); ++i)
		{
			const int lineWidth = TextWidth(hDC, noteLines[i]);
			if (lineWidth > contentW)
				contentW = lineWidth;
		}
	}

	int colGap = kColGap;
	if (count > 0 && columns > 1)
	{
		const int natural = columns * colW + (columns - 1) * kColGap;
		if (contentW > natural)
			colGap = (contentW - columns * colW) / (columns - 1);
		else
			contentW = natural;
	}

	const int width = contentW + kPadX * 2;
	const int chrome = 2;
	const int headerLinesCount = static_cast<int>(headerLines.size());
	const int headerH = chrome * 2 + headerLinesCount * textH;
	const int bodyRows = count == 0
		? (noteLines.empty() ? 1 : static_cast<int>(noteLines.size()))
		: (count + columns - 1) / columns;
	const int height = headerH + bodyRows * rowH;

	RECT all;
	all.left = m_X;
	all.top = m_Y;
	all.right = m_X + width;
	all.bottom = m_Y + height;
	RECT head = all;
	head.bottom = m_Y + headerH;

	HBRUSH bodyBrush = CreateSolidBrush(kBody);
	HBRUSH headerBrush = CreateSolidBrush(kHeader);
	HBRUSH hiBrush = CreateSolidBrush(kHeaderHi);
	HBRUSH loBrush = CreateSolidBrush(kHeaderLo);
	HBRUSH frameBrush = CreateSolidBrush(kBorder);
	FillRect(hDC, &all, bodyBrush);
	FillRect(hDC, &head, headerBrush);

	RECT hiLine = head;
	hiLine.left = head.left + 1;
	hiLine.right = head.right - 1;
	hiLine.top = head.top + 1;
	hiLine.bottom = head.top + 2;
	FillRect(hDC, &hiLine, hiBrush);
	RECT leftLine = head;
	leftLine.left = head.left + 1;
	leftLine.right = head.left + 2;
	leftLine.top = head.top + 1;
	leftLine.bottom = head.bottom - 1;
	FillRect(hDC, &leftLine, hiBrush);
	RECT loLine = head;
	loLine.top = head.bottom - 1;
	FillRect(hDC, &loLine, loBrush);
	FrameRect(hDC, &all, frameBrush);

	SetTextColor(hDC, kTitle);
	int textY = head.top + chrome;
	for (std::size_t i = 0; i < headerLines.size(); ++i)
	{
		const std::string& line = headerLines[i];
		if (!line.empty())
			TextOutA(hDC, m_X + kPadX, textY, line.c_str(), static_cast<int>(line.size()));
		textY += textH;
	}

	if (count == 0)
	{
		SetTextColor(hDC, kNote);
		for (std::size_t i = 0; i < noteLines.size(); ++i)
		{
			const std::string& line = noteLines[i];
			const int y = m_Y + headerH + static_cast<int>(i) * rowH;
			if (!line.empty())
				TextOutA(hDC, m_X + kPadX, y, line.c_str(), static_cast<int>(line.size()));
		}
	}
	else
	{
		for (int index = 0; index < count; ++index)
		{
			const ESLocalSquawks::CodeRow& row = rows[static_cast<std::size_t>(index)];
			const int column = index % columns;
			const int line = index / columns;
			const int x = m_X + kPadX + column * (colW + colGap);
			const int y = m_Y + headerH + line * rowH;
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
	DeleteObject(hiBrush);
	DeleteObject(loBrush);
	DeleteObject(frameBrush);
}
