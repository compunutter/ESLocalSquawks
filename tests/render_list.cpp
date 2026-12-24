// Draws the list in its various states into a bitmap, to look at without EuroScope.
//   cl /EHsc /std:c++17 tests\render_list.cpp ESLocalSquawks\ListView.cpp ESLocalSquawks\Squawk.cpp user32.lib gdi32.lib
//   render_list list.bmp

#include "../ESLocalSquawks/ListView.hpp"

#include <cstdio>

using namespace ESLocalSquawks;

namespace
{

ListContent Sample(int count, int columns)
{
	ListContent content;
	content.ranges.push_back("0401-0450*");
	content.free = "37 free";
	content.columns = columns;
	for (int i = 0; i < count; ++i)
	{
		CodeRow row;
		const int value = 0401 + i;
		row.code = (value >> 9) * 1000 + (value >> 6 & 7) * 100 + (value >> 3 & 7) * 10 + (value & 7);
		row.used = i == 1 || i == 4 || i == 5;
		content.rows.push_back(row);
	}
	return content;
}

} // namespace

int main(int argc, char** argv)
{
	const int width = 860;
	const int height = 500;
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = height;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	void* bits = NULL;
	const HDC dc = CreateCompatibleDC(NULL);
	const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
	if (bitmap == NULL)
		return 1;
	SelectObject(dc, bitmap);
	const RECT all = { 0, 0, width, height };
	const HBRUSH scope = CreateSolidBrush(RGB(0, 0, 128));
	FillRect(dc, &all, scope);

	DrawList(dc, 10, 10, Sample(40, 4));
	DrawList(dc, 170, 10, Sample(8, 1));
	DrawList(dc, 170, 230, Sample(8, 4));
	DrawList(dc, 10, 300, Sample(6, 4));
	DrawList(dc, 330, 230, Sample(24, 2));

	ListContent several = Sample(12, 4);
	several.ranges = { "7201-7207", "7301-7310", "first 512" };
	DrawList(dc, 330, 10, several);

	ListContent collapsed = Sample(40, 4);
	collapsed.collapsed = true;
	DrawList(dc, 490, 10, collapsed);

	ListContent waiting;
	waiting.note = "Waiting for the position";
	DrawList(dc, 650, 10, waiting);
	waiting.note = "EGTE_APP has no squawk range in C:\\Users\\someone\\AppData\\Roaming\\EuroScope\\UK\\Data\\Sector\\UK.ese";
	DrawList(dc, 650, 100, waiting);
	ListContent none = Sample(0, 4);
	none.free = "0 free";
	none.note = "None free";
	DrawList(dc, 650, 230, none);
	GdiFlush();

	BITMAPFILEHEADER file = {};
	file.bfType = 0x4D42;
	file.bfOffBits = sizeof(file) + sizeof(info.bmiHeader);
	file.bfSize = file.bfOffBits + width * height * 4;
	FILE* out = std::fopen(argc > 1 ? argv[1] : "list.bmp", "wb");
	if (out == NULL)
		return 1;
	std::fwrite(&file, sizeof(file), 1, out);
	std::fwrite(&info.bmiHeader, sizeof(info.bmiHeader), 1, out);
	std::fwrite(bits, 4, width * height, out);
	std::fclose(out);
	return 0;
}
