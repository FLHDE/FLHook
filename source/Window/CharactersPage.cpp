#include "Window/ActionsPage.hpp"
#include "Window/CharacterReader.hpp"
#include "Window/CharacterWindow.hpp"

namespace Window
{
	/** @brief The page with all characters, whether their players are online or not. */
	class CharactersPage final : public ActionsPage
	{
		/** @brief What the table depends on. */
		struct Content
		{
			CharacterViews characters;
			std::shared_ptr<const GameLists> gameLists; // for the names
			std::set<std::wstring> online;
			std::wstring search;

			bool operator==(const Content&) const = default;
		};

		SearchField search_;
		HWND count_ = nullptr;
		CharacterReader reader_;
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

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			search_.Create(*this, [this] { Refresh(); });
			count_ = AddLabel(L"");
			AddAction(L"Edit...", [this] { Edit(); });
			CreateTable({{L"Name", 170, true},
			                {L"Status", 60},
			                {L"Ship", 140},
			                {L"System", 120},
			                {L"Base", 150},
			                {L"Credits", 100},
			                {L"Level", 50},
			                {L"Last seen", 120},
			                {L"Account", 105}},
			    {{L"Rename", L"rename"},
			        {L"Move to account", L"movechar"},
			        {L"Undo a change", L"restorechar"},
			        {L"Ban", L"ban"},
			        {L"Unban", L"unban"},
			        {L"Delete", L"deletechar"}});
			list_.OnDoubleClick([this] { Edit(); });
		}

		/** @brief Moves what is above the table. */
		int ArrangeTop(int width) override
		{
			const int x = search_.Move();
			MoveWindow(count_, x, Scale(4), std::max(width - x, 0), Scale(ROW), TRUE);
			return Scale(ROW);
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
			const auto shipId = ReadNumber(character.ship);
			return {character.name,
			    {character.name,
			        character.isBanned ? L"banned" : (isOnline ? L"online" : L"offline"),
			        shipId ? snapshot.GetName(GameList::Ships, static_cast<uint>(*shipId)) : snapshot.GetName(GameList::Ships, character.ship),
			        snapshot.GetName(GameList::Systems, character.system),
			        snapshot.GetName(GameList::Bases, character.base),
			        ToMoneyStr(character.credits),
			        std::to_wstring(character.level),
			        character.lastSeen,
			        character.account}};
		}

	  public:
		/** @brief Finds the text on the tab of this page. */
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

			Content content {characters, snapshot.gameLists, {}, search_.Get()};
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
