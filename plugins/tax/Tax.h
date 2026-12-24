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

	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/tax.json"; }
		int minplaytimeSec = 0;
		uint maxTax = 300;
		MessageColor customColor = MessageColor::LightGreen;
		MessageFormat customFormat = MessageFormat::Small;
		std::wstring taxRequestReceived = L"You have received a tax request: Pay {} credits to {}! Type \"/pay\" to pay the tax.";
		std::wstring huntingMessage = L"You are being hunted by {}. Run for cover, they want to kill you!";
		std::wstring huntingMessageOriginator = L"Good luck hunting {} !";
		std::wstring cannotPay = L"This rogue isn't interested in money. Run for cover, they want to kill you!";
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
