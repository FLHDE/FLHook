#include "Window/ItemsEditor.hpp"
#include "Window/SettingValues.hpp"

namespace Window
{
	using Kind = SettingInfo::Kind;
	using nlohmann::json;

	constexpr UINT SELECTION_CHANGED = WM_APP + 101;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Rows
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Finds out which columns the table needs. */
	void ItemsEditor::DescribeRow()
	{
		const auto& item = info_->parts.front();
		row_ = SettingInfo();
		row_.kind = Kind::Group;
		if (IsMap())
		{
			SettingInfo name;
			name.name = info_->keyName.empty() ? GetListName(info_->list) : info_->keyName;
			name.list = info_->list;
			name.options = info_->options;
			name.source = info_->source;
			row_.parts.push_back(std::move(name));
		}
		if (item.kind == Kind::Group)
		{
			row_.parts.insert(row_.parts.end(), item.parts.begin(), item.parts.end());
			return;
		}
		row_.parts.push_back(item);
		if (item.name.empty())
			row_.parts.back().name = "Value";
	}

	/** @brief Finds the values of an item for its row in the table and for the form. */
	json ItemsEditor::ToRow(const Path& path) const
	{
		const auto& item = items_->at(path);
		json row = item;
		if (info_->parts.front().kind != Kind::Group)
			row = json::object({{row_.parts.back().name, item}});
		if (IsMap())
			row[GetKeyName()] = path.back();
		return row;
	}

	/** @brief Calculates the columns. */
	std::vector<Column> ItemsEditor::GetColumns(int width) const
	{
		constexpr int LETTER = 8;
		constexpr int SCROLL_BAR = 25;
		constexpr int WIDE = 100;
		constexpr int MOST = 250;

		std::vector<Column> columns;
		if (!IsMap())
			columns.emplace_back(L"#", 35);
		for (const auto& part : row_.parts)
		{
			const auto name = GetName(part);
			columns.emplace_back(name, std::max(GetColumnWidth(part), static_cast<int>(name.size() + 2) * LETTER));
		}

		int left = width - SCROLL_BAR;
		for (const auto& column : columns)
			left -= column.width;
		const auto isText = [](const Column& column) {
			return column.width > WIDE;
		};
		const auto texts = std::ranges::count_if(columns, isText);
		for (auto& column : columns)
		{
			if (left > 0 && isText(column))
				column.width += std::min(left / static_cast<int>(texts), MOST);
		}
		return columns;
	}

