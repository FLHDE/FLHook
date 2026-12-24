#pragma once

// Included
#include <FLHook.hpp>

namespace Plugins::Tax
{
	//! Structs
	struct Tax
	{
		uint targetId = 0;
		uint initiatorId = 0;
		std::wstring target;
		std::wstring initiator;
		uint cash = 0;
		bool f1 = false;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/tax.json"; }
		uint maximumTax = 300;
		uint minimumPlayTime = 0;
		std::wstring demandMessage = L"You have received a tax request: Pay %amount credits to %player! Type \"/pay\" to pay the tax.";
		std::wstring huntingMessage = L"You are being hunted by %player. Run for cover, they want to kill you!";
		std::wstring huntingConfirmation = L"Good luck hunting %player !";
		std::wstring cannotPayMessage = L"This rogue isn't interested in money. Run for cover, they want to kill you!";
		TextStyle messageStyle = {MessageColor::LightGreen, MessageFormat::Small};
		bool killDisconnectingPlayers = true;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		std::list<Tax> lsttax;
		std::vector<uint> excludedsystemsIds;
	};
} // namespace Plugins::Tax
