#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"

#include <commdlg.h>
#include <ShObjIdl.h>
#include <wrl/client.h>

namespace Window
{
	constexpr size_t LONG_LIST = 60;
	constexpr std::wstring_view LINE_END = L"\r\n";

	/**
	 * @brief Finds something in a list of the game.
	 * @param list The list.
	 * @param nickname The nickname.
	 * @return The entry, or null if there is none.
	 */
	static const GameListItem* FindItem(GameList list, const std::wstring& nickname)
	{
		const auto name = ToNarrow(nickname);
		const auto& items = GetSnapshot().GetList(list);
		const auto item = std::ranges::lower_bound(
		    items, name, [](const auto& left, const auto& right) { return _stricmp(left.c_str(), right.c_str()) < 0; }, &GameListItem::nickname);
		return item == items.end() || _stricmp(item->nickname.c_str(), name.c_str()) != 0 ? nullptr : &*item;
	}

	/** @brief Adds the name that players see to a nickname, if there is one. */
	std::wstring AddName(GameList list, const std::wstring& nickname)
	{
		const auto* item = list == GameList::PlayerCommands ? nullptr : FindItem(list, nickname); // The command itself says enough
		return !item || item->name.empty() ? nickname : std::format(L"{} ({})", item->name, nickname);
	}

	/** @brief Checks whether a nickname is in a list. */
	bool IsKnown(GameList list, const std::wstring& nickname)
	{
		return nickname.empty() || GetSnapshot().GetList(list).empty() || FindItem(list, nickname);
	}

	/**
	 * @brief Removes the name that AddName has added.
	 * @param list The list of the game that it is from.
	 * @param text The text of the field.
	 * @return The nickname.
	 */
	static std::wstring RemoveName(GameList list, const std::wstring& text)
	{
		const auto start = text.rfind(L" (");
		if (start == std::wstring::npos || !text.ends_with(L')'))
			return text;

		// Names can have brackets too
		const auto nickname = text.substr(start + 2, text.size() - start - 3);
		return FindItem(list, nickname) ? nickname : text;
	}

	/**
	 * @brief Calls a function for each line of a text.
	 * @param text The text.
	 * @param function Gets a line, and returns what replaces it.
	 * @return The new text.
	 */
	template<typename Function>
	static std::wstring ForEachLine(const std::wstring& text, Function function)
	{
		std::wstring result;
		size_t start = 0;
		while (start < text.size())
		{
			const auto end = std::min(text.find(LINE_END, start), text.size());
			if (start)
				result += LINE_END;
			result += function(text.substr(start, end - start));
			start = end + LINE_END.size();
		}
		return result;
	}

