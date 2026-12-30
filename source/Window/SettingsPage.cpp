#include "Admin/AdminConsole.hpp"
#include "Window/ItemsEditor.hpp"
#include "Window/Pages.hpp"
#include "Window/SettingValues.hpp"

#include <set>

namespace Window
{
	using Kind = SettingInfo::Kind;
	using nlohmann::json;

	/** @brief The settings of FLHook and of all plugins, in a tree. */
	class SettingsPage final : public Page
	{
		/** @brief A file with settings, and what was changed in it. */
		struct Document
		{
			std::shared_ptr<const SettingsView> view;
			json saved;
			json edited;
			std::wstring problem; // if the file can't be read
		};

		/** @brief A place in the tree. */
		struct Node
		{
			Document* document = nullptr;
			const SettingInfo* info = nullptr;
			json::json_pointer path;
			bool isDocument = false;

			/**
			 * @brief Identifies this place in the tree.
			 * @return The file and the path in it.
			 */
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
		SettingInfo info_; // of what is chosen in the tree, with the names that can be chosen
		SettingsForm form_;
		ItemsEditor items_;
		HWND save_ = nullptr;
		HWND undo_ = nullptr;
		HWND note_ = nullptr;
		bool isMistake_ = false; // whether the note is about a mistake

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// The tree
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////

		/**
		 * @brief Adds a line to the tree.
		 * @param parent The line above it, or null.
		 * @param text The text.
		 * @return The line.
		 */
		HTREEITEM AddItem(HTREEITEM parent, const std::wstring& text) const
		{
			TVINSERTSTRUCTW item {};
			item.hParent = parent;
			item.hInsertAfter = TVI_LAST;
			item.item.mask = TVIF_TEXT;
			item.item.pszText = const_cast<wchar_t*>(text.c_str());
			return reinterpret_cast<HTREEITEM>(SendMessageW(tree_, TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&item)));
		}

		/**
		 * @brief Checks whether something in a map or in a list has a place in the tree. Most only have a row in a table.
		 * @param info The description of the setting.
		 * @return True if that is the case.
		 */
		static bool HasOwnPlace(const SettingInfo& info) { return info.kind == Kind::Group ? !std::ranges::all_of(info.parts, IsSimple) : !IsSimple(info); }

