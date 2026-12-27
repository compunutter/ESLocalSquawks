#include "RangeDialog.hpp"
#include "resource.h"

#include <commctrl.h>

EXTERN_C IMAGE_DOS_HEADER __ImageBase;

namespace ESLocalSquawks
{
namespace
{

const int kNameLength = 20;

// As it was typed, so it may not be a range yet.
struct Row
{
	std::string name;
	std::string from;
	std::string to;
};

std::string Trimmed(const std::string& text)
{
	const std::size_t begin = text.find_first_not_of(" \t");
	if (begin == std::string::npos)
		return std::string();
	return text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
}

std::vector<Row> RowsOf(const std::vector<CodeSpan>& spans, const RangeNames& names)
{
	std::vector<Row> rows;
	for (const CodeSpan& span : spans)
		rows.push_back({ NameOf(names, span), FormatCode(span.start), FormatCode(span.end) });
	return rows;
}

// What is wrong with the row, or nothing. control is the field to correct.
std::string ReadRow(const Row& row, CodeSpan& span, int& control)
{
	control = IDC_FROM;
	if (row.from.empty())
		return "Enter the first code of the range.";
	if (!ParseSquawkCode(row.from, span.start))
		return row.from + " is not a squawk. It has four digits, each from 0 to 7.";
	control = IDC_TO;
	span.end = span.start;		// one code only
	if (!row.to.empty() && !ParseSquawkCode(row.to, span.end))
		return row.to + " is not a squawk. It has four digits, each from 0 to 7.";
	if (OctalValue(span.end) < OctalValue(span.start))
		return "The last code is before the first one.";
	return std::string();
}

class RangeDialog
{
public:
	explicit RangeDialog(RangeSettings& settings)
		: m_Settings(settings)
		, m_Follow(settings.follow)
		, m_Position(RowsOf(settings.positionSpans, settings.names))
		, m_Own(RowsOf(settings.ownSpans, settings.names))
	{
	}

	static INT_PTR CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
	{
		if (message == WM_INITDIALOG)
		{
			SetWindowLongPtrA(window, DWLP_USER, lParam);
			reinterpret_cast<RangeDialog*>(lParam)->Start(window);
			return TRUE;
		}
		RangeDialog* const self = reinterpret_cast<RangeDialog*>(GetWindowLongPtrA(window, DWLP_USER));
		if (self == NULL)
			return FALSE;
		if (message == WM_COMMAND)
			return self->Command(LOWORD(wParam), HIWORD(wParam));
		if (message == WM_NOTIFY)
			self->Notify(*reinterpret_cast<const NMHDR*>(lParam));
		return FALSE;
	}

private:
	std::vector<Row>& Rows()
	{
		return m_Follow ? m_Position : m_Own;
	}

	HWND Item(int control) const
	{
		return GetDlgItem(m_Window, control);
	}

	std::string Text(int control) const
	{
		char text[64] = "";
		GetDlgItemTextA(m_Window, control, text, sizeof(text));
		return Trimmed(text);
	}

	void Start(HWND window)
	{
		m_Window = window;
		SendDlgItemMessageA(window, IDC_NAME, EM_LIMITTEXT, kNameLength, 0);
		SendDlgItemMessageA(window, IDC_FROM, EM_LIMITTEXT, 4, 0);
		SendDlgItemMessageA(window, IDC_TO, EM_LIMITTEXT, 4, 0);
		if (!m_Settings.position.empty())
			SetDlgItemTextA(window, IDC_FOLLOW, ("Follow the &position (" + m_Settings.position + ")").c_str());

		const HWND list = Item(IDC_RANGES);
		ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT);
		RECT box;
		GetClientRect(list, &box);
		const int width = box.right - GetSystemMetrics(SM_CXVSCROLL);
		const char* titles[] = { "Name", "From", "To", "Codes" };
		const int widths[] = { width - 3 * (width / 6), width / 6, width / 6, width / 6 };
		for (int i = 0; i < 4; ++i)
		{
			LVCOLUMNA column = {};
			column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
			column.pszText = const_cast<char*>(titles[i]);
			column.cx = widths[i];
			column.iSubItem = i;
			SendMessageA(list, LVM_INSERTCOLUMNA, i, reinterpret_cast<LPARAM>(&column));
		}
		CheckRadioButton(window, IDC_FOLLOW, IDC_OWN, m_Follow ? IDC_FOLLOW : IDC_OWN);
		Fill(0);
	}