	/** @brief Creates the controls of the field. */
	Field::Field(Panel& panel, FieldInfo info) : panel_(panel), info_(std::move(info))
	{
		label_ = panel.AddLabel(info_.isOptional ? info_.name + L" (optional)" : info_.name);

		switch (info_.kind)
		{
			case FieldInfo::Kind::Switch:
				control_ = panel.Add(L"BUTTON", L"On", WS_TABSTOP | BS_AUTOCHECKBOX);
				break;
			case FieldInfo::Kind::Choice:
				control_ = panel.Add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST);
				for (const auto& choice : info_.choices)
					SendMessageW(control_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(choice.c_str()));
				if (!info_.isOptional)
					SendMessageW(control_, CB_SETCURSEL, 0, 0);
				break;
			case FieldInfo::Kind::Color:
				control_ = panel.AddTextField();
				search_ = panel.AddButton(L"...", [this] { ChooseColor(); });
				break;
			case FieldInfo::Kind::File:
				control_ = panel.AddTextField();
				search_ = panel.AddButton(L"...", [this] { ChooseFile(); });
				break;
			case FieldInfo::Kind::Lines:
				control_ = panel.AddTextField(ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL);
				SendMessageW(control_, EM_SETLIMITTEXT, 0, 0); // the most that is possible
				if (info_.list != GameList::None)
					AddSearchButton();
				break;
			default:
				if (!HasDropDown())
				{
					control_ = panel.AddTextField();
					if (info_.list != GameList::None)
						AddSearchButton();
					break;
				}

				// The list is long, so it is only filled if someone opens it
				control_ = panel.Add(L"COMBOBOX",
				    L"",
				    WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL | (info_.list != GameList::None ? CBS_OWNERDRAWFIXED | CBS_HASSTRINGS : 0));
				if (info_.list != GameList::None)
				{
					SendMessageW(control_, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), Scale(ROW - 7)); // the border comes on top of that
					SendMessageW(control_, CB_SETITEMHEIGHT, 0, Scale(17));
					panel.OnDraw(control_, [this](const DRAWITEMSTRUCT& item) { DrawRow(item); });
				}
				panel.OnCommand(control_, [this](UINT event) {
					if (event == CBN_DROPDOWN)
						FillList();
				});
				if (GetSnapshot().GetList(info_.list).size() > LONG_LIST)
					AddSearchButton();
		}
	}

	/** @brief Checks whether the field offers a list to choose from. */
	bool Field::HasDropDown() const
	{
		if (info_.kind != FieldInfo::Kind::Text && info_.kind != FieldInfo::Kind::Number)
			return false;
		// There are too many texts, so they can only be searched
		return info_.isPlayer || !info_.choices.empty() || (info_.list != GameList::None && info_.list != GameList::Texts);
	}

	/** @brief Adds the button that opens a window to search in the list of the game. */
	void Field::AddSearchButton()
	{
		const bool isList = info_.kind == FieldInfo::Kind::Lines;
		search_ = panel_.AddButton(isList ? L"Add" : L"...", [this, isList] {
			const auto nickname = PickFromList(panel_.Handle(), info_.list);
			if (!nickname)
				return;
			auto lines = isList ? GetValue() : L"";
			if (!lines.empty())
				lines += LINE_END;
			SetValue(lines + *nickname);
			SendMessageW(control_, WM_VSCROLL, SB_BOTTOM, 0);
		});
	}

	/** @brief Opens the window of Windows to choose a color. */
	void Field::ChooseColor() const
	{
		static COLORREF ownColors[16] {};
		const auto swap = [](DWORD color) {
			return RGB(GetBValue(color), GetGValue(color), GetRValue(color));
		};

		CHOOSECOLORW dialog {sizeof(dialog)};
		dialog.hwndOwner = GetAncestor(panel_.Handle(), GA_ROOT);
		dialog.Flags = CC_RGBINIT | CC_FULLOPEN;
		dialog.rgbResult = swap(wcstoul(GetText(control_).c_str() + 1, nullptr, 16));
		dialog.lpCustColors = ownColors;
		if (ChooseColorW(&dialog))
			SetText(control_, std::format(L"#{:06X}", swap(dialog.rgbResult)));
	}

	/** @brief Opens the window of Windows to choose where a file is saved. */
	void Field::ChooseFile() const
	{
		namespace fs = std::filesystem;
		using Microsoft::WRL::ComPtr;

		std::error_code error;
		const auto server = fs::current_path(error);
		const fs::path current = server / Trim(GetText(control_)); // only the second one if it is a complete path
		auto folder = current.parent_path();
		while (!fs::is_directory(folder, error) && folder.has_relative_path())
			folder = folder.parent_path();

		// The older window of Windows changes the current folder while someone browses, and the server finds its files through that folder
		/** @brief Windows needs this as long as the window to browse is open. */
		const struct Com
		{
			HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
			~Com()
			{
				if (SUCCEEDED(result))
					CoUninitialize();
			}
		} com;
		ComPtr<IFileSaveDialog> dialog;
		if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
			return;

		if (const auto extension = current.extension().wstring(); extension.size() > 1)
		{
			const auto pattern = L"*" + extension;
			const COMDLG_FILTERSPEC types[] = {{pattern.c_str(), pattern.c_str()}, {L"*.*", L"*.*"}};
			dialog->SetFileTypes(std::size(types), types);
			dialog->SetDefaultExtension(extension.c_str() + 1);
		}
		ComPtr<IShellItem> item;
		if (SUCCEEDED(SHCreateItemFromParsingName(folder.c_str(), nullptr, IID_PPV_ARGS(&item))))
			dialog->SetFolder(item.Get());
		dialog->SetFileName(current.filename().c_str());
		dialog->SetTitle(L"Choose the file");
		FILEOPENDIALOGOPTIONS options {};
		dialog->GetOptions(&options);
		dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
		if (FAILED(dialog->Show(GetAncestor(panel_.Handle(), GA_ROOT))) || FAILED(dialog->GetResult(&item)))
			return;
		wchar_t* path = nullptr;
		if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)))
			return;
		const fs::path chosen = path;
		CoTaskMemFree(path);

		// What is in the folder of the server is still right if someone moves the server
		const auto relative = chosen.lexically_relative(server);
		SetText(control_, relative.empty() || *relative.begin() == L".." ? chosen.wstring() : relative.generic_wstring());
	}

	/** @brief Removes the controls of the field. */
	Field::~Field()
	{
		panel_.Remove(label_);
		panel_.Remove(control_);
		if (search_)
			panel_.Remove(search_);
	}

	/** @brief Fills the list to choose from. */
	void Field::FillList()
	{
		const auto text = GetText(control_);
		SendMessageW(control_, WM_SETREDRAW, FALSE, 0);
		SendMessageW(control_, CB_RESETCONTENT, 0, 0);
		if (info_.list != GameList::None)
			FillGameList();
		else
		{
			auto items = info_.choices;
			if (info_.isPlayer)
			{
				for (const auto& player : GetSnapshot().players)
					items.push_back(player.name);
				std::ranges::sort(items, [](const auto& left, const auto& right) { return _wcsicmp(left.c_str(), right.c_str()) < 0; });
			}

			size_t length = 0;
			for (const auto& item : items)
			{
				SendMessageW(control_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
				length = std::max(length, item.size());
			}
			SendMessageW(control_, CB_SETDROPPEDWIDTH, std::min(static_cast<int>(length) * Scale(7), Scale(500)), 0);
		}
		SendMessageW(control_, WM_SETREDRAW, TRUE, 0);
		SetWindowTextW(control_, text.c_str());
	}

	/** @brief Fills the list to choose from with things of the game. */
	void Field::FillGameList()
	{
		rows_.clear();
		for (const auto& choice : info_.choices)
			rows_.push_back({choice, {L"", choice}});
		for (const auto& item : GetSnapshot().GetList(info_.list))
		{
			const auto nickname = ToWide(item.nickname);
			rows_.push_back({AddName(info_.list, nickname), {item.name, nickname}});
		}
		std::ranges::sort(rows_, [](const Row& left, const Row& right) {
			if (left.cells[0].empty() != right.cells[0].empty())
				return right.cells[0].empty(); // what has no name is at the end
			return _wcsicmp(left.key.c_str(), right.key.c_str()) < 0;
		});

		HDC context = GetDC(control_);
		HGDIOBJ oldFont = SelectObject(context, GetFont());
		const auto getWidth = [context](const std::wstring& text) {
			SIZE size {};
			GetTextExtentPoint32W(context, text.c_str(), static_cast<int>(text.size()), &size);
			return static_cast<int>(size.cx);
		};
		nameWidth_ = 0;
		int nicknameWidth = 0;
		for (const auto& row : rows_)
		{
			SendMessageW(control_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(row.key.c_str()));
			nameWidth_ = std::max(nameWidth_, getWidth(row.cells[0]));
			nicknameWidth = std::max(nicknameWidth, getWidth(row.cells[1]));
		}
		SelectObject(context, oldFont);
		ReleaseDC(control_, context);

		nameWidth_ = std::min(nameWidth_, Scale(300));
		const int gaps = 2 * Scale(GAP / 2) + (nameWidth_ ? Scale(2 * GAP) : 0);
		SendMessageW(control_, CB_SETDROPPEDWIDTH, nameWidth_ + std::min(nicknameWidth, Scale(300)) + gaps + GetSystemMetrics(SM_CXVSCROLL), 0);
	}

	/** @brief Draws a thing of the game in the list to choose from. */
	void Field::DrawRow(const DRAWITEMSTRUCT& item) const
	{
		const bool isSelected = item.itemState & ODS_SELECTED;
		FillRect(item.hDC, &item.rcItem, GetSysColorBrush(isSelected ? COLOR_HIGHLIGHT : COLOR_WINDOW));
		if (item.itemID >= rows_.size())
			return;

		const auto draw = [&item, isSelected](const std::wstring& text, int left, int right, int color) {
			RECT area {left, item.rcItem.top, right, item.rcItem.bottom};
			SetTextColor(item.hDC, GetSysColor(isSelected ? COLOR_HIGHLIGHTTEXT : color));
			DrawTextW(item.hDC, text.c_str(), static_cast<int>(text.size()), &area, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
		};
		const auto& cells = rows_[item.itemID].cells;
		const int left = item.rcItem.left + Scale(GAP / 2);
		const int second = nameWidth_ ? left + nameWidth_ + Scale(2 * GAP) : left;
		SetBkMode(item.hDC, TRANSPARENT);
		draw(cells[0], left, left + nameWidth_, COLOR_WINDOWTEXT);
		draw(cells[1], second, item.rcItem.right, nameWidth_ ? COLOR_GRAYTEXT : COLOR_WINDOWTEXT);
	}

	/** @brief Finds the width that fits to what is entered. */
	int Field::GetWidth() const
	{
		const bool isNumber = info_.kind == FieldInfo::Kind::Number && info_.list == GameList::None;
		if (info_.kind == FieldInfo::Kind::Switch || isNumber || info_.kind == FieldInfo::Kind::Color)
			return 130;
		if (info_.kind == FieldInfo::Kind::Lines)
			return 700;
		if (info_.kind == FieldInfo::Kind::File)
			return 640;
		if (info_.isOneWord && info_.list != GameList::None)
			return 300; // most names fit with their nickname
		return info_.isOneWord || info_.isPlayer || !info_.choices.empty() ? 220 : 420;
	}

	/** @brief Moves the controls of the field. */
	void Field::Move(int x, int y, int width, int labelWidth) const
	{
		const int label = Scale(HEIGHT - ROW);
		const bool isList = info_.kind == FieldInfo::Kind::Lines;
		const bool hasList = info_.kind == FieldInfo::Kind::Choice || HasDropDown();
		MoveWindow(label_, x, y, std::max(width, labelWidth), label, TRUE);
		const int gap = Scale(2);
		const int button = search_ ? Scale(isList ? 60 : 30) : 0;
		// The height of a control with a list includes the open list
		MoveWindow(control_, x, y + label, width - button, hasList ? Scale(ROW * 14) : Scale(GetHeight()) - label, TRUE);
		if (search_)
			MoveWindow(search_, x + width - button + gap, y + label, button - gap, Scale(ROW), TRUE);
	}

	/** @brief Reads what was entered. */
	std::wstring Field::GetValue() const
	{
		if (info_.kind == FieldInfo::Kind::Switch)
			return SendMessageW(control_, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"on" : L"off";

		const auto text = GetText(control_);
		if (info_.kind == FieldInfo::Kind::Lines)
			return info_.list == GameList::None ? text : ForEachLine(text, [this](const auto& line) { return RemoveName(info_.list, Trim(line)); });
		return info_.list == GameList::None ? Trim(text) : RemoveName(info_.list, Trim(text));
	}

	/** @brief Shows a value. */
	void Field::SetValue(const std::wstring& value) const
	{
		if (info_.kind == FieldInfo::Kind::Switch)
			SendMessageW(control_, BM_SETCHECK, value == L"on" ? BST_CHECKED : BST_UNCHECKED, 0);
		else if (info_.kind == FieldInfo::Kind::Choice)
			SendMessageW(control_, CB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(value.c_str()));
		else if (info_.kind == FieldInfo::Kind::Lines && info_.list != GameList::None)
			SetText(control_, ForEachLine(value, [this](const auto& line) { return AddName(info_.list, line); }));
		else
			SetText(control_, AddName(info_.list, value));
	}

	/** @brief Checks what was entered. */
	std::wstring Field::GetMistake() const
	{
		const auto value = GetValue();
		if (value.empty())
			return info_.isOptional ? L"" : std::format(L"{} is missing.", info_.name);

		if (info_.isOneWord && value.find(L' ') != std::wstring::npos)
			return std::format(L"{} can't have spaces.", info_.name);

		if (info_.kind == FieldInfo::Kind::Number)
		{
			wchar_t* end = nullptr;
			wcstod(value.c_str(), &end);
			if (*end)
				return std::format(L"{} has to be a number.", info_.name);
		}
		return L"";
	}
} // namespace Window
