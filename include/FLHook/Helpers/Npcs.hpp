#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>
#include <utility>
#include <vector>

namespace Hk::Npcs
{
	/** @brief What the voices, the looks and the names of the pilots of a faction are. All names are numbers of texts, from the first to the last one. */
	struct FactionPilots final
	{
		std::vector<uint> voicesOfMen;
		std::vector<uint> voicesOfWomen;
		std::vector<Costume> men;
		std::vector<Costume> women;
		std::pair<int, int> namesOfMen;
		std::pair<int, int> namesOfWomen;
		std::pair<int, int> lastNames;
		std::pair<int, int> largeShips;
		uint nameOfLargeShips = 0; // comes before the name of each large ship
	};

	/**
	 * @brief Finds out what the pilots of a faction are like, from faction_prop.ini.
	 * @param faction The nickname of the faction.
	 * @return The pilots. Everything is empty if the file has nothing about the faction.
	 */
	DLL const FactionPilots& GetPilots(const std::string& faction);

	/**
	 * @brief Finds out whether a voice is the one of a woman. The names of the voices tell it, for example pilot_f_leg_f01a and pilot_f_mil_m02.
	 * @param voice The nickname of the voice.
	 * @return True if that is the case.
	 */
	DLL bool IsVoiceOfWoman(const std::string& voice);

	/**
	 * @brief Chooses a random name for an NPC, as the game does it: that of a pilot, or for a large ship the one of the ship.
	 * @param faction The nickname of the faction.
	 * @param ship The kind of ship.
	 * @param isWoman Whether the pilot is a woman.
	 * @return The name. If the faction has none, it is the kind of ship.
	 */
	DLL FmtStr ChooseName(const std::string& faction, uint ship, bool isWoman);

	/**
	 * @brief Lets an NPC forget its orders.
	 * @param ship The ship.
	 */
	DLL void CancelOrders(uint ship);

	/**
	 * @brief Gives an NPC a new order instead of the ones that it has.
	 * @param ship The ship.
	 * @param order The order, for example a pub::AI::DirectiveGotoOp.
	 */
	DLL void GiveOrder(uint ship, pub::AI::BaseOp& order);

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
