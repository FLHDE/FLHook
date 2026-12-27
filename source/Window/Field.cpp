#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"

#include <commdlg.h>
#include <shobjidl.h>
#include <wrl/client.h>

namespace Window
{
	// Things of the game are shown as "li01 - New York". What is before this is the value.
	constexpr auto NAME_SEPARATOR = L" - ";

	constexpr size_t LONG_LIST = 60;
	constexpr auto LINE_END = L"\r\n";

	/**
	 * @brief Finds something in a list of the game.
	 * @param list The list.
	 * @param nickname The nickname.
	 * @return The entry, or null if there is none.
	 */
	static const GameListItem* FindItem(GameList list, const std::wstring& nickname)
	{
		const auto name = wstos(nickname);
		const auto& items = GetSnapshot().GetList(list);
		const auto item = std::ranges::lower_bound(
		    items, name, [](const auto& left, const auto& right) { return _stricmp(left.c_str(), right.c_str()) < 0; }, &GameListItem::nickname);
		return item == items.end() || _stricmp(item->nickname.c_str(), name.c_str()) != 0 ? nullptr : &*item;
	}

	std::wstring AddName(GameList list, const std::wstring& nickname)
	{
		const auto* item = FindItem(list, nickname);
		return !item || item->name.empty() ? nickname : nickname + NAME_SEPARATOR + item->name;
	}

	bool IsKnown(GameList list, const std::wstring& nickname)
	{
		return nickname.empty() || GetSnapshot().GetList(list).empty() || FindItem(list, nickname);
	}

	/**
	 * @brief Removes the name that AddName has added.
	 * @param text The text of the field.
	 * @return The nickname.
	 */
	static std::wstring RemoveName(const std::wstring& text)
	{
		// Nicknames don't have spaces, but names can have the separator too
		const auto end = text.find(NAME_SEPARATOR);
		return end != std::wstring::npos && text.find(L' ') == end ? text.substr(0, end) : text;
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
			result += (start ? LINE_END : L"") + function(text.substr(start, end - start));
			start = end + wcslen(LINE_END);
		}
		return result;
	}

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
				control_ = panel.Add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL);
				panel.OnCommand(control_, [this](UINT event) {
					if (event == CBN_DROPDOWN)
						FillList();
				});
				if (GetSnapshot().GetList(info_.list).size() > LONG_LIST)
					AddSearchButton();
		}
	}

	bool Field::HasDropDown() const
	{
		if (info_.kind != FieldInfo::Kind::Text && info_.kind != FieldInfo::Kind::Number)
			return false;
		// There are too many texts, so they can only be searched
		return info_.isPlayer || !info_.choices.empty() || (info_.list != GameList::None && info_.list != GameList::Texts);
	}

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

	Field::~Field()
	{
		panel_.Remove(label_);
		panel_.Remove(control_);
		if (search_)
			panel_.Remove(search_);
	}

	void Field::FillList() const
	{
		auto items = info_.choices;
		if (info_.isPlayer)
		{
			for (const auto& player : GetSnapshot().players)
				items.push_back(player.name);
		}
		else
		{
			for (const auto& item : GetSnapshot().GetList(info_.list))
				items.push_back(item.name.empty() ? stows(item.nickname) : stows(item.nickname) + NAME_SEPARATOR + item.name);
		}
		std::ranges::sort(items);

		const auto text = GetText(control_);
		SendMessageW(control_, WM_SETREDRAW, FALSE, 0);
		SendMessageW(control_, CB_RESETCONTENT, 0, 0);
		int width = 0;
		for (const auto& item : items)
		{
			SendMessageW(control_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
			width = std::max(width, static_cast<int>(item.size()));
		}
		SendMessageW(control_, WM_SETREDRAW, TRUE, 0);
		SendMessageW(control_, CB_SETDROPPEDWIDTH, std::min(width * Scale(7), Scale(500)), 0);
		SetWindowTextW(control_, text.c_str());
	}

	int Field::GetWidth() const
	{
		const bool isNumber = info_.kind == FieldInfo::Kind::Number && info_.list == GameList::None;
		if (info_.kind == FieldInfo::Kind::Switch || isNumber || info_.kind == FieldInfo::Kind::Color)
			return 130;
		if (info_.kind == FieldInfo::Kind::Lines)
			return 700;
		if (info_.kind == FieldInfo::Kind::File)
			return 640;
		return info_.isOneWord || info_.isPlayer || !info_.choices.empty() ? 220 : 420;
	}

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

	std::wstring Field::GetValue() const
	{
		if (info_.kind == FieldInfo::Kind::Switch)
			return SendMessageW(control_, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"on" : L"off";

		const auto text = GetText(control_);
		if (info_.kind == FieldInfo::Kind::Lines)
			return info_.list == GameList::None ? text : ForEachLine(text, [](const auto& line) { return RemoveName(Trim(line)); });
		return info_.list == GameList::None ? Trim(text) : RemoveName(Trim(text));
	}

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
