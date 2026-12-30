#include "Window/ActionsPage.hpp"

namespace Window
{
	/** @brief The page with the players, and what can be done with them. */
	class PlayersPage final : public ActionsPage
	{
		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			CreateTable({{L"Name", 200}, {L"ID", 50}, {L"System", 150}, {L"Base", 150, true}, {L"Ping", 60}, {L"IP address", 130}},
			    {{L"Beam", L"beam"},
			        {L"Kill", L"kill"},
			        {L"Credits", L"addcash"},
			        {L"Cargo", L"addcargo"},
			        {L"Reputation", L"setrep"},
			        {L"Kick", L"kick"},
			        {L"Ban for a time", L"tempban"},
			        {L"Ban", L"ban"}});
		}

	  public:
		/** @brief Finds the text on the tab of this page. */
		const wchar_t* GetTitle() const override { return L"Players"; }

		/** @brief Shows new information. */
		void Refresh() override
		{
			const auto& snapshot = GetSnapshot();
			std::vector<Row> rows;
			rows.reserve(snapshot.players.size());
			for (const auto& player : snapshot.players)
			{
				rows.push_back({player.name,
				    {player.name,
				        std::to_wstring(player.client),
				        snapshot.GetName(GameList::Systems, player.system),
				        player.base.empty() ? L"" : snapshot.GetName(GameList::Bases, player.base),
				        std::to_wstring(player.ping),
				        player.ip}});
			}
			list_.SetRows(std::move(rows));
		}
	};

	/** @brief Creates the page with the players. */
	std::unique_ptr<Page> CreatePlayersPage()
	{
		return std::make_unique<PlayersPage>();
	}
} // namespace Window
