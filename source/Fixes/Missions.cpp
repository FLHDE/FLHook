#include "Fixes/Fixes.hpp"

namespace Fixes
{
	/** @brief Ends the mission of a player, if there is one. */
	void AbortMission(ClientId client)
	{
		TRY_HOOK
		{
			uint mission = 0;
			pub::Player::GetMsnID(client, mission);
			if (!mission || !FLHookConfig::GetConst()->fixes.abortMissions)
				return;

			Server.AbortMission(client, mission);
			pub::Player::SetMsnID(client, 0, 0, false, 0); // the server only does this for missions that it knows
		}
		CATCH_HOOK({})
	}
} // namespace Fixes
