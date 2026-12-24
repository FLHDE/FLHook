#pragma once
#include <FLHook.hpp>

namespace Plugins::Betting
{
	/** @brief A duel between two players. */
	struct Duel
	{
		uint client;
		uint client2;
		uint amount;
		bool accepted;
	};

	/** @brief Somebody who was invited to an FFA. */
	struct Contestant
	{
		bool accepted = false;
		bool loser = false;
	};

	/** @brief An FFA, in which everyone fights against everyone. */
	struct FreeForAll
	{
		std::map<uint, Contestant> contestants;
		uint entryAmount = 0;
		uint entries = 0;

		/**
		 * @brief Calculates what the winner gets.
		 * @return The number of credits.
		 */
		uint64_t GetPot() const { return static_cast<uint64_t>(entryAmount) * entries; }
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::list<Duel> duels;
		std::map<uint, FreeForAll> freeForAlls; // by the system
	};
} // namespace Plugins::Betting