		/**
		 * @brief Adds a setting to the tree, with the settings in it.
		 * @param parent The line above it, or null.
		 * @param text The text.
		 * @param node The setting.
		 */
		void AddNode(HTREEITEM parent, const std::wstring& text, Node node)
		{
			// If there is nothing but one list, it is shown at once
			while (node.info->kind == Kind::Group && node.info->parts.size() == 1 && !IsSimple(node.info->parts.front()))
			{
				node.info = &node.info->parts.front();
				node.path /= node.info->name;
			}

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
						AddNode(item, GetName(part), {document, &part, path / part.name});
				}
			}
			else if (HasOwnPlace(info.parts.front()))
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
						AddNode(item, std::format(L"{}. {}", i + 1, GetItemName(part, values.at(i))), {document, &part, path / i});
				}
			}
		}

		/**
		 * @brief Finds the name of a file in the tree.
		 * @param document The file.
		 * @return The name, with a star if there are changes that are not saved.
		 */
		static std::wstring GetTitle(const Document& document) { return ToWide(document.view->owner) + (document.saved == document.edited ? L"" : L" *"); }

		/**
		 * @brief Selects a place in the tree.
		 * @param key The place, see Node::GetKey.
		 */
		void SelectNode(const std::string& key)
		{
			const auto node = std::ranges::find_if(nodes_, [&key](const auto& entry) { return entry.second.GetKey() == key; });
			if (node != nodes_.end())
				SendMessageW(tree_, TVM_SELECTITEM, TVGN_CARET, reinterpret_cast<LPARAM>(node->first));
		}

		/** @brief Fills the tree again, and leaves open and selected what was. */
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
				AddNode(TVI_ROOT, GetTitle(*document), {document.get(), &document->view->info, json::json_pointer(), true});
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

		/** @brief Updates the names of the files in the tree. */
		void ShowTitles() const
		{
			for (const auto& [item, node] : nodes_)
			{
				if (!node.isDocument)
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

		/** @brief Shows the settings for the selected place in the tree. */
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
				std::wstring title = ToWide(view.owner);
				for (auto path = current_->path; !path.empty(); path = path.parent_pointer())
					title.insert(view.owner.size(), L" > " + GetPartName(path));
				SetText(title_, title);
				SetText(help_, isReadable ? ToWide(current_->info->help) : current_->document->problem);
			}

			if (isReadable)
			{
				info_ = *current_->info;
				AddSuggestions(info_);
			}
			if (isGroup)
			{
				form_.ShowGroup(current_->GetKey(), info_, current_->document->edited.at(current_->path), [this](const std::string& name) {
					OpenPart(json::json_pointer() / name);
				});
			}
			else if (isReadable)
			{
				items_.ShowItems(current_->GetKey(), info_, current_->document->edited.at(current_->path));
			}
			ShowWindow(form_.Handle(), isGroup ? SW_SHOW : SW_HIDE);
			ShowWindow(items_.Handle(), isReadable && !isGroup ? SW_SHOW : SW_HIDE);

			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
		}

		/**
		 * @brief Splits a path.
		 * @param path The path.
		 * @return The names in it.
		 */
		static std::vector<std::string> SplitPath(json::json_pointer path)
		{
			std::vector<std::string> parts;
			for (; !path.empty(); path.pop_back())
				parts.insert(parts.begin(), path.back());
			return parts;
		}

		/**
		 * @brief Finds a part of a group.
		 * @param group The group.
		 * @param name The name of the part.
		 * @return The description of the part.
		 */
		static const SettingInfo* GetPart(const SettingInfo& group, const std::string& name)
		{
			return &*std::ranges::find(group.parts, name, &SettingInfo::name);
		}

		/**
		 * @brief Finds the name of a part of the current file.
		 * @param path Where it is in the file.
		 * @return The name for the window.
		 */
		std::wstring GetPartName(const json::json_pointer& path) const
		{
			if (const auto& parent = current_->document->edited.at(path.parent_pointer()); parent.is_array())
				return std::to_wstring(std::stoul(path.back()) + 1);

			// The names in maps were chosen by someone, those of settings were not
			const SettingInfo* info = &current_->document->view->info;
			for (const auto& part : SplitPath(path.parent_pointer()))
				info = info->kind == Kind::Group ? GetPart(*info, part) : &info->parts.front();
			return info->kind == Kind::Group ? GetName(*GetPart(*info, path.back())) : Utf8ToWString(path.back());
		}

		/**
		 * @brief Suggests names from the same settings, or from those of another plugin.
		 * @param info The description of the setting.
		 */
		void AddSuggestions(SettingInfo& info) const
		{
			if (!info.source.empty())
			{
				const auto separator = info.source.find('#');
				const bool isOther = separator != std::string::npos;
				const auto file = isOther ? info.source.substr(0, separator) : current_->document->view->file;
				const auto name = isOther ? info.source.substr(separator + 1) : info.source;
				const auto document = std::ranges::find_if(documents_, [&file](const auto& entry) { return entry->view->file == file; });
				if (document != documents_.end() && (*document)->problem.empty())
				{
					for (const auto& entry : (*document)->edited.at(name).items())
						info.options.push_back(entry.key());
					std::ranges::sort(info.options, [](const auto& left, const auto& right) { return _stricmp(left.c_str(), right.c_str()) < 0; });
				}
				else
					info.source.clear(); // the other plugin is not there, so nothing is known about its names
			}
			for (auto& part : info.parts)
				AddSuggestions(part);
		}

		/**
		 * @brief Shows a part of what is shown now.
		 * @param path Where it is, starting from the current place.
		 */
		void OpenPart(const json::json_pointer& path)
		{
			if (current_)
				SelectNode(current_->document->view->file + (current_->path / path).to_string());
		}

		/** @brief Explains when the settings are used. */
		void ShowNote() const
		{
			if (!current_)
				SetText(note_, L"");
			else if (current_->document->view->plugin.empty())
				SetText(note_, L"Most settings are used as soon as they are saved, but some, such as the ports, only after a restart.");
			else
				SetText(note_, L"The plugin uses the saved settings at once.");
		}

		/**
		 * @brief Shows what is wrong with what was entered.
		 * @param mistake The mistake, or an empty text.
		 */
		void Report(const std::wstring& mistake)
		{
			isMistake_ = !mistake.empty();
			if (isMistake_)
				SetText(note_, mistake);
			else
				ShowNote();
			InvalidateRect(note_, nullptr, TRUE);
		}

		/** @brief Handles any other message of Windows. */
		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override
		{
			constexpr COLORREF RED = RGB(200, 0, 0);

			if (message != WM_CTLCOLORSTATIC || !isMistake_ || reinterpret_cast<HWND>(lParam) != note_)
				return std::nullopt;
			auto* context = reinterpret_cast<HDC>(wParam);
			SetTextColor(context, RED);
			SetBkMode(context, TRANSPARENT);
			return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
		}

		/**
		 * @brief Takes over what was entered.
		 * @return False if there is a mistake in it.
		 */
		bool TakeEntered()
		{
			if (!current_ || !current_->document->problem.empty())
				return true;

			const bool isGroup = current_->info->kind == Kind::Group;
			const auto mistake = isGroup ? form_.Take(current_->document->edited.at(current_->path)) : items_.Take();
			ShowTitles();
			Report(mistake);
			return mistake.empty();
		}

		///////////////////////////////////////////////////////////////////////////////////////////////////////////////
		// The files
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////

		/**
		 * @brief Reads a file. If that fails, the problem is shown instead of its settings.
		 * @param document The file.
		 */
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
				document.problem = std::format(L"{} can't be read: {}", ToWide(document.view->file), ToWide(ex.what()));
			}
			document.edited = document.saved;
		}

		/** @brief Reads all files again, except those with changes that were not saved yet. */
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

		/** @brief Saves the changes of the current file. */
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

		/** @brief Forgets the changes of the current file. */
		void Undo()
		{
			if (!current_)
				return;
			Read(*current_->document);
			ShowTree();
		}

		/**
		 * @brief Handles what the tree reports.
		 * @param message What has happened.
		 * @return What Windows gets as the answer.
		 */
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

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			tree_ = Add(WC_TREEVIEWW, L"", WS_TABSTOP | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP, WS_EX_CLIENTEDGE);
			OnNotify(tree_, [this](const NMHDR& message) { return HandleTree(message); });
			title_ = AddTitle(L"");
			help_ = AddLabel(L"");
			form_.Create(Handle(), L"", WS_CHILD | WS_CLIPCHILDREN | WS_VSCROLL);
			items_.Create(Handle());
			items_.OnOpen([this](const std::string& path) { OpenPart(json::json_pointer(path)); });
			items_.OnReport([this](const std::wstring& mistake) { Report(mistake); });
			items_.OnChange([this] {
				if (current_ && HasOwnPlace(current_->info->parts.front()))
					ShowTree();
				else
					ShowTitles();
			});
			save_ = AddButton(L"Save", [this] { Save(); });
			undo_ = AddButton(L"Undo changes", [this] { Undo(); });
			note_ = AddLabel(L"");
			ShowCurrent();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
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

		/** @brief Shows new information. */
		void Refresh() override
		{
			// The files are read again each time the page is opened, and if plugins were loaded or unloaded
			const bool isOpened = !IsWindowVisible(Handle());
			if ((isOpened || catalog_ != GetSnapshot().catalog) && TakeEntered())
				ReadAll();
		}
	};

	/** @brief Creates the page with the settings. */
	std::unique_ptr<Page> CreateSettingsPage()
	{
		return std::make_unique<SettingsPage>();
	}
} // namespace Window
