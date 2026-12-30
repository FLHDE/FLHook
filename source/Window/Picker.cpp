#include "Window/Picker.hpp"
#include "Window/Pages.hpp"
#include "Window/Popup.hpp"

namespace Window
{
	/** @brief The window to search in a list of the game. */
	class Picker final : public Popup
	{
		static constexpr int COLUMN = 280;

		GameList type_;
		std::vector<GameListItem> items_;
		bool hasNames_; // nothing in some lists has a name, for example sounds
		HWND search_ = nullptr;
		List list_;
		HWND choose_ = nullptr;
		HWND cancel_ = nullptr;
		std::optional<std::wstring> result_;

		/** @brief Lists what fits the search field. All words have to be in the nickname or in the name. */
		void ShowMatches()
		{
			const Search search(GetText(search_));
			std::vector<Row> rows;
			for (const auto& item : items_)
			{
				const auto nickname = ToWide(item.nickname);
				if (search.Fits(nickname + L" " + item.name))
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
				Finish();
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
			cancel_ = AddButton(L"Cancel", [this] { Finish(); });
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
		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override
		{
			if (message != WM_SETFOCUS)
				return Popup::OnMessage(message, wParam, lParam);
			SetFocus(search_);
			return 0;
		}

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override
		{
			if (key != VK_RETURN)
				return Popup::OnKey(control, key);
			Choose();
			return true;
		}

	  public:
		Picker(GameList type, std::vector<GameListItem> items)
		    : type_(type), items_(std::move(items)), hasNames_(std::ranges::any_of(items_, [](const auto& item) { return !item.name.empty(); }))
		{
		}

		/**
		 * @brief Shows the window until something was chosen.
		 * @param parent The window that it is a part of.
		 * @return The nickname, or nothing if nothing was chosen.
		 */
		std::optional<std::wstring> Choose(HWND parent)
		{
			Run(parent, L"Search", {hasNames_ ? 620 : 620 - COLUMN, 500});
			return result_;
		}
	};

	/** @brief Opens a window to search in a list of the game. */
	std::optional<std::wstring> PickFromList(HWND parent, GameList list)
	{
		return Picker(list, GetSnapshot().GetList(list)).Choose(parent);
	}

	/** @brief Opens a window to search in some things of the game. */
	std::optional<uint> PickFromItems(HWND parent, const std::vector<GameListItem>& items)
	{
		const auto nickname = Picker(GameList::None, items).Choose(parent);
		if (!nickname)
			return std::nullopt;
		return std::ranges::find(items, ToNarrow(*nickname), &GameListItem::nickname)->id;
	}
} // namespace Window
