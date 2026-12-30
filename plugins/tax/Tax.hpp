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

		uint maximumTax = 3'000'000;
		SETTING(maximumTax, "The most that a player can demand, in credits.");

		uint minimumPlayTime = 60;
		SETTING(minimumPlayTime, "Characters that were played for less than this can't be taxed, in minutes. This protects new players. 0 switches it off.");

		std::wstring demandMessage = L"You have received a tax request: Pay %amount credits to %player! Type \"/pay\" to pay the tax.";
		SETTING(demandMessage, "What the victim is told about the demand. %player and %amount are replaced.", NotEmpty());

		std::wstring huntingMessage = L"You are being hunted by %player. Run for cover, they want to kill you!";
		SETTING(huntingMessage, "What the victim is told if the attacker demands nothing. %player is replaced.", NotEmpty());

		std::wstring huntingConfirmation = L"Good luck hunting %player !";
		SETTING(huntingConfirmation, "What the attacker is told in this case. %player is replaced.", NotEmpty());

		std::wstring cannotPayMessage = L"This rogue isn't interested in money. Run for cover, they want to kill you!";
		SETTING(cannotPayMessage, "What the victim is told after /pay in this case.", NotEmpty());

		TextStyle messageStyle = {MessageColor::LightGreen, MessageFormat::Small};
		SETTING(messageStyle, "What the messages to the victim look like.");

		bool killDisconnectingPlayers = true;
		SETTING(killDisconnectingPlayers, "Kills players who disconnect in space instead of paying.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::list<Tax> taxes;
	};
} // namespace Plugins::Tax
