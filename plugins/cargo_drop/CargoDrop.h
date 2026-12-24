#pragma once

#include <FLHook.hpp>

namespace Plugins::CargoDrop
{
	//! Used to store info about each client
	class Info
	{
	  public:
		Info() : f1DisconnectProcessed(false), lastTimestamp(0) {}
		bool f1DisconnectProcessed;
		double lastTimestamp;
		Vector lastPosition {};
		Quaternion lastDirection {};
	};

	//! What happens to players who disconnect in space
	struct Disconnecting final : Reflectable
	{
		bool report = false;
		std::wstring message = L"%player is attempting to engage cloaking device";
		bool dropCargo = false;
		bool kill = false;
		float range = 5000.0f;
	};

	//! What destroyed ships of players leave behind
	struct Death final : Reflectable
	{
		bool dropCargo = false;
		int maximumCount = 3000;
		bool dropShipParts = false;
		float partsPerMass = 0.1f;
		std::vector<std::string> shipParts = {"commodity_super_alloys", "commodity_engine_components"};
	};

	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/cargo_drop.json"; }

		Disconnecting disconnecting;
		Death death;
		std::string container = "lootcrate_ast_loot_metal";
		std::vector<std::string> neverDropped = {"commodity_vips", "commodity_prisoners"};
	};

	//! Global data for this plugin
	struct Global final
	{
		//! Contains config data defined above
		std::unique_ptr<Config> config = nullptr;
		//! Default return code of the plugin
		ReturnCode returnCode = ReturnCode::Default;
		//! Map of ClientIds and the Info Struct defined above
		std::map<uint, Info> info;
		//! The id of the container to drop
		uint container = 0;
		//! This id is for commodities to represent the ship after destruction
		std::vector<uint> shipParts;
		//! Items we don't want to be looted
		std::vector<uint> neverDropped;
	};
} // namespace Plugins::CargoDrop
