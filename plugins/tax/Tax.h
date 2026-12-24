#pragma once

#include <FLHook.hpp>

namespace Plugins::Tax
{
	/** @brief Credits that a player demands from another one. */
	struct Tax
	{
		uint targetId = 0;
		uint initiatorId = 0;
		std::wstring target;
		uint cash = 0;
	};

	/** @brief The settings of the plugin. */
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

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::list<Tax> lsttax;
	};
} // namespace Plugins::Tax
