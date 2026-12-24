#include "Window/Field.hpp"
#include "Window/Pages.hpp"
#include "Window/Picker.hpp"

namespace Window
{
	// Things of the game are shown as "li01 - New York". What is before this is the value.
	constexpr auto NAME_SEPARATOR = L" - ";

	constexpr size_t LONG_LIST = 60;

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
			default:
				if (!info_.isCharacter && info_.list == GameList::None)
				{
					control_ = panel.AddTextField();
					break;
				}

				// The list is long, so it is only filled if someone opens it
				control_ = panel.Add(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL);
				panel.OnCommand(control_, [this](UINT event) {
					if (event == CBN_DROPDOWN)
						FillList();
				});
				if (GetSnapshot().GetList(info_.list).size() > LONG_LIST)
				{
					search_ = panel.AddButton(L"...", [this] {
						if (const auto nickname = PickFromList(panel_.Handle(), info_.list))
							SetText(control_, *nickname);
					});
				}
		}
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
		std::vector<std::wstring> items;
		if (info_.isCharacter)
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
		if (info_.kind == FieldInfo::Kind::Switch || info_.kind == FieldInfo::Kind::Number)
			return 100;
		return info_.isOneWord || info_.isCharacter || info_.kind == FieldInfo::Kind::Choice ? 220 : 420;
	}

	void Field::Move(int x, int y, int width) const
	{
		const int label = Scale(HEIGHT - ROW);
		const bool hasList = info_.kind == FieldInfo::Kind::Choice || info_.isCharacter || info_.list != GameList::None;
		MoveWindow(label_, x, y, width, label, TRUE);
		const int search = search_ ? Scale(30) : 0;
		// The height of a control with a list includes the open list
		MoveWindow(control_, x, y + label, width - search, Scale(hasList ? ROW * 14 : ROW), TRUE);
		if (search_)
			MoveWindow(search_, x + width - search + Scale(2), y + label, search - Scale(2), Scale(ROW), TRUE);
	}

	std::wstring Field::GetValue() const
	{
		if (info_.kind == FieldInfo::Kind::Switch)
			return SendMessageW(control_, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"on" : L"off";

		auto value = Trim(GetText(control_));
		if (info_.list != GameList::None)
		{
			// Only if it was chosen from the list, because names can have the separator too
			if (const auto end = value.find(NAME_SEPARATOR); end != std::wstring::npos && value.find(L' ') == end)
				value.resize(end);
		}
		return value;
	}

	void Field::SetValue(const std::wstring& value) const
	{
		if (info_.kind == FieldInfo::Kind::Switch)
			SendMessageW(control_, BM_SETCHECK, value == L"on" ? BST_CHECKED : BST_UNCHECKED, 0);
		else if (info_.kind == FieldInfo::Kind::Choice)
			SendMessageW(control_, CB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(value.c_str()));
		else
			SetText(control_, value);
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
