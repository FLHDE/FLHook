#pragma once
#include <FLHook.hpp>

namespace Plugins::Betting
{
	//! A struct to hold a duel between two players. This holds the amount that both pay once it is accepted
	struct Duel
	{
		uint client;
		uint client2;
		uint amount;
		bool accepted;
	};

	//! A struct to hold a contestant for a Free-For-All
	struct Contestant
	{
		bool accepted = false;
		bool loser = false;
	};

	//! A struct to hold a Free-For-All competition. This holds the contestants, how much it costs to enter, and how many have paid that
	struct FreeForAll
	{
		std::map<uint, Contestant> contestants;
		uint entryAmount = 0;
		uint entries = 0;

		uint64_t GetPot() const { return static_cast<uint64_t>(entryAmount) * entries; }
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::list<Duel> duels;
		std::map<uint, FreeForAll> freeForAlls; // uint is iSystemId
	};
} // namespace Plugins::Betting
