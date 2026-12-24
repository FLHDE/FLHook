#pragma once

#include <FLHook.hpp>

namespace Plugins::ShipLights
{
	//! A hardpoint for a single client.
	struct EquipmentHardpoint
	{
		EquipmentHardpoint() = default;

		uint id = 0;
		uint archId = 0;
		uint originalArchId = 0;
		std::wstring hardPoint;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/ship_lights.json"; }

		std::vector<std::wstring> lights;
		uint cost = 0;
		std::vector<std::string> bases;
		bool showIntro = false;
		std::vector<std::wstring> introLines = {
		    L"Light customization facilities are available here.", L"Type /lights options in the chat to see what you can choose."};
		uint lightsPerPage = 24;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		std::vector<uint> lights;
		std::vector<uint> bases;

		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::ShipLights
