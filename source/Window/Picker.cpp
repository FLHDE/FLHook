#include "Window/Picker.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	/** @brief The window to search in a list of the game. */
	class Picker final : public Panel
	{
		static constexpr int COLUMN = 280;

		GameList type_;
		bool hasNames_; // nothing in some lists has a name, for example sounds
		HWND search_ = nullptr;
		List list_;
		HWND choose_ = nullptr;
		HWND cancel_ = nullptr;
		bool isOpen_ = true;
		std::optional<std::wstring> result_;

		/** @brief Lists what fits the search field. All words have to be in the nickname or in the name. */
		void ShowMatches()
		{
			std::vector<std::wstring> words;
			std::wstringstream text(ToLower(GetText(search_)));
			for (std::wstring word; text >> word;)
				words.push_back(word);

			std::vector<Row> rows;
			for (const auto& item : GetSnapshot().GetList(type_))
			{
				const auto nickname = ToWide(item.nickname);
				const auto all = ToLower(nickname + L" " + item.name);
				if (std::ranges::all_of(words, [&all](const auto& word) { return all.find(word) != std::wstring::npos; }))
				{
					rows.push_back({nickname, {nickname}});
					if (hasNames_)
						rows.back().cells.insert(type_ == GameList::PlayerCommands ? rows.back().cells.end() : rows.back().cells.begin(), item.name);
				}
			}
			list_.SetRows(std::move(rows));
		}

		/** @brief Takes the selected row, and closes the window. */
		void Choose()
		{
			if (const auto* row = list_.GetSelected())
			{
				result_ = row->key;
				isOpen_ = false;
			}
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			search_ = AddTextField();
			OnCommand(search_, [this](UINT event) {
				if (event == EN_CHANGE)
					ShowMatches();
			});
			if (type_ == GameList::PlayerCommands)
				list_.Create(*this, {{L"Command", 170}, {L"What it does", COLUMN, true}});
			else if (type_ == GameList::Texts)
				list_.Create(*this, {{L"Text", COLUMN, true}, {L"Number", 100}});
			else if (hasNames_)
				list_.Create(*this, {{L"Name", 200, true}, {L"Nickname", COLUMN}});
			else
				list_.Create(*this, {{L"Nickname", 200, true}});
			list_.OnSelect([this] { EnableWindow(choose_, list_.GetSelected() != nullptr); });
			list_.OnDoubleClick([this] { Choose(); });
			choose_ = AddButton(L"Choose", [this] { Choose(); });
			cancel_ = AddButton(L"Cancel", [this] { isOpen_ = false; });
			EnableWindow(choose_, FALSE);
			ShowMatches();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int button = Scale(100);
			MoveWindow(search_, gap, gap, width - 2 * gap, row, TRUE);
			list_.Move(gap, row + 2 * gap, width - 2 * gap, height - 2 * row - 4 * gap);
			MoveWindow(choose_, width - 2 * (button + gap), height - row - gap, button, row, TRUE);
			MoveWindow(cancel_, width - button - gap, height - row - gap, button, row, TRUE);
		}

		/** @brief Handles any other message of Windows. */
		std::optional<LRESULT> OnMessage(UINT message, WPARAM /*wParam*/, LPARAM /*lParam*/) override
		{
			if (message == WM_SETFOCUS)
				SetFocus(search_);
			else if (message == WM_CLOSE)
				isOpen_ = false;
			else
				return std::nullopt;
			return 0;
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND /*control*/, WPARAM key) override
		{
			if (key == VK_RETURN)
				Choose();
			else if (key == VK_ESCAPE)
				isOpen_ = false;
			else
				return false;
			return true;
		}

	  public:
		explicit Picker(GameList type)
		    : type_(type), hasNames_(std::ranges::any_of(GetSnapshot().GetList(type), [](const auto& item) { return !item.name.empty(); }))
		{
		}

		/**
		 * @brief Shows the window until something was chosen. The main window goes on, but can't be used meanwhile.
		 * @param main The main window.
		 * @return The nickname, or nothing if nothing was chosen.
		 */
		std::optional<std::wstring> Run(HWND main)
		{
			Create(main,
			    L"Search",
			    WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
			    WS_EX_CONTROLPARENT,
			    {Scale(hasNames_ ? 620 : 620 - COLUMN), Scale(500)});
			RECT area {};
			GetWindowRect(main, &area);
			SetWindowPos(Handle(), nullptr, area.left + Scale(100), area.top + Scale(80), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
			EnableWindow(main, FALSE);

			MSG message {};
			while (isOpen_ && Handle())
			{
				if (GetMessageW(&message, nullptr, 0, 0) <= 0)
				{
					PostQuitMessage(0); // the main window closes, so its loop has to end too
					return std::nullopt;
				}
				HandleMessage(*this, message);
			}

			// The main window has to be usable before this one disappears, otherwise Windows activates that of another program
			EnableWindow(main, TRUE);
			DestroyWindow(Handle());
			return result_;
		}
	};

	/** @brief Opens a window to search in a list of the game. */
	std::optional<std::wstring> PickFromList(HWND parent, GameList list)
	{
		return Picker(list).Run(GetAncestor(parent, GA_ROOT));
	}
} // namespace Window
