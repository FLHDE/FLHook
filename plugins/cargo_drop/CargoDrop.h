#pragma once

#include <FLHook.hpp>

namespace Plugins::CargoDrop
{
	/** @brief What is known about a player. */
	class Info
	{
	  public:
		Info() : f1DisconnectProcessed(false), lastTimestamp(0) {}
		bool f1DisconnectProcessed;
		double lastTimestamp;
		Vector lastPosition {};
		Quaternion lastDirection {};
	};

	/** @brief What happens to players who disconnect in space. */
	struct Disconnecting final : Reflectable
	{
		bool report = false;
		SETTING(report, "Tells everyone nearby.");

		std::wstring message = L"%player is attempting to engage cloaking device";
		SETTING(message, "What they are told. %player is replaced with the name, and %time with the time.");

		bool dropCargo = false;
		SETTING(dropCargo, "Drops the cargo of the player if another player is nearby.");

		bool kill = false;
		SETTING(kill, "Kills the player if another player is nearby.");

		float range = 5000.0f;
		SETTING(range, "What counts as nearby, in metres.");
	};

	/** @brief What destroyed ships of players leave behind. */
	struct Death final : Reflectable
	{
		bool dropCargo = false;
		SETTING(dropCargo, "Drops the cargo, and all equipment that isn't mounted.");

		int maximumCount = 3000;
		SETTING(maximumCount, "The most that is dropped of each kind of cargo.");

		bool dropShipParts = false;
		SETTING(dropShipParts, "Drops parts of the ship.");

		float partsPerMass = 0.1f;
		SETTING(partsPerMass, "How many parts there are for the mass of the ship. With 0.1, a ship with a mass of 100 leaves 10 of each.");

		std::vector<std::string> shipParts = {"commodity_super_alloys", "commodity_engine_components"};
		SETTING(shipParts, "What the parts of a ship are.", Pick(GameList::Goods));
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/cargo_drop.json"; }

		Disconnecting disconnecting;
		SETTING(disconnecting, "What happens to players who disconnect while they are in space.");

		Death death;
		SETTING(death, "What the destroyed ship of a player leaves behind.");

		std::string container = "lootcrate_ast_loot_metal";
		SETTING(container, "The container that floats in space with the dropped cargo.", Pick(GameList::Equipment));

		std::vector<std::string> neverDropped = {"commodity_vips", "commodity_prisoners"};
		SETTING(neverDropped, "These items are never dropped, but lost.", Pick(GameList::Goods));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, Info> info;
		uint container = 0;
		// The commodities that a destroyed ship leaves behind
		std::vector<uint> shipParts;
		std::vector<uint> neverDropped;
	};
} // namespace Plugins::CargoDrop
