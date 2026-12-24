/**
 * @date Feb 2010
 * @author Cannon (Ported by Raikkonen 2022)
 * @defgroup AntiJumpDisconnect Anti Jump Disconnect
 */

// Includes
#include "AntiJumpDisconnect.h"

constexpr auto TempBanDurationMinutes = 5;

namespace Plugins::AntiJumpDisconnect
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void ClearClientInfo(ClientId& client)
	{
		global->mapInfo[client].bInWrapGate = false;
	}

	/** @ingroup AntiJumpDisconnect
	 * @brief Kills the player, and bans them for some minutes if the settings of FLHook allow that.
	 */
	void KillBan(ClientId& client)
	{
		if (global->mapInfo[client].bInWrapGate)
		{
			if (const auto ban = Hk::Player::Kill(client); ban.has_error())
			{
				PrintUserCmdText(client, Hk::Err::ErrGetText(ban.error()));
				return;
			}

			// tempban for 5 minutes
			TempBanManager::i()->AddTempBan(client, TempBanDurationMinutes);
		}
	}

	/** @ingroup AntiJumpDisconnect
	 * @brief Hook on Disconnect. Calls KillBan.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		KillBan(client);
	}

	/** @ingroup AntiJumpDisconnect
	 * @brief Hook on CharacterInfoReq (Character Select screen). Calls KillBan.
	 */
	void CharacterInfoReq(ClientId& client, [[maybe_unused]] const bool& p2)
	{
		KillBan(client);
	}

	/** @ingroup AntiJumpDisconnect
	 * @brief Hook on JumpInComplete. Sets the "In Gate" variable to false.
	 */
	void JumpInComplete([[maybe_unused]] const SystemId& system, [[maybe_unused]] const ShipId& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value())
			global->mapInfo[client.value()].bInWrapGate = false;
	}

	/** @ingroup AntiJumpDisconnect
	 * @brief Hook on SystemSwitchOutComplete. Sets the "In Gate" variable to true.
	 */
	void SystemSwitchOutComplete([[maybe_unused]] const ShipId& ship, ClientId& client)
	{
		global->mapInfo[client].bInWrapGate = true;
	}
} // namespace Plugins::AntiJumpDisconnect

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::AntiJumpDisconnect;

DefaultDllMain();

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Anti Jump Disconnect");
	pi->shortName("anti_jump_disconnect");
	pi->description("Kills players who disconnect while they are in a jump gate or a jump hole. If bans for some minutes are switched on in FLHook, they are "
	                "also banned for 5 minutes.");
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	pi->emplaceHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	pi->emplaceHook(HookedCall::IServerImpl__SystemSwitchOutComplete, &SystemSwitchOutComplete);
}
