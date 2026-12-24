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
		std::wstring message = L"%player is attempting to engage cloaking device";
		bool dropCargo = false;
		bool kill = false;
		float range = 5000.0f;
	};

	/** @brief What destroyed ships of players leave behind. */
	struct Death final : Reflectable
	{
		bool dropCargo = false;
		int maximumCount = 3000;
		bool dropShipParts = false;
		float partsPerMass = 0.1f;
		std::vector<std::string> shipParts = {"commodity_super_alloys", "commodity_engine_components"};
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/cargo_drop.json"; }

		Disconnecting disconnecting;
		Death death;
		std::string container = "lootcrate_ast_loot_metal";
		std::vector<std::string> neverDropped = {"commodity_vips", "commodity_prisoners"};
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
