#include "ShipCustomization.hpp"

namespace Plugins::ShipCustomization
{
	/** @brief Prepares the settings of the engines. */
	void LoadEngines(const Engines& engines)
	{
		global->engineGroups.clear();
		for (const auto& [name, nicknames] : engines.groups)
			global->engineGroups.push_back(CreateIDs(nicknames));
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
			for (const auto& group : global->engineGroups)
			{
				if (std::ranges::find(group, item.iArchId) == group.end())
					continue;

				// A mod might not have all of them.
				EngineOfShip engine {item, group};
				std::erase_if(engine.options, [&item](uint option) { return option == item.iArchId || !Archetype::GetEquipment(option); });
				if (!engine.options.empty())
					return engine;
			}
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
