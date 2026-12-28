#include "Afk.hpp"

namespace Plugins::Afk
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Checks whether a player is away.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool IsAway(ClientId client)
	{
		return std::ranges::find(global->awayClients, client) != global->awayClients.end();
	}

	/**
	 * @brief The command /afk: tells the players nearby that this player is away.
	 * @param client The player.
	 */
	void UserCmdAfk(ClientId client)
	{
		if (IsAway(client))
		{
			PrintUserCmdText(client, L"You are already marked as AFK.");
			return;
		}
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
	 * @brief Tells a player who writes to somebody with /pm and similar commands that they are away.
	 * @param client The player who has written the message.
	 * @param to The player who receives it.
	 * @param text The message.
	 */
	void SendPrivateChat(const ClientId& client, const ClientId& to, [[maybe_unused]] const std::wstring& text)
	{
		if (IsAway(to))
			PrintUserCmdText(client, L"This user is away from keyboard.");
	}

	/**
	 * @brief The same for messages that are written in the chat window of the game.
	 * @param client The player who has written the message.
	 * @param to The player who receives it.
	 * @param size The size of the text in bytes.
	 * @param rdl The text, in the format of the game.
	 */
	void SendChat(const ClientId& client, const ClientId& to, [[maybe_unused]] const uint& size, [[maybe_unused]] void* const& rdl)
	{
		SendPrivateChat(client, to, L"");
	}

	/**
	 * @brief Players who have written something to the others are no longer away. This is not called for commands.
	 * @param client The player.
	 * @param size The size of the text in bytes.
	 * @param rdl The text, in the format of the game.
	 * @param to Who it is for.
	 * @param unknown Not known.
	 */
	void SubmitChat(const ClientId& client, [[maybe_unused]] const ulong& size, [[maybe_unused]] void const* const& rdl, const ClientId& to,
	    [[maybe_unused]] const int& unknown)
	{
		if (to != SpecialChatIds::GROUP_EVENT && IsAway(client))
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
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("AFK");
	info->SetShortName("afk");
	info->SetDescription("Players can set themselves as away from the keyboard. Who writes to them is told that they are away.");
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->AddHook(HookedCall::IChat__SendChat, &SendChat);
	info->AddHook(HookedCall::FLHook__SendPrivateChat, &SendPrivateChat, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__SubmitChat, &SubmitChat, HookStep::After);
}
