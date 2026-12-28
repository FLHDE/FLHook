#pragma once

#include <FLHook.hpp>

namespace Plugins::WaveDefence
{
	/** @brief Something that is said on the radio. */
	struct VoiceLine final : Reflectable
	{
		VoiceLine() = default;
		VoiceLine(std::wstring npc, std::string line) : npc(std::move(npc)), line(std::move(line)) {}

		std::wstring npc;
		std::string line;
	};

	/** @brief Enemies who attack together. The next wave comes when all of them are destroyed. */
	struct Wave final : Reflectable
	{
		using Counts = std::map<std::wstring, int>;

		Wave() = default;
		Wave(Counts npcs, Counts npcsPerPlayer, uint reward, VoiceLine startLine, VoiceLine endLine)
		    : npcs(std::move(npcs)), npcsPerPlayer(std::move(npcsPerPlayer)), reward(reward), startLine(std::move(startLine)), endLine(std::move(endLine))
		{
		}

		Counts npcs = {{L"example", 2}};
		Counts npcsPerPlayer = {{L"example", 2}};
		Counts solars;
		uint reward = 1000;
		VoiceLine startLine;
		VoiceLine endLine;
	};

	/** @brief A place where players can fight against waves of enemies. */
	struct Battlefield final : Reflectable
	{
		std::string system = "li01";
		Vector position = {75000, 0, 75000};

		// Each wave is harder than the one before, and has a leader from the story of the game
		std::vector<Wave> waves = {
		    {{{L"ashcroft", 1}, {L"rogue", 1}}, {{L"rogue", 1}}, 2000, {L"ashcroft", "DX_M02_0880_ASHCROFT"}, {L"ashcroft", "DX_M02_0900_ASHCROFT"}},
		    {{{L"hovis", 1}, {L"zoner", 1}}, {{L"zoner", 1}}, 4000, {L"hovis", "DX_M06_0110_DEXTER"}, {L"hovis", "DX_M06_0250_DEXTER"}},
		    {{{L"agent", 1}, {L"rheinland", 1}}, {{L"rheinland", 1}}, 8000, {L"agent", "DX_M07_0460_RH_AGENT_01"}, {L"agent", "dx_m10_0401B_BOTZLER"}},
		    {{{L"walker", 1}, {L"navy", 1}}, {{L"navy", 1}}, 15'000, {L"walker", "DX_M04_0210_WALKER"}, {L"walker", "DX_M11_0831_WALKER"}},
		    {{{L"donau", 1}, {L"gunboat", 1}}, {{L"rheinland", 2}}, 30'000, {L"donau", "DX_M01_0210_DONAU"}, {L"donau", "DX_M01_0260_DONAU"}},
		};
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/wave_defence.json"; }

		std::vector<Battlefield> battlefields = {Battlefield()};
		uint pause = 5;
		std::string victoryMusic = "music_victory_long";
		std::string failureMusic = "music_failure";
	};

	/** @brief A battle that is going on, or about to start. */
	struct Battle
	{
		Battlefield battlefield; // a copy, because an admin can change the settings during the battle
		std::vector<GroupMember> players;
		std::vector<uint> enemies;
		size_t wave = 0;       // the current one, or the next one during a pause
		mstime pauseUntil = 0; // 0 while the players fight
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, Battle> battles; // by the system

		~Global(); // removes the enemies before the plugin is unloaded
	};
} // namespace Plugins::WaveDefence
