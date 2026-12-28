#include "Window/CommandForm.hpp"
#include "Window/Pages.hpp"

namespace Window
{
	// What can be done with the selected player. Each button opens the form of a command.
	constexpr std::pair<const wchar_t*, const wchar_t*> PLAYER_ACTIONS[] = {
	    {L"Beam", L"beam"},
	    {L"Kill", L"kill"},
	    {L"Credits", L"addcash"},
	    {L"Cargo", L"addcargo"},
	    {L"Reputation", L"setrep"},
	    {L"Kick", L"kick"},
	    {L"Ban for a time", L"tempban"},
	    {L"Ban", L"ban"},
	};

	/** @brief The page with the players, and what can be done with them. */
	class PlayersPage final : public Page
	{
		List list_;
		std::vector<HWND> buttons_;
		CommandForm form_;

		/**
		 * @brief Shows the form of a command for the selected player.
		 * @param commandName The name of the command.
		 */
		void Open(const std::wstring& commandName)
		{
			const auto* player = list_.GetSelected();
			if (const auto* command = GetSnapshot().FindCommand(commandName); player && command)
				form_.Show(*command, player->key);
			Arrange();
		}

		/** @brief Gives the form the room that it needs, and the table the rest. The selected player stays in view. */
		void Arrange()
		{
			RECT area {};
			GetClientRect(Handle(), &area);
			OnSize(area.right, area.bottom);
			if (const auto* player = list_.GetSelected())
				list_.Select(player->key);
		}

		/** @brief Switches the buttons on or off when another player is selected. */
		void OnSelect()
		{
			const auto* player = list_.GetSelected();
			for (HWND button : buttons_)
				EnableWindow(button, player != nullptr);

			if (!player)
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
			list_.Create(*this, {{L"Name", 200}, {L"ID", 50}, {L"System", 150}, {L"Base", 150, true}, {L"Ping", 60}, {L"IP address", 130}});
			list_.OnSelect([this] { OnSelect(); });
			for (const auto& [text, command] : PLAYER_ACTIONS)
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
			const int form = form_.Arrange(width);
			const int buttons = height - row; // always at the bottom, so that they don't move away from the mouse when a form opens above them
			const int list = buttons - gap - (form ? form + gap : 0);
			list_.Move(0, 0, width, std::max(list, 0));
			MoveWindow(form_.Handle(), 0, list + gap, width, form, TRUE);

			const auto count = static_cast<int>(buttons_.size());
			const int button = std::min(Scale(110), (width - (count - 1) * gap / 2) / count);
			for (int i = 0; i < count; i++)
				MoveWindow(buttons_[i], i * (button + gap / 2), buttons, button, row, TRUE);
		}

	  public:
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
