#include "Window/CharacterReader.hpp"
#include "Window/CharacterWindow.hpp"
#include "Window/CommandForm.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	// What can be done with the selected character. Each button opens the form of a command.
	constexpr std::pair<const wchar_t*, const wchar_t*> CHARACTER_ACTIONS[] = {
	    {L"Rename", L"rename"},
	    {L"Move to account", L"movechar"},
	    {L"Undo a change", L"restorechar"},
	    {L"Ban", L"ban"},
	    {L"Unban", L"unban"},
	    {L"Delete", L"deletechar"},
	};

	/** @brief The page with all characters, whether their players are online or not. */
	class CharactersPage final : public Page
	{
		HWND searchLabel_ = nullptr;
		HWND search_ = nullptr;
		HWND count_ = nullptr;
		List list_;
		std::vector<HWND> buttons_;
		CommandForm form_;
		CharacterReader reader_;

		/** @brief What the table depends on. */
		struct Content
		{
			CharacterViews characters;
			std::shared_ptr<const GameLists> gameLists; // for the names
			std::set<std::wstring> online;
			std::wstring search;

			bool operator==(const Content&) const = default;
		};
		Content content_;

		/** @brief Opens the window to change the selected character. */
		void Edit()
		{
			const auto* character = list_.GetSelected();
			if (!character)
				return;
			EditCharacter(Handle(), character->key);
			reader_.Hurry();
		}

		/**
		 * @brief Shows the form of a command for the selected character.
		 * @param commandName The name of the command.
		 */
		void Open(const std::wstring& commandName)
		{
			const auto* character = list_.GetSelected();
			if (const auto* command = GetSnapshot().FindCommand(commandName); character && command)
				form_.Show(*command, character->key);
			Arrange();
		}

		/** @brief Gives the form the room that it needs, and the table the rest. The selected character stays in view. */
		void Arrange()
		{
			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
			if (const auto* character = list_.GetSelected())
				list_.Select(character->key);
		}

		/** @brief Switches the buttons on or off when another character is selected. */
		void OnSelect()
		{
			const auto* character = list_.GetSelected();
			for (HWND button : buttons_)
				EnableWindow(button, character != nullptr);

			if (!character)
			{
				form_.Clear();
				Arrange();
			}
			else if (const auto name = form_.GetCommand().name; !name.empty())
				Open(name);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			searchLabel_ = AddLabel(L"Search");
			search_ = AddTextField();
			OnCommand(search_, [this](UINT event) {
				if (event == EN_CHANGE)
					Refresh();
			});
			count_ = AddLabel(L"");
			list_.Create(*this,
			    {{L"Name", 170, true},
			        {L"Status", 60},
			        {L"Ship", 140},
			        {L"System", 120},
			        {L"Base", 150},
			        {L"Credits", 100},
			        {L"Level", 50},
			        {L"Last seen", 120},
			        {L"Account", 105}});
			list_.OnSelect([this] { OnSelect(); });
			list_.OnDoubleClick([this] { Edit(); });
			buttons_.push_back(AddButton(L"Edit...", [this] { Edit(); }));
			for (const auto& [text, command] : CHARACTER_ACTIONS)
				buttons_.push_back(AddButton(text, [this, command] { Open(command); }));
			form_.Create(Handle());
			ShowWindow(form_.Handle(), SW_SHOW);
			OnSelect();
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int label = Scale(50);
			const int search = Scale(300);
			MoveWindow(searchLabel_, 0, Scale(4), label, row, TRUE);
			MoveWindow(search_, label, 0, search, row, TRUE);
			MoveWindow(count_, label + search + gap, Scale(4), std::max(width - label - search - gap, 0), row, TRUE);

			const int form = form_.Arrange(width);
			const int buttons = height - row; // always at the bottom, so that they don't move away from the mouse when a form opens above them
			const int top = row + gap;
			const int list = buttons - gap - top - (form ? form + gap : 0);
			list_.Move(0, top, width, std::max(list, 0));
			MoveWindow(form_.Handle(), 0, top + list + gap, width, form, TRUE);

			const auto count = static_cast<int>(buttons_.size());
			const int button = std::min(Scale(120), (width - (count - 1) * gap / 2) / count);
			for (int i = 0; i < count; i++)
				MoveWindow(buttons_[i], i * (button + gap / 2), buttons, button, row, TRUE);
		}

		/**
		 * @brief Describes a character for the table.
		 * @param character The character.
		 * @param isOnline Whether somebody plays with it.
		 * @return The row.
		 */
		static Row GetRow(const CharacterView& character, bool isOnline)
		{
			const auto& snapshot = GetSnapshot();
			wchar_t* end = nullptr;
			const uint shipId = wcstoul(character.ship.c_str(), &end, 10);
			const auto* ship = *end ? snapshot.Find(GameList::Ships, character.ship) : snapshot.Find(GameList::Ships, shipId);
			return {character.name,
			    {character.name,
			        character.isBanned ? L"banned" : (isOnline ? L"online" : L""),
			        ship ? (ship->name.empty() ? ToWide(ship->nickname) : ship->name) : character.ship,
			        snapshot.GetName(GameList::Systems, character.system),
			        snapshot.GetName(GameList::Bases, character.base),
			        WithSeparators(character.credits),
			        std::to_wstring(character.level),
			        character.lastSeen,
			        character.account}};
		}

	  public:
		const wchar_t* GetTitle() const override { return L"Characters"; }

		/** @brief Shows new information. */
		void Refresh() override
		{
			const auto& snapshot = GetSnapshot();
			const auto characters = reader_.Get(snapshot.accountsPath);
			if (!characters)
			{
				SetText(count_, L"Reading the files of the characters...");
				return;
			}

			Content content {characters, snapshot.gameLists, {}, GetText(search_)};
			for (const auto& player : snapshot.players)
				content.online.insert(player.name);
			if (content == content_)
				return; // This is called every second, and there can be thousands of characters
			content_ = std::move(content);

			const Search search(content_.search);
			std::vector<Row> rows;
			for (const auto& character : *characters)
			{
				auto row = GetRow(character, content_.online.contains(character.name));
				std::wstring all;
				for (const auto& cell : row.cells)
					all += cell + L" ";
				if (search.Fits(all))
					rows.push_back(std::move(row));
			}
			SetText(count_,
			    rows.size() == characters->size() ? std::format(L"{} characters", rows.size())
			                                      : std::format(L"{} of {} characters", rows.size(), characters->size()));
			list_.SetRows(std::move(rows));
		}
	};

	/** @brief Creates the page with all characters. */
	std::unique_ptr<Page> CreateCharactersPage()
	{
		return std::make_unique<CharactersPage>();
	}
} // namespace Window