	/** @brief Fills the table with all items. */
	void ItemsEditor::ShowRows()
	{
		std::vector<Row> rows;
		const auto add = [this, &rows](const Path& path) {
			Row row {Utf8ToWString(path.to_string())};
			if (!IsMap())
				row.cells.push_back(std::to_wstring(std::stoul(path.back()) + 1));
			const auto values = ToRow(path);
			for (const auto& part : row_.parts)
				row.cells.push_back(GetSummary(part, values.at(part.name)));
			rows.push_back(std::move(row));
		};

		if (IsMap())
		{
			for (const auto& item : items_->items())
				add(Path() / item.key());
		}
		else
		{
			for (size_t i = 0; i < items_->size(); i++)
				add(Path() / i);
		}
		list_.SetRows(std::move(rows));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The chosen row
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Shows the form for the selected item. */
	void ItemsEditor::ShowSelected()
	{
		const auto* row = list_.GetSelected();
		shown_ = row ? row->key : L"";
		const Path path(WStringToUtf8(shown_));
		if (row)
			form_.ShowGroup(key_ + path.to_string(), row_, ToRow(path), [this](const std::string& part) { Open(part); });
		else
			form_.Clear();

		const bool canMove = row && !IsMap();
		const auto index = canMove ? std::stoul(path.back()) : 0;
		EnableWindow(copy_, row != nullptr);
		EnableWindow(remove_, row != nullptr);
		EnableWindow(up_, canMove && index > 0);
		EnableWindow(down_, canMove && index + 1 < items_->size());
		SetText(empty_, items_->empty() ? L"There is nothing here yet. Click on Add." : L"Choose a row to see its settings.");
		ShowWindow(empty_, row ? SW_HIDE : SW_SHOW);
		ShowWindow(form_.Handle(), row ? SW_SHOW : SW_HIDE);

		RECT area {};
		GetClientRect(Handle(), &area);
		OnSize(area.right, area.bottom);
	}

	/** @brief Selects an item, and shows its form. */
	void ItemsEditor::Select(const Path& path)
	{
		list_.Select(Utf8ToWString(path.to_string()));
		ShowSelected();
	}

	/** @brief Takes over what was entered. */
	std::wstring ItemsEditor::Take()
	{
		if (!items_ || shown_.empty())
			return L"";

		Path path(WStringToUtf8(shown_));
		auto row = ToRow(path);
		if (auto mistake = form_.Take(row); !mistake.empty())
			return mistake;

		if (IsMap())
		{
			const auto name = row.at(GetKeyName()).get<std::string>();
			row.erase(GetKeyName());
			if (name.empty())
				return std::format(L"{} is missing. Enter it, or remove this row.", GetReadableName(GetKeyName()));
			if (name != path.back() && items_->contains(name))
				return std::format(L"There already is a row for {}.", Utf8ToWString(name));
			items_->erase(path.back());
			path = Path() / name;
		}
		(*items_)[path] = info_->parts.front().kind == Kind::Group ? row : row.at(row_.parts.back().name);

		// A row with a new name can only be selected when it is in the table
		const auto* selected = list_.GetSelected();
		const bool isSelected = selected && selected->key == shown_;
		shown_ = Utf8ToWString(path.to_string());
		ShowRows();
		if (isSelected)
			list_.Select(shown_);
		return L"";
	}

	/** @brief Takes over what was entered, and reports what is wrong with it. */
	bool ItemsEditor::TakeAndReport()
	{
		const auto mistake = Take();
		report_(mistake);
		return mistake.empty();
	}

	/** @brief Called when another row is selected. */
	void ItemsEditor::ChangeSelection()
	{
		const auto* row = list_.GetSelected();
		if (!items_ || (row ? row->key : L"") == shown_)
			return;
		if (!TakeAndReport())
		{
			list_.Select(shown_);
			return;
		}
		ShowSelected();
		onChange_();
	}

	/** @brief Opens a part of the item that has a place of its own in the tree. */
	void ItemsEditor::Open(const std::string& part)
	{
		if (!TakeAndReport())
			return;
		const Path path(WStringToUtf8(shown_));
		onChange_();
		open_((info_->parts.front().kind == Kind::Group ? path / part : path).to_string());
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The buttons
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Adds an item. */
	void ItemsEditor::AddItem(bool isCopy)
	{
		if (!items_ || !TakeAndReport())
			return;

		const Path source(WStringToUtf8(shown_));
		auto item = isCopy ? items_->at(source) : info_->parts.front().initial;
		Path path;
		if (IsMap())
		{
			// The name is entered in the form. Until then it is empty, except for a copy that can have a similar one.
			auto name = isCopy && info_->list == GameList::None ? source.back() + " 2" : "";
			if (items_->contains(name))
				name.clear();
			path /= name;
			(*items_)[name] = std::move(item);
		}
		else
		{
			items_->push_back(std::move(item));
			path /= items_->size() - 1;
		}
		ShowRows();
		Select(path);
		SetFocus(GetNextDlgTabItem(form_.Handle(), nullptr, FALSE));
		onChange_();
	}

	/** @brief Removes the selected item. */
	void ItemsEditor::RemoveItem()
	{
		if (shown_.empty())
			return;

		const Path path(WStringToUtf8(shown_));
		shown_.clear();
		if (IsMap())
		{
			items_->erase(path.back());
			ShowRows();
		}
		else
		{
			const size_t index = std::stoul(path.back());
			items_->erase(index);
			ShowRows();
			if (!items_->empty())
				list_.Select(Utf8ToWString((Path() / std::min(index, items_->size() - 1)).to_string()));
		}
		ShowSelected();
		report_(L"");
		onChange_();
	}

	/** @brief Moves the selected item up or down. */
	void ItemsEditor::MoveItem(int by)
	{
		if (IsMap() || shown_.empty() || !TakeAndReport())
			return;
		const size_t index = std::stoul(Path(WStringToUtf8(shown_)).back());
		const size_t other = index + by;
		if (other >= items_->size())
			return;
		std::swap(items_->at(index), items_->at(other));
		ShowRows();
		Select(Path() / other);
		onChange_();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The panel
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Creates the controls of the panel. */
	void ItemsEditor::OnCreate()
	{
		list_.Create(*this, {});
		// The control still works on the click when it reports it, so the rows can't be changed at that time
		list_.OnSelect([this] { PostMessageW(Handle(), SELECTION_CHANGED, 0, 0); });
		add_ = AddButton(L"Add", [this] { AddItem(false); });
		copy_ = AddButton(L"Copy", [this] { AddItem(true); });
		remove_ = AddButton(L"Remove", [this] { RemoveItem(); });
		up_ = AddButton(L"Move up", [this] { MoveItem(-1); });
		down_ = AddButton(L"Move down", [this] { MoveItem(1); });
		form_.Create(Handle(), L"", WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL);
		empty_ = AddLabel(L"");
	}

	/** @brief Handles any other message of Windows. */
	std::optional<LRESULT> ItemsEditor::OnMessage(UINT message, WPARAM /*wParam*/, LPARAM /*lParam*/)
	{
		if (message != SELECTION_CHANGED)
			return std::nullopt;
		ChangeSelection();
		return 0;
	}

	/** @brief Moves the controls when the size of the panel has changed. */
	void ItemsEditor::OnSize(int width, int height)
	{
		const int gap = Scale(GAP);
		const int row = Scale(ROW);
		const int button = Scale(90);

		if (info_ && !hasColumns_ && width > 0)
		{
			list_.SetColumns(GetColumns(MulDiv(width, 100, Scale(100))));
			hasColumns_ = true;
		}

		// The table gets what the form does not need, but at least two fifths
		const int available = std::max(height - row - 2 * gap, 0);
		int form = available * 3 / 5;
		MoveWindow(form_.Handle(), 0, height - form, width, form, FALSE);
		form = shown_.empty() ? row : std::min(form_.GetContentHeight(), form);
		const int table = available - form;
		MoveWindow(form_.Handle(), 0, height - form, width, form, TRUE);
		MoveWindow(empty_, 0, height - form, width, row, TRUE);
		MoveWindow(list_.Handle(), 0, 0, width, table, TRUE);
		int x = 0;
		for (HWND control : {add_, copy_, remove_, up_, down_})
		{
			MoveWindow(control, x, table + gap, button, row, TRUE);
			x += button + gap;
		}
		ShowWindow(up_, IsMap() ? SW_HIDE : SW_SHOW);
		ShowWindow(down_, IsMap() ? SW_HIDE : SW_SHOW);
		InvalidateRect(Handle(), nullptr, TRUE);
	}

	/** @brief Shows a setting that is a list or a map. */
	void ItemsEditor::ShowItems(const std::string& key, const SettingInfo& info, json& items)
	{
		const bool isOther = key_ != key;
		key_ = key;
		info_ = &info;
		items_ = &items;
		DescribeRow();
		if (isOther)
		{
			list_.SetRows({});
			hasColumns_ = false;
		}
		ShowRows();
		if (!list_.GetSelected())
			list_.SelectFirst();
		ShowSelected();
	}

	/** @brief Removes what is shown. */
	void ItemsEditor::Clear()
	{
		form_.Clear();
		shown_.clear();
		info_ = nullptr;
		items_ = nullptr;
	}
} // namespace Window
