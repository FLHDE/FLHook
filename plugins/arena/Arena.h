#pragma once

#include <FLHook.hpp>

namespace Plugins::Arena
{
	enum class ClientState
	{
		None,
		Transfer,
		Return
	};

	const std::wstring StrInfo1 = L"Please dock at nearest base";
	const std::wstring StrInfo2 = L"Cargo hold is not empty";

	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/arena.json"; }
		std::string command = "arena";
		std::string targetBase;
		std::string targetSystem;
		std::string restrictedSystem;

		// Non-reflectable fields
		uint targetBaseId = 0;
		uint targetSystemId = 0;
		uint restrictedSystemId = 0;
	};

	//! Global data for this plugin
	struct Global
	{
		std::array<ClientState, MaxClientId + 1> transferFlags {};
		//! This plugin can communicate with the base plugin if loaded.
		// BaseCommunicator* baseCommunicator = nullptr;
		//! Return code for the plugin
		ReturnCode returnCode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;
	};
} // namespace Plugins::Arena
