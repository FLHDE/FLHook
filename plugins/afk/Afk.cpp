#include "Afk.h"

namespace Plugins::Afk
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief The command /afk: tells the players nearby that this player is away.
	 * @param client The player.
	 */
	void UserCmdAfk(ClientId client)
	{
		if (std::ranges::find(global->awayClients, client) == global->awayClients.end())
			global->awayClients.emplace_back(client);

		const std::wstring playerName = ToWChar(Players.GetActiveCharacterName(client));
		const auto message = Hk::Message::FormatMsg(MessageColor::Red, MessageFormat::Normal, playerName + L" is now away from keyboard.");

		const auto systemId = Hk::Player::GetSystem(client);

		if (systemId.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(systemId.error()));
			return;
		}

		Hk::Message::FMsgS(systemId.value(), message);

		PrintUserCmdText(client, L"Use the /back command to stop sending automatic replies to PMs.");
	}

	/**
	 * @brief The command /back: tells the players nearby that this player is here again.
	 * @param client The player.
	 */
	void UserCmdBack(ClientId client)
	{
		const auto it = std::ranges::find(global->awayClients, client);
		if (it == global->awayClients.end())
		{
			PrintUserCmdText(client, L"You are not marked as AFK.");
			return;
		}

		const auto systemId = Hk::Player::GetSystem(client);
		if (systemId.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(systemId.error()));
			return;
		}

		global->awayClients.erase(it);
		const std::wstring playerName = ToWChar(Players.GetActiveCharacterName(client));
		const auto message = Hk::Message::FormatMsg(MessageColor::Red, MessageFormat::Normal, playerName + L" has returned");
		Hk::Message::FMsgS(systemId.value(), message);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		auto [first, last] = std::ranges::remove(global->awayClients, client);
		global->awayClients.erase(first, last);
	}

	/**
	 * @brief Tells a player who writes to somebody that they are away.
	 * @param client The player who has written the message.
	 * @param to The player who receives it.
	 * @param size The size of the message.
	 * @param rdl The message.
	 */
	void Cb_SendChat(ClientId& client, ClientId& to, [[maybe_unused]] const uint& size, [[maybe_unused]] void** rdl)
	{
		if (std::ranges::find(global->awayClients, to) != global->awayClients.end())
			PrintUserCmdText(client, L"This user is away from keyboard.");
	}

	/**
	 * @brief Players who write something are no longer away.
	 * @param client The player.
	 * @param rdlReader The message.
	 * @param to Who it is for.
	 */
	void SubmitChat(ClientId& client, [[maybe_unused]] const unsigned long& lP1, [[maybe_unused]] void const** rdlReader, [[maybe_unused]] ClientId& to,
	    [[maybe_unused]] const int& iP2)
	{
		if (const auto it = global->awayClients.begin();
		    Hk::Client::IsValidClientID(client) && std::find(it, global->awayClients.end(), client) != global->awayClients.end())
			UserCmdBack(client);
	}

	const std::vector commands = {
	    PlayerCommand(L"/afk", L"", UserCmdAfk, L"Sets your status to \"Away from Keyboard\". Other players will be notified if they try to speak to you."),
	    PlayerCommand(L"/back", L"", UserCmdBack, L"Removes the AFK status."),
	};
} // namespace Plugins::Afk

using namespace Plugins::Afk;

DefaultDllMain();

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("AFK");
	pi->shortName("afk");
	pi->description("Players can set themselves as away from the keyboard. Who writes to them is told that they are away.");
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IChat__SendChat, &Cb_SendChat);
	pi->emplaceHook(HookedCall::IServerImpl__SubmitChat, &SubmitChat);
}
