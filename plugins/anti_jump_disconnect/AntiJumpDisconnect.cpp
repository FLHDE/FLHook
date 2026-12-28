#include "AntiJumpDisconnect.h"

constexpr auto TEMP_BAN_MINUTES = 5;

namespace Plugins::AntiJumpDisconnect
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->info[client].isInWarpGate = false;
	}

	/**
	 * @brief Punishes a player who leaves while they jump to another system: kills them, and bans them for some minutes if the settings of FLHook allow that.
	 * @param client The player.
	 */
	void KillBan(ClientId& client)
	{
		// The ban kicks the player, which calls this again
		if (!std::exchange(global->info[client].isInWarpGate, false))
			return;

		Hk::Player::Kill(client);
		TempBanManager::i()->AddTempBan(client, TEMP_BAN_MINUTES);
	}

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		KillBan(client);
	}

	/**
	 * @brief Called when a player goes to the character menu.
	 * @param client The player.
	 * @param unknown Not known.
	 */
	void CharacterInfoReq(ClientId& client, [[maybe_unused]] const bool& unknown)
	{
		KillBan(client);
	}

	/**
	 * @brief Called when a player has arrived in another system.
	 * @param system The system.
	 * @param ship The ship.
	 */
	void JumpInComplete([[maybe_unused]] const SystemId& system, [[maybe_unused]] const ShipId& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value())
			global->info[client.value()].isInWarpGate = false;
	}

	/**
	 * @brief Called when a player begins to jump to another system.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void SystemSwitchOutComplete([[maybe_unused]] const ShipId& ship, ClientId& client)
	{
		global->info[client].isInWarpGate = true;
	}
} // namespace Plugins::AntiJumpDisconnect

using namespace Plugins::AntiJumpDisconnect;

DefaultDllMain();

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->name("Anti Jump Disconnect");
	info->shortName("anti_jump_disconnect");
	info->description("Kills players who disconnect while they are in a jump gate or a jump hole. If bans for some minutes are switched on in FLHook, they are "
	                  "also banned for 5 minutes.");
	info->returnCode(&global->returnCode);
	info->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	info->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	info->emplaceHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	info->emplaceHook(HookedCall::IServerImpl__SystemSwitchOutComplete, &SystemSwitchOutComplete);
}
