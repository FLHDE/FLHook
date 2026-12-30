#pragma once

#include <FLHook.hpp>

namespace Plugins::CharacterRestarts
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/character_restarts.json"; }

		uint maximumCash = 1'000'000;
		SETTING(maximumCash, "Characters with more credits than this can't be restarted. 0 switches it off.");

		int maximumRank = 5;
		SETTING(maximumRank, "Characters with a higher rank than this can't be restarted. 0 switches it off.");

		// Their character files are in the folder restarts next to this file
		std::map<std::wstring, uint> restarts = {{L"ageira", 100'000},
		    {L"alg", 174'000},
		    {L"armed_forces", 100'000},
		    {L"blood_dragon", 167'000},
		    {L"bmm", 100'000},
		    {L"bounty_hunter", 100'000},
		    {L"bowex", 100'000},
		    {L"br_police", 100'000},
		    {L"bundschuh", 233'000},
		    {L"corsair", 100'000},
		    {L"cryer", 100'000},
		    {L"daumann", 174'000},
		    {L"dse", 100'000},
		    {L"farmer", 122'000},
		    {L"gaian", 100'000},
		    {L"gas_miner", 153'000},
		    {L"gateway", 200'000},
		    {L"golden_chrysanthemum", 140'000},
		    {L"hacker", 100'000},
		    {L"hessian", 332'000},
		    {L"hogosha", 181'000},
		    {L"interspace", 100'000},
		    {L"junker", 100'000},
		    {L"kishiro", 100'000},
		    {L"kruger", 174'000},
		    {L"ku_navy", 164'000},
		    {L"ku_police", 110'000},
		    {L"li_navy", 100'000},
		    {L"li_police", 100'000},
		    {L"lsf", 100'000},
		    {L"lwb", 148'000},
		    {L"miner", 100'000},
		    {L"molly", 119'000},
		    {L"neutral", 500'000},
		    {L"orbital", 100'000},
		    {L"order", 201'000},
		    {L"outcast", 100'000},
		    {L"planetform", 100'000},
		    {L"republican", 174'000},
		    {L"rh_military", 309'000},
		    {L"rh_police", 229'000},
		    {L"rogue", 100'000},
		    {L"samura", 100'000},
		    {L"unioner", 140'000},
		    {L"universal", 100'000},
		    {L"xeno", 100'000},
		    {L"zoner", 100'000}};
		SETTING(restarts,
		    "The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder "
		    "config\\restarts, for example zoner.fl.",
		    Columns("Restart", "Cost"));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		// The restarts of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::CharacterRestarts
