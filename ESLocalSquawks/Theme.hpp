#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace ESLocalSquawks
{

// The same colours as the windows of ESMiniView and ESWebView.
const COLORREF kThemeFrame = RGB(70, 78, 90);
const COLORREF kThemeBar = RGB(38, 43, 51);
const COLORREF kThemePage = RGB(27, 30, 36);
const COLORREF kThemeText = RGB(218, 222, 228);
const COLORREF kThemeDim = RGB(146, 153, 165);
const COLORREF kThemeOff = RGB(98, 104, 114);

inline void FillBox(HDC dc, const RECT& box, COLORREF color)
{
	SetDCBrushColor(dc, color);
	FillRect(dc, &box, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

} // namespace ESLocalSquawks
