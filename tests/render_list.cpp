// Draws the list into bitmaps, to look at without EuroScope: its various states in one, and
// the two pictures of the README.
//   cl /EHsc /std:c++17 tests\render_list.cpp ESLocalSquawks\ListView.cpp ESLocalSquawks\Squawk.cpp user32.lib gdi32.lib
//   render_list <folder>		writes states.bmp, list.bmp and layouts.bmp

#include "../ESLocalSquawks/ListView.hpp"

#include <cstdio>

using namespace ESLocalSquawks;

namespace
{

// What the plugin shows for these ranges when these codes are on the radar.
ListContent Sample(const std::string& ranges, const std::vector<int>& used, int columns, int limit = 0,
	UsedStyle style = UsedStyle::Strike, const RangeNames& names = RangeNames())
{
	ListContent content;
	std::vector<CodeSpan> spans;
	ParseRangeList(ranges, spans);
	for (const CodeSpan& span : spans)
		content.ranges.push_back(FormatNamedSpan(span, names));
	bool truncated = false;
	const std::vector<int> range = ExpandSpans(spans, 512, truncated);
	if (truncated)
		content.ranges.push_back("first 512");
	content.free = std::to_string(CountFree(range, used)) + " free";
	content.rows = BuildRows(range, used, style, limit, spans);
	content.columns = columns;
	if (content.rows.empty())
		content.note = "None free";
	return content;
}

class Canvas
{
public:
	Canvas(int width, int height)
		: m_Width(width)
		, m_Height(height)
	{
		m_Info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		m_Info.bmiHeader.biWidth = width;
		m_Info.bmiHeader.biHeight = height;
		m_Info.bmiHeader.biPlanes = 1;
		m_Info.bmiHeader.biBitCount = 32;
		dc = CreateCompatibleDC(NULL);
		m_Bitmap = CreateDIBSection(dc, &m_Info, DIB_RGB_COLORS, &m_Bits, NULL, 0);
		m_Old = SelectObject(dc, m_Bitmap);
		const RECT all = { 0, 0, width, height };
		SetDCBrushColor(dc, RGB(0, 0, 128));
		FillRect(dc, &all, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
	}

	~Canvas()
	{
		SelectObject(dc, m_Old);
		DeleteObject(m_Bitmap);
		DeleteDC(dc);
	}

	bool Save(const std::string& path) const
	{
		GdiFlush();
		BITMAPFILEHEADER file = {};
		file.bfType = 0x4D42;
		file.bfOffBits = sizeof(file) + sizeof(m_Info.bmiHeader);
		file.bfSize = file.bfOffBits + m_Width * m_Height * 4;
		FILE* out = m_Bits != NULL ? std::fopen(path.c_str(), "wb") : NULL;
		if (out == NULL)
			return false;
		std::fwrite(&file, sizeof(file), 1, out);
		std::fwrite(&m_Info.bmiHeader, sizeof(m_Info.bmiHeader), 1, out);
		std::fwrite(m_Bits, 4, m_Width * m_Height, out);
		return std::fclose(out) == 0;
	}

	HDC dc;

private:
	int m_Width;
	int m_Height;
	BITMAPINFO m_Info = {};
	HBITMAP m_Bitmap;
	HGDIOBJ m_Old;
	void* m_Bits = NULL;
};

} // namespace

int main(int argc, char** argv)
{
	const std::string folder = argc > 1 ? std::string(argv[1]) + "\\" : "";
	const std::string range = "0401-0450";
	const std::vector<int> used = { 402, 405, 406, 421 };
	const std::vector<int> both = { 7201, 7203, 7301 };
	ListContent collapsed = Sample(range, used, 4);
	collapsed.collapsed = true;

	Canvas states(860, 530);
	DrawList(states.dc, 10, 10, Sample(range, used, 4));
	DrawList(states.dc, 170, 10, Sample(range, used, 1, 8));
	DrawList(states.dc, 170, 230, Sample(range, used, 4, 8));
	DrawList(states.dc, 10, 300, Sample(range, used, 4, 6));
	DrawList(states.dc, 330, 10, Sample("7201-7207,7301-7777", both, 4, 12));
	DrawList(states.dc, 330, 230, Sample(range, used, 2, 24));
	DrawList(states.dc, 490, 10, collapsed);
	ListContent waiting;
	waiting.note = "Waiting for the position";
	DrawList(states.dc, 650, 10, waiting);
	waiting.note = "EGTE_APP has no squawk range in C:\\Users\\someone\\AppData\\Roaming\\EuroScope\\UK\\Data\\Sector\\UK.ese";
	DrawList(states.dc, 650, 100, waiting);
	DrawList(states.dc, 650, 250, Sample("0402-0402", used, 4, 0, UsedStyle::Hide));

	const std::string three = "7402-7436,4320-4327,4370-4377";
	DrawList(states.dc, 490, 60, Sample(three, { 7403, 4321 }, 4, 0, UsedStyle::Strike,
		{ { { 7402, 7436 }, "Radar" }, { { 4320, 4327 }, "Tower" }, { { 4370, 4377 }, "Zone" } }));
	DrawList(states.dc, 650, 340, Sample("7201-7203,7301-7303", both, 1));

	Canvas list(165, 245);
	DrawList(list.dc, 12, 12, Sample(range, used, 4));

	Canvas layouts(622, 182);
	DrawList(layouts.dc, 12, 12, Sample("7201-7207,7301-7310", both, 4));
	DrawList(layouts.dc, 165, 12, Sample(range, used, 4, 8, UsedStyle::Hide));
	DrawList(layouts.dc, 318, 12, Sample(range, used, 2, 10));
	DrawList(layouts.dc, 471, 12, collapsed);

	const bool saved = states.Save(folder + "states.bmp") && list.Save(folder + "list.bmp")
		&& layouts.Save(folder + "layouts.bmp");
	return saved ? 0 : 1;
}