	void SetCell(int row, int column, const std::string& text)
	{
		LVITEMA item = {};
		item.iSubItem = column;
		item.pszText = const_cast<char*>(text.c_str());
		SendDlgItemMessageA(m_Window, IDC_RANGES, LVM_SETITEMTEXTA, row, reinterpret_cast<LPARAM>(&item));
	}

	void ShowRow(int index)
	{
		const Row& row = Rows()[index];
		CodeSpan span;
		int control = 0;
		const bool valid = ReadRow(row, span, control).empty();
		SetCell(index, 0, row.name);
		SetCell(index, 1, row.from);
		SetCell(index, 2, row.to);
		SetCell(index, 3, valid ? std::to_string(OctalValue(span.end) - OctalValue(span.start) + 1) : "-");
	}

	// Shows the rows again, with this one selected if there is such a row.
	void Fill(int selected)
	{
		m_Filling = true;
		SendDlgItemMessageA(m_Window, IDC_RANGES, LVM_DELETEALLITEMS, 0, 0);
		const int count = static_cast<int>(Rows().size());
		for (int i = 0; i < count; ++i)
		{
			LVITEMA item = {};
			item.mask = LVIF_TEXT;
			item.iItem = i;
			item.pszText = const_cast<char*>("");
			SendDlgItemMessageA(m_Window, IDC_RANGES, LVM_INSERTITEMA, 0, reinterpret_cast<LPARAM>(&item));
			ShowRow(i);
		}
		m_Filling = false;
		m_Selected = -1;
		if (selected >= count)
			selected = count - 1;
		if (selected >= 0)
		{
			ListView_SetItemState(Item(IDC_RANGES), selected, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			ListView_EnsureVisible(Item(IDC_RANGES), selected, FALSE);
		}
		Select(selected);
	}

	void Enable(int control, bool enable)
	{
		// A disabled control must not keep the focus, or the keyboard stops working.
		if (!enable && GetFocus() == Item(control))
			SendMessageA(m_Window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(Item(IDC_RANGES)), TRUE);
		EnableWindow(Item(control), enable);
	}

	void Select(int index)
	{
		m_Selected = index;
		const int count = static_cast<int>(Rows().size());
		const Row row = index >= 0 ? Rows()[index] : Row();
		m_Filling = true;
		SetDlgItemTextA(m_Window, IDC_NAME, row.name.c_str());
		SetDlgItemTextA(m_Window, IDC_FROM, row.from.c_str());
		SetDlgItemTextA(m_Window, IDC_TO, row.to.c_str());
		m_Filling = false;

		const bool own = !m_Follow;
		Enable(IDC_NAME, index >= 0);
		Enable(IDC_FROM, own && index >= 0);
		Enable(IDC_TO, own && index >= 0);
		Enable(IDC_ADD, own);
		Enable(IDC_REMOVE, own && index >= 0);
		Enable(IDC_UP, own && index > 0);
		Enable(IDC_DOWN, own && index >= 0 && index + 1 < count);
		ShowMessage();
	}

	void ShowMessage()
	{
		std::string text;
		if (m_Selected >= 0)
		{
			CodeSpan span;
			int control = 0;
			text = ReadRow(Rows()[m_Selected], span, control);
			if (text.empty() && m_Follow)
				text = "The codes are those of the sector file. Only the names can be changed.";
		}
		else if (m_Follow)
			text = "There are no ranges for this position. You can use your own.";
		else if (Rows().empty())
			text = "Press Add for the first range.";
		SetDlgItemTextA(m_Window, IDC_MESSAGE, text.c_str());
	}

	void Notify(const NMHDR& header)
	{
		if (m_Filling || header.idFrom != IDC_RANGES || header.code != LVN_ITEMCHANGED)
			return;
		const NMLISTVIEW& change = reinterpret_cast<const NMLISTVIEW&>(header);
		if (((change.uNewState ^ change.uOldState) & LVIS_SELECTED) == 0)
			return;
		const int index = ListView_GetNextItem(Item(IDC_RANGES), -1, LVNI_SELECTED);
		if (index != m_Selected)
			Select(index);
	}

	void Focus(int control)
	{
		SendMessageA(m_Window, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(Item(control)), TRUE);
	}

	INT_PTR Command(int control, int code)
	{
		std::vector<Row>& rows = Rows();
		switch (control)
		{
		case IDC_FOLLOW:
		case IDC_OWN:
			if (code == BN_CLICKED && m_Follow != (control == IDC_FOLLOW))
			{
				m_Follow = !m_Follow;
				// The ranges of the position are a better start than none.
				if (!m_Follow && m_Own.empty())
					m_Own = m_Position;
				Fill(0);
			}
			return TRUE;
		case IDC_ADD:
			rows.push_back(Row());
			Fill(static_cast<int>(rows.size()) - 1);
			Focus(IDC_NAME);
			return TRUE;
		case IDC_REMOVE:
			if (m_Selected >= 0)
			{
				rows.erase(rows.begin() + m_Selected);
				Fill(m_Selected);
			}
			return TRUE;
		case IDC_UP:
		case IDC_DOWN:
		{
			const int other = m_Selected + (control == IDC_UP ? -1 : 1);
			if (m_Selected >= 0 && other >= 0 && other < static_cast<int>(rows.size()))
			{
				std::swap(rows[m_Selected], rows[other]);
				Fill(other);
			}
			return TRUE;
		}
		case IDC_NAME:
		case IDC_FROM:
		case IDC_TO:
			if (code == EN_CHANGE && !m_Filling && m_Selected >= 0)
			{
				Row& row = rows[m_Selected];
				(control == IDC_NAME ? row.name : control == IDC_FROM ? row.from : row.to) = Text(control);
				ShowRow(m_Selected);
				ShowMessage();
			}
			return TRUE;
		case IDOK:
			if (Accept())
				EndDialog(m_Window, IDOK);
			return TRUE;
		case IDCANCEL:
			EndDialog(m_Window, IDCANCEL);
			return TRUE;
		}
		return FALSE;
	}

	void Refuse(int row, int control, const std::string& text)
	{
		if (row >= 0)
			Fill(row);
		Focus(control);
		SetDlgItemTextA(m_Window, IDC_MESSAGE, text.c_str());
		MessageBeep(MB_ICONWARNING);
	}

	bool Accept()
	{
		const std::vector<Row>& rows = Rows();
		std::vector<CodeSpan> spans;
		if (!m_Follow && rows.empty())
		{
			Refuse(-1, IDC_ADD, "Add a range, or follow the position.");
			return false;
		}
		for (std::size_t i = 0; i < rows.size(); ++i)
		{
			CodeSpan span;
			int control = 0;
			std::string wrong = ReadRow(rows[i], span, control);
			// The name belongs to the codes, so the same ones twice could not have two. A sector
			// file that does it is not for the user to correct.
			for (std::size_t j = 0; j < spans.size() && wrong.empty() && !m_Follow; ++j)
			{
				if (spans[j] == span)
				{
					control = IDC_FROM;
					wrong = FormatSpan(span) + " is in the list twice.";
				}
			}
			if (!wrong.empty())
			{
				Refuse(static_cast<int>(i), control, wrong);
				return false;
			}
			spans.push_back(span);
		}

		RangeNames& names = m_Settings.names;
		if (!m_Follow)
		{
			// The names of removed ranges go too.
			for (const CodeSpan& old : m_Settings.ownSpans)
				names.erase(std::make_pair(old.start, old.end));
			m_Settings.ownSpans = spans;
		}
		for (std::size_t i = 0; i < rows.size(); ++i)
		{
			const std::pair<int, int> key(spans[i].start, spans[i].end);
			if (rows[i].name.empty())
				names.erase(key);
			else
				names[key] = rows[i].name;
		}
		m_Settings.follow = m_Follow;
		return true;
	}

	RangeSettings& m_Settings;
	bool m_Follow;
	std::vector<Row> m_Position;
	std::vector<Row> m_Own;
	HWND m_Window = NULL;
	int m_Selected = -1;
	bool m_Filling = false;		// the controls are changed by the dialog, not by the user
};

} // namespace

bool EditRanges(HWND owner, RangeSettings& settings)
{
	INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
	InitCommonControlsEx(&controls);
	RangeDialog dialog(settings);
	return DialogBoxParamA(reinterpret_cast<HINSTANCE>(&__ImageBase), MAKEINTRESOURCEA(IDD_RANGES), owner,
		RangeDialog::Procedure, reinterpret_cast<LPARAM>(&dialog)) == IDOK;
}

} // namespace ESLocalSquawks
