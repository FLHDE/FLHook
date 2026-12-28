#pragma once

#include <FLHook.hpp>

namespace Plugins::Autobuy
{
	/** @brief What a player wants to have bought when they dock. */
	class AutobuyInfo
	{
	  public:
		AutobuyInfo() = default;

		bool missiles;
		bool mines;
		bool torpedoes;
		bool cruiseDisruptors;
		bool countermeasures;
		bool botsAndBatteries;
		bool repairs;
		bool shells;
	};

	/** @brief Something that is missing on a ship. */
	struct AutobuyCartItem
	{
		uint archId = 0;
		uint count = 0;
		std::wstring description;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/autobuy.json"; }

		std::string nanobot = "ge_s_repair_01";
		SETTING(nanobot, "What is bought as nanobots.", Pick(GameList::Goods));

		std::string shieldBattery = "ge_s_battery_01";
		SETTING(shieldBattery, "What is bought as shield batteries.", Pick(GameList::Goods));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		std::map<uint, AutobuyInfo> autobuyInfo;
		ReturnCode returnCode = ReturnCode::Default;
		std::unordered_map<uint, int> ammoLimits;
	};

} // namespace Plugins::Autobuy
