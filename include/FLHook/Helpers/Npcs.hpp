#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

namespace Hk::Npcs
{
	/**
	 * @brief Adds an NPC to the traffic of its system. The game does this with its own NPCs, but not with those of pub::SpaceObj::Create. It is what lets them
	 * dock, use jump gates and trade lanes, and talk on the radio while they fight.
	 * @param ship The ship. It keeps its reputation only for as long as it exists.
	 * @return Nothing, or an error if there is no such ship.
	 */
	DLL cpp::result<void, Error> AddToTraffic(uint ship);

	/**
	 * @brief Lets an NPC belong to a wing. If one ship of a wing docks, the others do it too.
	 * @param ship The ship. It has to be in the traffic of its system.
	 * @param leader The leader of the wing. With 0, the ship is on its own.
	 */
	DLL void SetWing(uint ship, uint leader);
} // namespace Hk::Npcs
