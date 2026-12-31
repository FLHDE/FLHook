#include "ShipCustomization.hpp"

namespace Plugins::ShipCustomization
{
	/** @brief Prepares the settings of the engines. */
	void LoadEngines(const Engines& engines)
	{
		global->engineGroups.clear();
		for (const auto& [name, nicknames] : engines.groups)
			global->engineGroups[name] = CreateIDs(nicknames);
		global->enginesNotOffered = CreateIDs(engines.notOffered);
	}

	/**
	 * @brief Checks whether an ID is in a list.
	 * @param ids The list.
	 * @param id The ID.
	 * @return True if that is the case.
	 */
	static bool Contains(const std::vector<uint>& ids, uint id)
	{
		return std::ranges::find(ids, id) != ids.end();
	}

	/**
	 * @brief Checks whether players can choose an engine. A mod might not have all of those in the settings.
	 * @param engine The engine.
	 * @return True if that is the case.
	 */
	static bool IsOffered(EquipId engine)
	{
		return Archetype::GetEquipment(engine) && !Contains(global->enginesNotOffered, engine);
	}

	/** @brief Finds all engines that players can choose, if their ship has one of the same group. */
	std::vector<uint> GetEngines()
	{
		std::vector<uint> offered;
		for (const auto& [name, engines] : global->engineGroups)
		{
			for (const uint engine : engines)
			{
				if (IsOffered(engine) && !Contains(offered, engine))
					offered.push_back(engine);
			}
		}
		return offered;
	}

	/** @brief Finds the group of an engine, also if players can't choose it. */
	std::string GetEngineGroup(EquipId engine)
	{
		const auto group = std::ranges::find_if(global->engineGroups, [engine](const auto& other) { return Contains(other.second, engine); });
		return group == global->engineGroups.end() ? "" : group->first;
	}

	/** @brief Finds what an engine can be changed to. */
	std::vector<uint> GetEngineOptions(EquipId engine)
	{
		const auto group = global->engineGroups.find(GetEngineGroup(engine));
		if (group == global->engineGroups.end())
			return {};

		auto options = group->second;
		std::erase_if(options, [engine](uint option) { return option == engine || !IsOffered(option); });
		return options;
	}

	/** @brief The engine of a ship, and what it can be changed to. */
	struct EngineOfShip
	{
		EquipDesc item;
		// The others of the same group
		std::vector<uint> options;
	};

	/**
	 * @brief Finds the engine of the ship. Tells the player if there is nothing to change it to.
	 * @param client The player.
	 * @return The engine and what it can be changed to, or nothing.
	 */
	static std::optional<EngineOfShip> GetEngine(ClientId client)
	{
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if (const auto options = GetEngineOptions(item.iArchId); !options.empty())
				return EngineOfShip {item, options};
		}

		PrintUserCmdText(client, L"The engine of your ship can't be changed.");
		return std::nullopt;
	}

	/** @brief The command /engine: shows the engine of the ship, and what it can be changed to. */
	void UserCmdShowEngines(ClientId client)
	{
		const auto engine = GetEngine(client);
		if (!engine)
			return;

		PrintUserCmdText(client, std::format(L"Your ship has this engine: {}. You can change it to:", Hk::Message::GetItemName(engine->item.iArchId)));
		uint number = 1;
		for (const uint option : engine->options)
			PrintUserCmdText(client, std::format(L"{} = {}", number++, Hk::Message::GetItemName(option)));

		const uint cost = global->config.engines.cost;
		PrintUserCmdText(
		    client, L"Type /engine change and a number to change it." + (cost > 0 ? std::format(L" This costs {} credits.", ToMoneyStr(cost)) : L""));
	}

	/** @brief The command /engine change: changes the engine of the ship. */
	void UserCmdChangeEngine(ClientId client, uint number)
	{
		if (!CanChangeShip(client))
			return;

		const auto engine = GetEngine(client);
		if (!engine)
			return;

		if (number == 0 || number > engine->options.size())
		{
			PrintUserCmdText(client, std::format(L"There is no number {} in the list. Type /engine to see it.", number));
			return;
		}

		const uint newEngine = engine->options[number - 1];
		if (ReplaceItems(client, {engine->item.get_id()}, newEngine, global->config.engines.cost))
			PrintUserCmdText(client, std::format(L"Your ship now has this engine: {}. Log out for this to take effect.", Hk::Message::GetItemName(newEngine)));
	}
} // namespace Plugins::ShipCustomization
