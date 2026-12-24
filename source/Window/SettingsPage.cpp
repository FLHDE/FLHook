#include "Admin/AdminConsole.hpp"
#include "Window/Pages.hpp"
#include "Window/SettingValues.hpp"

#include <set>

namespace Window
{
	using Kind = SettingInfo::Kind;
	using nlohmann::json;

	constexpr int FIELD_WIDTH = 460;
	constexpr int HELP_WIDTH = 700;

	//! The settings of a group, one below the other, each with its explanation
	class SettingsForm final : public Panel
	{
		struct Entry
		{
			const SettingInfo* info = nullptr;
			std::unique_ptr<Field> field; // nothing if it has its own place in the tree
			std::wstring shown;           // to see whether it was changed
			HWND title = nullptr;
			HWND help = nullptr;
			HWND open = nullptr;
		};

		std::vector<Entry> entries_;
		std::string key_; // which group this is
		int scroll_ = 0;
		int height_ = 0; // of everything, also of what can't be seen

		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override
		{
			switch (message)
			{
				case WM_VSCROLL: {
					SCROLLINFO info {sizeof(info), SIF_ALL};
					GetScrollInfo(Handle(), SB_VERT, &info);
					const int page = static_cast<int>(info.nPage);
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

		int GetVisibleHeight() const
		{
			RECT area {};
			GetClientRect(Handle(), &area);
			return area.bottom;
		}

		void ScrollTo(int position)
		{
			position = std::clamp(position, 0, std::max(height_ - GetVisibleHeight(), 0));
			if (position == scroll_)
				return;
			ScrollWindowEx(Handle(), 0, scroll_ - position, nullptr, nullptr, nullptr, nullptr, SW_SCROLLCHILDREN | SW_INVALIDATE | SW_ERASE);
			scroll_ = position;
			ShowScrollBar();
		}

		void ShowScrollBar() const
		{
			// Without SIF_DISABLENOSCROLL it would disappear, which changes the width and with it the height
			const SCROLLINFO info {sizeof(info), SIF_ALL | SIF_DISABLENOSCROLL, 0, std::max(height_ - 1, 0), static_cast<UINT>(GetVisibleHeight()), scroll_, 0};
			SetScrollInfo(Handle(), SB_VERT, &info, TRUE);
		}

		void OnSize(int width, int /*height*/) override
		{
			const int gap = Scale(GAP);
			int y = -scroll_;
			for (const auto& entry : entries_)
			{
				if (entry.field)
				{
					const int maximum = Scale(entry.field->GetInfo().kind == FieldInfo::Kind::Lines ? HELP_WIDTH : FIELD_WIDTH);
					entry.field->Move(0, y, std::min({Scale(entry.field->GetWidth()), maximum, width - gap}), width - gap);
					y += Scale(entry.field->GetHeight());
				}
				else
				{
					MoveWindow(entry.title, 0, y, Scale(FIELD_WIDTH), Scale(18), TRUE);
					y += Scale(18);
				}
				if (entry.help)
				{
					const int helpWidth = std::min(Scale(HELP_WIDTH), width - gap);
					const int helpHeight = GetTextHeight(entry.help, helpWidth);
					MoveWindow(entry.help, 0, y + Scale(3), helpWidth, helpHeight, TRUE);
					y += helpHeight + Scale(3);
				}
				if (entry.open)
				{
					MoveWindow(entry.open, 0, y + Scale(3), Scale(100), Scale(ROW), TRUE);
					y += Scale(ROW + 3);
				}
				y += 2 * gap;
			}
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

		//! Also tells if a nickname does not exist, because the game would not say anything about it.
		static std::wstring GetHelp(const SettingInfo& info, const json& value)
		{
			std::wstring unknown;
			const auto check = [&unknown](GameList list, const json& nickname) {
				if (nickname.is_string() && !IsKnown(list, Utf8ToWString(nickname.get<std::string>())))
					unknown += (unknown.empty() ? L"" : L", ") + Utf8ToWString(nickname.get<std::string>());
			};
			if (info.kind == Kind::List)
			{
				for (const auto& item : value)
					check(info.parts.front().list, item);
			}
			else
				check(info.list, value);

			const auto help = stows(info.help);
			return unknown.empty() ? help : std::format(L"{}\nNot found in the files of the game: {}", help, unknown);
		}

	  public:
		//! The function is called with the name of a part of the group that can't be shown here.
		void ShowGroup(const std::string& key, const SettingInfo& group, const json& values, const std::function<void(const std::string&)>& open)
		{
			SendMessageW(Handle(), WM_SETREDRAW, FALSE, 0);
			Clear();
			for (const auto& part : group.parts)
			{
				Entry entry {&part};
				if (IsSimple(part))
				{
					entry.field = std::make_unique<Field>(*this, ToField(part, GetReadableName(part.name)));
					entry.field->SetValue(ToText(part, values.at(part.name)));
					entry.shown = entry.field->GetValue();
				}
				else
				{
					entry.title = AddLabel(GetReadableName(part.name));
				}
				if (const auto help = GetHelp(part, values.at(part.name)); !help.empty())
					entry.help = AddLabel(help);
				if (!entry.field)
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

		void Clear()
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

		//! Takes over what was changed. Returns what is wrong if there is a mistake.
		std::wstring Save(json& values)
		{
			for (auto& entry : entries_)
			{
				if (!entry.field)
					continue;
				const auto text = entry.field->GetValue();
				if (text == entry.shown)
					continue;
				auto value = FromText(*entry.info, text);
				if (value.has_error())
					return std::format(L"{} {}", entry.field->GetInfo().name, value.error());
				values[entry.info->name] = std::move(value).value();
				entry.shown = text;
			}
			return L"";
		}
	};

	//! Shows what is in a map, or in a list of groups. Things can be added and removed here. Groups are changed in their own place in the tree.
	class ItemsEditor final : public Panel
	{
		std::string shownKey_; // which map or list this is
		const SettingInfo* info_ = nullptr;
		json* items_ = nullptr;
		std::function<void(const std::string&)> open_;
		std::function<void()> onChange_;

		List list_;
		std::unique_ptr<Field> key_;   // only for maps
		std::unique_ptr<Field> value_; // only for what is not a group
		HWND add_ = nullptr;
		HWND copy_ = nullptr;
		HWND change_ = nullptr;
		HWND remove_ = nullptr;
		HWND openButton_ = nullptr;
		HWND mistake_ = nullptr;

		bool IsMap() const { return info_ && info_->kind == Kind::Map; }
		bool HasGroups() const { return info_ && !IsSimple(info_->parts.front()); }

		std::string GetSelected() const
		{
			const auto* row = list_.GetSelected();
			return row ? WStringToUtf8(row->key) : "";
		}

		json* FindSelected() const
		{
			const auto key = GetSelected();
			if (key.empty() || !items_)
				return nullptr;
			return IsMap() ? &items_->at(key) : &items_->at(std::stoul(key) - 1);
		}

		void ShowSelected() const
		{
			const auto* item = FindSelected();
			EnableWindow(copy_, item != nullptr);
			EnableWindow(change_, item != nullptr);
			EnableWindow(remove_, item != nullptr);
			EnableWindow(openButton_, item != nullptr);
			SetText(mistake_, L"");
			if (!item)
				return;
			if (key_)
				key_->SetValue(Utf8ToWString(GetSelected()));
			if (value_)
				value_->SetValue(ToText(info_->parts.front(), *item));
		}

		void ShowRows()
		{
			const auto& part = info_->parts.front();
			std::vector<Row> rows;
			if (IsMap())
			{
				for (const auto& [key, item] : items_->items())
				{
					const auto name = Utf8ToWString(key);
					rows.push_back({name, {AddName(info_->list, name), GetSummary(part, item)}});
				}
			}
			else
			{
				for (size_t i = 0; i < items_->size(); i++)
				{
					const auto number = std::to_wstring(i + 1);
					rows.push_back({number, {number, GetSummary(part, items_->at(i))}});
				}
			}
			list_.SetRows(std::move(rows));
			ShowSelected();
		}

		//! The changed one is replaced if there is one.
		void Put(const json* original, const std::string& changed)
		{
			json item = original ? *original : info_->parts.front().initial;
			if (value_)
			{
				auto value = FromText(info_->parts.front(), value_->GetValue());
				if (value.has_error())
				{
					SetText(mistake_, L"The value " + value.error());
					return;
				}
				item = std::move(value).value();
			}

			std::string key;
			if (IsMap())
			{
				key = WStringToUtf8(key_->GetValue());
				if (key.empty())
				{
					SetText(mistake_, L"The name is missing.");
					return;
				}
				if (key != changed && items_->contains(key))
				{
					SetText(mistake_, L"There already is one with this name. Choose another name, or change that one.");
					return;
				}
				if (!changed.empty())
					items_->erase(changed);
				(*items_)[key] = std::move(item);
			}
			else
			{
				items_->push_back(std::move(item));
				key = std::to_string(items_->size());
			}

			ShowRows();
			list_.Select(Utf8ToWString(key));
			ShowSelected();
			onChange_();
		}

		void RemoveSelected()
		{
			const auto key = GetSelected();
			if (key.empty())
				return;
			if (IsMap())
				items_->erase(key);
			else
				items_->erase(std::stoul(key) - 1);
			ShowRows();
			onChange_();
		}

		void Open() const
		{
			const auto key = GetSelected();
			if (HasGroups() && !key.empty())
				open_(IsMap() ? key : std::to_string(std::stoul(key) - 1));
		}

		void OnCreate() override
		{
			list_.Create(*this, {{L"Name", 280}, {L"Settings", 420}});
			list_.OnSelect([this] { ShowSelected(); });
			list_.OnDoubleClick([this] { Open(); });
			add_ = AddButton(L"Add", [this] { Put(nullptr, ""); });
			copy_ = AddButton(L"Copy", [this] {
				if (const auto* item = FindSelected())
					Put(item, "");
			});
			change_ = AddButton(L"Change", [this] {
				if (const auto* item = FindSelected())
					Put(item, GetSelected());
			});
			remove_ = AddButton(L"Remove", [this] { RemoveSelected(); });
			openButton_ = AddButton(L"Open", [this] { Open(); });
			mistake_ = AddLabel(L"");
		}

		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int button = Scale(90);

			int fields = 0;
			for (const auto* field : {key_.get(), value_.get()})
				fields = std::max(fields, field ? Scale(field->GetHeight()) + gap : 0);

			const int mistake = height - Scale(18);
			const int buttons = mistake - row - gap / 2;
			const int top = buttons - fields;
			MoveWindow(list_.Handle(), 0, 0, width, top - gap, TRUE);
			const int half = (width - gap) / 2;
			if (key_)
				key_->Move(0, top, std::min(half, Scale(FIELD_WIDTH)));
			if (value_)
				value_->Move(key_ ? std::min(half, Scale(FIELD_WIDTH)) + gap : 0, top, std::min(half, Scale(FIELD_WIDTH)));

			int x = 0;
			for (HWND control : {add_, copy_, change_, remove_, openButton_})
			{
				const bool isShown = control == add_ || control == remove_ || (control == change_ ? IsMap() : HasGroups());
				ShowWindow(control, isShown ? SW_SHOW : SW_HIDE);
				if (!isShown)
					continue;
				MoveWindow(control, x, buttons, button, row, TRUE);
				x += button + gap;
			}
			MoveWindow(mistake_, 0, mistake, width, Scale(18), TRUE);
			InvalidateRect(Handle(), nullptr, TRUE);
		}

	  public:
		//! The function is called with the name or the index of what should be shown in the tree.
		void OnOpen(std::function<void(const std::string&)> handler) { open_ = std::move(handler); }
		void OnChange(std::function<void()> handler) { onChange_ = std::move(handler); }

		void ShowItems(const std::string& key, const SettingInfo& info, json& items)
		{
			const bool isOther = shownKey_ != key;
			shownKey_ = key;
			info_ = &info;
			items_ = &items;
			if (isOther)
			{
				key_.reset();
				value_.reset();
				list_.Select(L"");
				if (IsMap())
				{
					FieldInfo name {L"Name"};
					name.list = info.list;
					key_ = std::make_unique<Field>(*this, name);
				}
				if (!HasGroups())
					value_ = std::make_unique<Field>(*this, ToField(info.parts.front(), L"Value"));
			}
			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
			ShowRows();
		}

		//! Has to be called before what is shown is deleted.
		void Clear()
		{
			info_ = nullptr;
			items_ = nullptr;
		}
	};

	class SettingsPage final : public Page
	{
		struct Document
		{
			std::shared_ptr<const SettingsView> view;
			json saved;
			json edited;
			std::wstring problem; // if the file can't be read
		};

		struct Node
		{
			Document* document = nullptr;
			const SettingInfo* info = nullptr;
			json::json_pointer path;

			std::string GetKey() const { return document->view->file + path.to_string(); }
		};

		std::shared_ptr<const Catalog> catalog_;
		std::vector<std::unique_ptr<Document>> documents_;
		std::map<HTREEITEM, Node> nodes_;
		const Node* current_ = nullptr;
		bool isChanging_ = false;

		HWND tree_ = nullptr;
		HWND title_ = nullptr;
		HWND help_ = nullptr;
		SettingsForm form_;
		ItemsEditor items_;
		HWND save_ = nullptr;
		HWND undo_ = nullptr;
		HWND note_ = nullptr;

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// The tree
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////

		HTREEITEM AddItem(HTREEITEM parent, const std::wstring& text) const
		{
			TVINSERTSTRUCTW item {};
			item.hParent = parent;
			item.hInsertAfter = TVI_LAST;
			item.item.mask = TVIF_TEXT;
			item.item.pszText = const_cast<wchar_t*>(text.c_str());
			return reinterpret_cast<HTREEITEM>(SendMessageW(tree_, TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
		}

		void AddNode(HTREEITEM parent, const std::wstring& text, Node node)
		{
			HTREEITEM item = AddItem(parent, text);
			const auto& info = *node.info;
			auto* document = node.document;
			const auto path = node.path;
			nodes_[item] = std::move(node);
			if (!document->problem.empty())
				return;

			if (info.kind == Kind::Group)
			{
				for (const auto& part : info.parts)
				{
					if (!IsSimple(part))
						AddNode(item, GetReadableName(part.name), {document, &part, path / part.name});
				}
			}
			else if (!IsSimple(info.parts.front()))
			{
				const auto& part = info.parts.front();
				const auto& values = document->edited.at(path);
				if (info.kind == Kind::Map)
				{
					for (const auto& [key, value] : values.items())
						AddNode(item, Utf8ToWString(key), {document, &part, path / key});
				}
				else
				{
					for (size_t i = 0; i < values.size(); i++)
						AddNode(item, std::format(L"{}. {}", i + 1, GetSummary(part, values.at(i))).substr(0, 60), {document, &part, path / i});
				}
			}
		}

		static std::wstring GetTitle(const Document& document) { return stows(document.view->owner) + (document.saved == document.edited ? L"" : L" *"); }

		void SelectNode(const std::string& key)
		{
			const auto node = std::ranges::find_if(nodes_, [&key](const auto& entry) { return entry.second.GetKey() == key; });
			if (node != nodes_.end())
				SendMessageW(tree_, TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(node->first));
		}

		//! Fills the tree again, and leaves open and selected what was.
		void ShowTree()
		{
			std::set<std::string> open;
			for (const auto& [item, node] : nodes_)
			{
				if (SendMessageW(tree_, TVM_GETITEMSTATE, reinterpret_cast<WPARAM>(item), TVIS_EXPANDED) & TVIS_EXPANDED)
					open.insert(node.GetKey());
			}
			const auto selected = current_ ? current_->GetKey() : "";

			isChanging_ = true;
			SendMessageW(tree_, WM_SETREDRAW, FALSE, 0);
			SendMessageW(tree_, TVM_DELETEITEM, 0, reinterpret_cast<LPARAM>(TVI_ROOT));
			nodes_.clear();
			current_ = nullptr;
			for (const auto& document : documents_)
				AddNode(TVI_ROOT, GetTitle(*document), {document.get(), &document->view->info, json::json_pointer()});
			for (const auto& [item, node] : nodes_)
			{
				if (open.contains(node.GetKey()))
					SendMessageW(tree_, TVM_EXPAND, TVE_EXPAND, reinterpret_cast<LPARAM>(item));
			}
			SelectNode(selected);
			SendMessageW(tree_, WM_SETREDRAW, TRUE, 0);
			isChanging_ = false;
			ShowCurrent();
		}

		void ShowTitles() const
		{
			for (const auto& [item, node] : nodes_)
			{
				if (!node.path.empty())
					continue;
				auto title = GetTitle(*node.document);
				TVITEMW entry {TVIF_TEXT, item};
				entry.pszText = title.data();
				SendMessageW(tree_, TVM_SETITEMW, 0, reinterpret_cast<LPARAM>(&entry));
			}
		}

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// What is chosen in the tree
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////

		void ShowCurrent()
		{
			const auto node = nodes_.find(reinterpret_cast<HTREEITEM>(SendMessageW(tree_, TVM_GETNEXTITEM, TVGN_CARET, 0)));
			current_ = node == nodes_.end() ? nullptr : &node->second;

			const bool isReadable = current_ && current_->document->problem.empty();
			const bool isGroup = isReadable && current_->info->kind == Kind::Group;
			EnableWindow(save_, isReadable);
			EnableWindow(undo_, current_ != nullptr);
			form_.Clear();
			items_.Clear();
			ShowNote();
			if (!current_)
			{
				SetText(title_, L"");
				SetText(help_, L"Choose what you want to change. Only plugins that are switched on are listed here.");
			}
			else
			{
				const auto& view = *current_->document->view;
				std::wstring title = stows(view.owner);
				for (auto path = current_->path; !path.empty(); path = path.parent_pointer())
					title.insert(view.owner.size(), L" > " + GetPartName(path));
				SetText(title_, title);
				SetText(help_, isReadable ? stows(current_->info->help) : current_->document->problem);
			}

			if (isGroup)
			{
				form_.ShowGroup(
				    current_->GetKey(), *current_->info, current_->document->edited.at(current_->path), [this](const std::string& name) { OpenPart(name); });
			}
			else if (isReadable)
			{
				items_.ShowItems(current_->GetKey(), *current_->info, current_->document->edited.at(current_->path));
			}
			ShowWindow(form_.Handle(), isGroup ? SW_SHOW : SW_HIDE);
			ShowWindow(items_.Handle(), isReadable && !isGroup ? SW_SHOW : SW_HIDE);

			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
		}

		std::wstring GetPartName(const json::json_pointer& path) const
		{
			const auto& parent = current_->document->edited.at(path.parent_pointer());
			if (parent.is_array())
				return std::to_wstring(std::stoul(path.back()) + 1);

			// The names in maps were chosen by someone, those of settings were not
			const auto node = std::ranges::find_if(
			    nodes_, [&](const auto& entry) { return entry.second.document == current_->document && entry.second.path == path.parent_pointer(); });
			const bool isSetting = node == nodes_.end() || node->second.info->kind == Kind::Group;
			return isSetting ? GetReadableName(path.back()) : Utf8ToWString(path.back());
		}

		void OpenPart(const std::string& name)
		{
			if (current_)
				SelectNode(current_->document->view->file + (current_->path / name).to_string());
		}

		void ShowNote() const
		{
			if (!current_)
				SetText(note_, L"");
			else if (current_->document->view->plugin.empty())
				SetText(note_,
				    L"Saved settings are used at once, except those for the ports, for the window and for plugins. They are used when the server starts "
				    L"again.");
			else if (!current_->document->view->mayUnload)
				SetText(note_, L"This plugin only uses the saved settings when the server starts again.");
			else
				SetText(
				    note_, L"To use the saved settings, the plugin is started again. It forgets what it has not saved, for example bets that are still open.");
		}

		//! Takes over what was entered. Returns whether there is no mistake in it.
		bool TakeEntered()
		{
			if (!current_ || !current_->document->problem.empty() || current_->info->kind != Kind::Group)
				return true;

			const auto mistake = form_.Save(current_->document->edited.at(current_->path));
			ShowTitles();
			if (mistake.empty())
				ShowNote();
			else
				SetText(note_, mistake);
			return mistake.empty();
		}

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// The files
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////

		static void Read(Document& document)
		{
			document.problem.clear();
			try
			{
				document.saved = ReadSettings(*document.view);
			}
			catch (const std::exception& ex)
			{
				document.saved = document.view->info.initial;
				document.problem = std::format(L"{} can't be read: {}", stows(document.view->file), stows(ex.what()));
			}
			document.edited = document.saved;
		}

		//! Reads all files again, except those with changes that were not saved yet.
		void ReadAll()
		{
			catalog_ = GetSnapshot().catalog;
			if (!catalog_)
				return;

			// The current node belongs to one of the old documents, which are kept until the tree is filled again
			auto old = std::move(documents_);
			documents_.clear();
			for (const auto& view : catalog_->settings)
			{
				const auto same = std::ranges::find_if(old, [&view](const auto& document) { return document->view->file == view->file; });
				if (same != old.end() && (*same)->saved != (*same)->edited)
				{
					auto kept = std::make_unique<Document>(**same);
					kept->view = view;
					documents_.push_back(std::move(kept));
					continue;
				}
				documents_.push_back(std::make_unique<Document>(view));
				Read(*documents_.back());
			}
			ShowTree();
		}

		void Save()
		{
			if (!TakeEntered() || !current_)
				return;

			auto& document = *current_->document;
			const auto changes = json::diff(document.saved, document.edited);
			if (changes.empty())
			{
				SetText(note_, L"Nothing was changed.");
				return;
			}
			AdminConsole::RunLater([view = document.view, changes] { ChangeSettings(*view, changes); });
			document.saved = document.edited;
			ShowTitles();
		}

		void Undo()
		{
			if (!current_)
				return;
			Read(*current_->document);
			ShowTree();
		}

		LRESULT HandleTree(const NMHDR& message)
		{
			if (isChanging_)
				return 0;
			if (message.code == TVN_SELCHANGINGW)
				return !TakeEntered();
			if (message.code == TVN_SELCHANGEDW)
				ShowCurrent();
			return 0;
		}

		void OnCreate() override
		{
			tree_ = Add(WC_TREEVIEWW, L"", WS_TABSTOP | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP, WS_EX_CLIENTEDGE);
			OnNotify(tree_, [this](const NMHDR& message) { return HandleTree(message); });
			title_ = AddTitle(L"");
			help_ = AddLabel(L"");
			form_.Create(Handle(), L"", WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL);
			items_.Create(Handle());
			items_.OnOpen([this](const std::string& name) { OpenPart(name); });
			items_.OnChange([this] { ShowTree(); });
			save_ = AddButton(L"Save", [this] { Save(); });
			undo_ = AddButton(L"Undo changes", [this] { Undo(); });
			note_ = AddLabel(L"");
			ShowCurrent();
		}

		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int tree = Scale(260);
			const int left = tree + 2 * gap;
			const int right = width - left;
			const int label = Scale(18);
			const int button = Scale(110);
			const int buttons = height - row - Scale(10);

			MoveWindow(tree_, 0, 0, tree, height, TRUE);
			MoveWindow(title_, left, 0, right, label, TRUE);
			const bool isProblem = current_ && !current_->document->problem.empty();
			MoveWindow(help_, left, label, right, isProblem ? 6 * label : label, TRUE); // there is no form if there is a problem
			const int top = 2 * label + gap;
			MoveWindow(form_.Handle(), left, top, right, buttons - gap - top, TRUE);
			MoveWindow(items_.Handle(), left, top, right, buttons - gap - top, TRUE);
			MoveWindow(save_, left, buttons + Scale(10) / 2, button, row, TRUE);
			MoveWindow(undo_, left + button + gap, buttons + Scale(10) / 2, button, row, TRUE);
			const int note = left + 2 * (button + gap);
			MoveWindow(note_, note, buttons, width - note, height - buttons, TRUE);
		}

	  public:
		const wchar_t* GetTitle() const override { return L"Settings"; }

		void Refresh() override
		{
			// The files are read again each time the page is opened, and if plugins were loaded or unloaded
			const bool isOpened = !IsWindowVisible(Handle());
			if ((isOpened || catalog_ != GetSnapshot().catalog) && TakeEntered())
				ReadAll();
		}
	};

	std::unique_ptr<Page> CreateSettingsPage()
	{
		return std::make_unique<SettingsPage>();
	}
} // namespace Window
