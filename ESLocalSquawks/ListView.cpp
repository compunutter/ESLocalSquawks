#include "ListView.hpp"

#include "Theme.hpp"

#include <algorithm>

namespace ESLocalSquawks
{
namespace
{

// The title bar has the measures of the ESMiniView and ESWebView one.
const int kEdge = 4;
const int kBar = 22;
const int kButton = 22;

const int kMargin = 9;
const int kPad = 4;			// above and below each block of text
const int kColumnGap = 9;
const int kDivider = 2 * kPad + 1;	// between the codes of two ranges, with the line in the middle

HFONT MakeFont(int weight, bool strike)
{
	return CreateFontA(-12, 0, 0, 0, weight, FALSE, FALSE, strike ? TRUE : FALSE, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
}

SIZE Measure(HDC dc, const std::string& text)
{
	SIZE size = { 0, 0 };
	if (!text.empty())
		GetTextExtentPoint32A(dc, text.c_str(), static_cast<int>(text.size()), &size);
	return size;
}

void Write(HDC dc, const std::string& text, RECT box, COLORREF color, UINT format)
{
	SetTextColor(dc, color);
	DrawTextA(dc, text.c_str(), static_cast<int>(text.size()), &box, format | DT_NOPREFIX);
}

void Stroke(HDC dc, int x1, int y1, int x2, int y2)
{
	MoveToEx(dc, x1, y1, NULL);
	LineTo(dc, x2, y2);
}

void DrawButtons(HDC dc, const ListParts& parts, bool collapsed)
{
	SelectObject(dc, GetStockObject(DC_PEN));
	SetDCPenColor(dc, kThemeText);

	int x = (parts.menu.left + parts.menu.right) / 2;
	const int y = (parts.menu.top + parts.menu.bottom) / 2;
	for (int line = -4; line <= 4; line += 4)
		Stroke(dc, x - 5, y + line, x + 6, y + line);

	x = (parts.collapse.left + parts.collapse.right) / 2;
	const int tip = collapsed ? 2 : -2;
	Stroke(dc, x - 4, y - tip, x, y + tip);
	Stroke(dc, x, y + tip, x + 5, y - tip - (collapsed ? 1 : -1));

	x = (parts.close.left + parts.close.right) / 2;
	Stroke(dc, x - 4, y - 4, x + 5, y + 5);
	Stroke(dc, x - 4, y + 4, x + 5, y - 5);
}

} // namespace

ListParts DrawList(HDC dc, int x, int y, const ListContent& content)
{
	const int saved = SaveDC(dc);
	const HFONT font = MakeFont(FW_NORMAL, false);
	const HFONT bold = MakeFont(FW_SEMIBOLD, false);
	const HFONT strike = MakeFont(FW_NORMAL, true);
	SetBkMode(dc, TRANSPARENT);
	SetTextAlign(dc, TA_LEFT | TA_TOP);

	// The width does not depend on being collapsed, so the buttons stay under the mouse.
	const std::string title = content.collapsed && !content.free.empty() ? content.free : "Squawks";
	SelectObject(dc, bold);
	int inner = 3 * kButton + 8 + static_cast<int>(std::max(Measure(dc, "Squawks").cx, Measure(dc, "512 free").cx));

	SelectObject(dc, font);
	const SIZE code = Measure(dc, "0000");
	const int lineHeight = code.cy;
	const int rowHeight = code.cy + 1;
	const int columns = std::max(1, content.columns);
	const int freeWidth = Measure(dc, content.free).cx;
	for (std::size_t i = 0; i < content.ranges.size(); ++i)
	{
		const int beside = i == 0 && freeWidth > 0 ? kMargin + freeWidth : 0;
		inner = std::max(inner, static_cast<int>(Measure(dc, content.ranges[i]).cx) + beside + 2 * (kMargin - kEdge));
	}
	// The same width with and without codes, so the list does not jump when they arrive.
	inner = std::max(inner, columns * static_cast<int>(code.cx) + (columns - 1) * kColumnGap + 2 * (kMargin - kEdge));
	const int width = inner + 2 * kEdge;
	const int textWidth = width - 2 * kMargin;

	// Each range starts on a new row, below a line.
	struct Place
	{
		int column;
		int top;
	};
	std::vector<Place> places;
	std::vector<int> dividers;
	int column = 0;
	int rowTop = 0;
	for (std::size_t i = 0; i < content.rows.size(); ++i)
	{
		const bool divide = i > 0 && content.rows[i].span != content.rows[i - 1].span;
		if (divide || column == columns)
		{
			column = 0;
			rowTop += rowHeight;
		}
		if (divide)
		{
			dividers.push_back(rowTop + kPad);
			rowTop += kDivider;
		}
		places.push_back({ column++, rowTop });
	}

	int bodyHeight = 0;
	if (content.rows.empty())
	{
		RECT needed = { 0, 0, textWidth, 0 };
		DrawTextA(dc, content.note.c_str(), static_cast<int>(content.note.size()), &needed,
			DT_WORDBREAK | DT_EDITCONTROL | DT_CALCRECT | DT_NOPREFIX);
		bodyHeight = needed.bottom + 2 * kPad;
	}
	else
		bodyHeight = rowTop + rowHeight + 2 * kPad;
	const int summaryHeight = content.ranges.empty() ? 0
		: static_cast<int>(content.ranges.size()) * lineHeight + 2 * kPad;

	ListParts parts;
	const int barTop = y + kEdge;
	const int barBottom = barTop + kBar;
	const int right = x + width;
	parts.menu = { x + kEdge, barTop, x + kEdge + kButton, barBottom };
	parts.close = { right - kEdge - kButton, barTop, right - kEdge, barBottom };
	parts.collapse = { parts.close.left - kButton, barTop, parts.close.left, barBottom };
	parts.bar = { parts.menu.right, y, parts.collapse.left, barBottom };
	SetRectEmpty(&parts.summary);
	parts.all = { x, y, right, barBottom + kEdge };
	if (!content.collapsed)
		parts.all.bottom += summaryHeight + bodyHeight;

	FillBox(dc, parts.all, kThemeFrame);
	RECT inside = parts.all;
	InflateRect(&inside, -1, -1);
	FillBox(dc, inside, kThemeBar);
	DrawButtons(dc, parts, content.collapsed);

	RECT text = { parts.bar.left + 4, barTop, parts.bar.right, barBottom };
	SelectObject(dc, bold);
	Write(dc, title, text, kThemeText, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

	if (!content.collapsed)
	{
		const RECT page = { x + kEdge, barBottom, right - kEdge, parts.all.bottom - kEdge };
		FillBox(dc, page, kThemePage);
		SelectObject(dc, font);

		int top = page.top;
		if (summaryHeight > 0)
		{
			parts.summary = { page.left, top, page.right, top + summaryHeight };
			RECT line = { x + kMargin, top + kPad, right - kMargin, top + kPad + lineHeight };
			Write(dc, content.free, line, kThemeDim, DT_SINGLELINE | DT_RIGHT);
			for (const std::string& range : content.ranges)
			{
				Write(dc, range, line, kThemeText, DT_SINGLELINE);
				OffsetRect(&line, 0, lineHeight);
			}
			top += summaryHeight;
			const RECT rule = { page.left, top - 1, page.right, top };
			FillBox(dc, rule, kThemeFrame);
		}

		top += kPad;
		if (content.rows.empty())
		{
			const RECT box = { x + kMargin, top, right - kMargin, page.bottom };
			Write(dc, content.note, box, kThemeDim, DT_WORDBREAK | DT_EDITCONTROL);
		}
		for (const int divider : dividers)
		{
			const RECT rule = { x + kMargin, top + divider, right - kMargin, top + divider + 1 };
			FillBox(dc, rule, kThemeFrame);
		}
		// The first column lines up with the ranges and the last one with the free count.
		const int step = columns > 1 ? (textWidth - code.cx) / (columns - 1) : 0;
		for (std::size_t i = 0; i < content.rows.size(); ++i)
		{
			const CodeRow& row = content.rows[i];
			const int left = x + kMargin + places[i].column * step;
			const int codeTop = top + places[i].top;
			const RECT box = { left, codeTop, left + code.cx, codeTop + rowHeight };
			SelectObject(dc, row.used ? strike : font);
			Write(dc, FormatCode(row.code), box, row.used ? kThemeOff : kThemeText, DT_SINGLELINE | DT_NOCLIP);
		}
	}

	RestoreDC(dc, saved);
	DeleteObject(font);
	DeleteObject(bold);
	DeleteObject(strike);
	return parts;
}

} // namespace ESLocalSquawks
