#pragma once

#include <FLHook.hpp>

namespace Plugins::Autobuy
{
	//! A struct to represent each client
	class AutobuyInfo
	{
	  public:
		AutobuyInfo() = default;

		bool missiles;
		bool mines;
		bool torps;
		bool cd;
		bool cm;
		bool bb;
		bool repairs;
		bool shells;
	};

	struct AutobuyCartItem
	{
		uint archId = 0;
		uint count = 0;
		std::wstring description;
	};

	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/autobuy.json"; }
		std::string nanobot = "ge_s_repair_01";
		std::string shieldBattery = "ge_s_battery_01";
	};

	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		std::map<uint, AutobuyInfo> autobuyInfo;
		ReturnCode returnCode = ReturnCode::Default;
		std::unordered_map<uint, int> ammoLimits;
	};

} // namespace Plugins::Autobuy
