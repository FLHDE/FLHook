#include "Window/SettingsForm.hpp"
#include "Window/SettingValues.hpp"

namespace Window
{
	using nlohmann::json;

	constexpr int HELP_WIDTH = 700;
	constexpr int COLUMN_WIDTH = 330;

	/** @brief Handles any other message of Windows. */
	std::optional<LRESULT> SettingsForm::OnMessage(UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
			case WM_VSCROLL: {
				SCROLLINFO info {sizeof(info), SIF_ALL};
				GetScrollInfo(Handle(), SB_VERT, &info);
				const auto page = static_cast<int>(info.nPage);
				switch (LOWORD(wParam))
				{
					case SB_LINEUP:
						ScrollTo(scroll_ - Scale(ROW));
						break;
					case SB_LINEDOWN:
						ScrollTo(scroll_ + Scale(ROW));
						break;
					case SB_PAGEUP:
						ScrollTo(scroll_ - page);
						break;
					case SB_PAGEDOWN:
						ScrollTo(scroll_ + page);
						break;
					case SB_THUMBTRACK:
					case SB_THUMBPOSITION:
						ScrollTo(info.nTrackPos);
						break;
					default:;
				}
				return 0;
			}
			case WM_MOUSEWHEEL:
				ScrollTo(scroll_ - GET_WHEEL_DELTA_WPARAM(wParam) * Scale(3 * ROW) / WHEEL_DELTA);
				return 0;
			case SHOW_CONTROL: {
				RECT area {};
				GetWindowRect(reinterpret_cast<HWND>(lParam), &area);
				MapWindowPoints(nullptr, Handle(), reinterpret_cast<POINT*>(&area), 2);
				if (area.top < Scale(ROW))
					ScrollTo(scroll_ + area.top - Scale(ROW));
				else if (area.bottom > GetVisibleHeight())
					ScrollTo(scroll_ + area.bottom - GetVisibleHeight() + Scale(ROW));
				return 0;
			}
			case WM_CTLCOLORSTATIC: {
				const auto isHelp = std::ranges::find(entries_, reinterpret_cast<HWND>(lParam), &Entry::help) != entries_.end();
				if (!isHelp)
					return std::nullopt;
				auto* context = reinterpret_cast<HDC>(wParam);
				SetTextColor(context, GetSysColor(COLOR_GRAYTEXT));
				SetBkMode(context, TRANSPARENT);
				return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
			}
			default:
				return std::nullopt;
		}
	}

	/** @brief Finds how much of the form can be seen. */
	int SettingsForm::GetVisibleHeight() const
	{
		RECT area {};
		GetClientRect(Handle(), &area);
		return area.bottom;
	}

	/** @brief Scrolls the form. */
	void SettingsForm::ScrollTo(int position)
	{
		position = std::clamp(position, 0, std::max(height_ - GetVisibleHeight(), 0));
		if (position == scroll_)
			return;
		ScrollWindowEx(Handle(), 0, scroll_ - position, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
		scroll_ = position;
		ShowScrollBar();
	}

	/** @brief Updates the scroll bar. */
	void SettingsForm::ShowScrollBar() const
	{
		// Without SIF_DISABLENOSCROLL it would disappear, which changes the width and with it the height
		const SCROLLINFO info {sizeof(info), SIF_ALL | SIF_DISABLENOSCROLL, 0, std::max(height_ - 1, 0), static_cast<UINT>(GetVisibleHeight()), scroll_, 0};
		SetScrollInfo(Handle(), SB_VERT, &info, TRUE);
	}

	/** @brief Moves everything of one setting. */
	int SettingsForm::Place(const Entry& entry, int x, int y, int width)
	{
		const int top = y;
		if (entry.title)
		{
			MoveWindow(entry.title, x, y, width, Scale(18), TRUE);
			y += Scale(18);
		}
		if (entry.editor)
			y += entry.editor->Move(x, y, width);
		if (entry.help)
		{
			const int helpWidth = std::min(Scale(HELP_WIDTH), width);
			const int helpHeight = GetTextHeight(entry.help, helpWidth);
			MoveWindow(entry.help, x, y + Scale(3), helpWidth, helpHeight, TRUE);
			y += helpHeight + Scale(3);
		}
		if (entry.open)
		{
			MoveWindow(entry.open, x, y + Scale(3), Scale(100), Scale(ROW), TRUE);
			y += Scale(ROW + 3);
		}
		return y - top;
	}

	/** @brief Moves the controls when the size of the panel has changed. */
	void SettingsForm::OnSize(int width, int /*height*/)
	{
		using Kind = SettingInfo::Kind;

		const int gap = Scale(GAP);
		const int columns = hasColumns_ ? std::max(width / Scale(COLUMN_WIDTH), 1) : 1;
		const int columnWidth = width / columns;
		int x = 0;
		int y = -scroll_;
		int highest = 0;
		const auto startLine = [&] {
			y += highest ? highest + 2 * gap : 0;
			x = 0;
			highest = 0;
		};
		for (const auto& entry : entries_)
		{
			const auto kind = entry.info->kind;
			const bool isWide = kind == Kind::Group || kind == Kind::List;
			const bool isNarrow = hasColumns_ && !entry.help && (kind == Kind::Switch || kind == Kind::Number || kind == Kind::Decimal);
			int entryWidth = columnWidth;
			if (isWide)
				entryWidth = width;
			else if (isNarrow)
				entryWidth /= 2;
			if (x + entryWidth > width)
				startLine();
			highest = std::max(highest, Place(entry, x, y, entryWidth - gap));
			x += entryWidth;
		}
		startLine();
		height_ = y + scroll_;

		if (const int maximum = std::max(height_ - GetVisibleHeight(), 0); scroll_ > maximum)
		{
			scroll_ = maximum;
			OnSize(width, 0);
			return;
		}
		ShowScrollBar();
		InvalidateRect(Handle(), nullptr, TRUE);
	}

	/** @brief Shows a group of settings. */
	void SettingsForm::ShowGroup(const std::string& key, const SettingInfo& group, const json& values, const std::function<void(const std::string&)>& open)
	{
		SendMessageW(Handle(), WM_SETREDRAW, FALSE, 0);
		Clear();
		for (const auto& part : group.parts)
		{
			Entry entry {&part};
			if (IsSimple(part))
			{
				entry.editor = std::make_unique<ValueEditor>(*this, part, GetName(part));
				entry.editor->Show(values.at(part.name));
			}
			if (!entry.editor || entry.editor->IsGroup())
				entry.title = AddTitle(entry.editor ? GetName(part) : std::format(L"{} ({})", GetName(part), values.at(part.name).size()));
			if (const auto help = GetHelp(part, values.at(part.name)); !help.empty())
				entry.help = AddLabel(help);
			if (!entry.editor)
				entry.open = AddButton(L"Open", [open, name = part.name] { open(name); });
			entries_.push_back(std::move(entry));
		}

		if (key != key_)
			scroll_ = 0;
		key_ = key;
		RECT area {};
		GetClientRect(Handle(), &area);
		OnSize(area.right, area.bottom);
		SendMessageW(Handle(), WM_SETREDRAW, TRUE, 0);
		RedrawWindow(Handle(), nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
	}

	/** @brief Removes all settings. */
	void SettingsForm::Clear()
	{
		for (const auto& entry : entries_)
		{
			for (HWND control : {entry.title, entry.help, entry.open})
			{
				if (control)
					Remove(control);
			}
		}
		entries_.clear();
	}

	/** @brief Takes over what was changed. */
	std::wstring SettingsForm::Take(json& values)
	{
		for (auto& entry : entries_)
		{
			if (!entry.editor)
				continue;
			if (auto mistake = entry.editor->Take(values.at(entry.info->name), true); !mistake.empty())
				return mistake;
		}
		return L"";
	}
} // namespace Window
